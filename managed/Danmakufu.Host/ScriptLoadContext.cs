using System.Diagnostics;
using System.Reflection;
using System.Runtime.CompilerServices;
using System.Runtime.Loader;

namespace Danmakufu.Host;

/// <summary>
/// A collectible <see cref="AssemblyLoadContext"/> per loaded script DLL - lets an individual
/// script be unloaded (<see cref="Retire"/>: <see cref="AssemblyLoadContext.Unload"/> + drop every reference + a GC
/// pass) without restarting the whole CoreCLR host - the managed counterpart of the old engine's
/// per-script <c>script_machine</c> lifecycle.
///
/// Assemblies are loaded from a copy of their bytes, never from the file, so rebuilding a script while the engine runs
/// does not hit a locked file - that is what makes hot reload possible on Windows.
/// </summary>
/// <remarks>Only used on the engine's thread, from <see cref="HostEntry"/>. It is collectible: an assembly stays loaded for as long as anything still refers to it.</remarks>
public sealed class ScriptLoadContext : AssemblyLoadContext
{
    // A stream-loaded assembly has no Location; this remembers where each one came from.
    private static readonly ConditionalWeakTable<Assembly, string> Origins = new();

    private readonly AssemblyDependencyResolver _resolver;
    private readonly string _origin;

    /// <summary>A collectible context for the script DLL at <paramref name="scriptAssemblyPath"/>.</summary>
    public ScriptLoadContext(string scriptAssemblyPath) : base(isCollectible: true)
    {
        _origin = scriptAssemblyPath;
        _resolver = new AssemblyDependencyResolver(scriptAssemblyPath);
    }

    /// <summary>Loads a script DLL (and its symbols, if the .pdb sits beside it) into this context.</summary>
    public Assembly LoadScriptAssembly(string path)
    {
        path = Path.GetFullPath(path);

        using var dll = new MemoryStream(File.ReadAllBytes(path));
        string pdbPath = Path.ChangeExtension(path, ".pdb");

        Assembly assembly;
        if (File.Exists(pdbPath))
        {
            using var pdb = new MemoryStream(File.ReadAllBytes(pdbPath));
            assembly = LoadFromStream(dll, pdb);
        }
        else
        {
            assembly = LoadFromStream(dll);
        }

        Origins.AddOrUpdate(assembly, path);
        return assembly;
    }

    /// <summary>The file a script assembly was loaded from (null if unknown).</summary>
    public static string? PathOf(Assembly assembly)
    {
        if (Origins.TryGetValue(assembly, out string? path)) return path;
        return assembly.Location is { Length: > 0 } location ? location : null;
    }

    /// <summary>Resolves a script's references: <c>Danmakufu.Host</c> from the shared context, anything else the script's own dependencies name (read from memory), the rest left to the default context.</summary>
    protected override Assembly? Load(AssemblyName assemblyName)
    {
        // Danmakufu.Host itself (and anything a script references transitively from it) must
        // resolve to the SAME instance already loaded into the default load context - never load
        // a second copy into the script's own collectible context, or types like
        // DanmakufuScript/Sprite2D would mismatch across the boundary and every call from
        // Scheduler into the script (or vice versa) would fail its type check.
        //
        // Return it explicitly rather than null: hostfxr's load_assembly_and_get_function_pointer
        // loads Danmakufu.Host into its own isolated context, NOT the default one, so falling
        // through to default resolution would fail with FileNotFoundException.
        var hostAssembly = typeof(DanmakufuScript).Assembly;
        if (assemblyName.Name == hostAssembly.GetName().Name) return hostAssembly;

        string? path = _resolver.ResolveAssemblyToPath(assemblyName);
        return path is not null ? LoadScriptAssembly(path) : null;
    }

    // ---- unload tracking

    private sealed class RetiredContext(WeakReference context, string origin)
    {
        public readonly WeakReference Context = context;
        public readonly string Origin = origin;
        public readonly long Since = Stopwatch.GetTimestamp();
    }

    private static readonly List<RetiredContext> Retired = new();
    private static readonly TimeSpan CollectAfter = TimeSpan.FromSeconds(2);
    private static readonly TimeSpan GiveUpAfter = TimeSpan.FromSeconds(10);

    /// <summary>
    /// Unloads the context and starts watching it: <see cref="CheckRetired"/> reports it if something (a task, a static
    /// field, a thread, an event handler) still holds a script type, which keeps the DLL's memory alive.
    /// </summary>
    public void Retire()
    {
        Unload();
        lock (Retired) Retired.Add(new RetiredContext(new WeakReference(this), _origin));
    }

    /// <summary>Call now and then: collects garbage once a retired context is old enough and logs the ones that survive.</summary>
    public static void CheckRetired()
    {
        lock (Retired)
        {
            if (Retired.Count == 0) return;
            if (!Retired.Exists(r => Stopwatch.GetElapsedTime(r.Since) >= CollectAfter)) return;

            GC.Collect();
            GC.WaitForPendingFinalizers();

            Retired.RemoveAll(r =>
            {
                if (!r.Context.IsAlive) return true;
                if (Stopwatch.GetElapsedTime(r.Since) < GiveUpAfter) return false;

                ScriptLog.Warning(
                    $"Script '{r.Origin}' was not unloaded {GiveUpAfter.TotalSeconds:0} s after it ended: something still references " +
                    "one of its types (a running task, a static field, a thread or an event handler).");
                return true;
            });
        }
    }

    /// <summary>How many unloaded contexts are still waiting to be collected (for tests).</summary>
    internal static int PendingRetired
    {
        get { lock (Retired) return Retired.Count; }
    }
}
