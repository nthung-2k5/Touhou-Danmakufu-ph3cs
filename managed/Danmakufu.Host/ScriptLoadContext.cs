using System.Reflection;
using System.Runtime.Loader;

namespace Danmakufu.Host;

/// <summary>
/// A collectible <see cref="AssemblyLoadContext"/> per loaded script DLL - lets an individual
/// script be unloaded (<see cref="AssemblyLoadContext.Unload"/> + drop every reference + a GC
/// pass) without restarting the whole CoreCLR host. This is the specific mechanism the user
/// asked for by name ("through AssemblyLoadContext") in the M3 instruction - eventually meant to
/// replace the old VM's per-script <c>script_machine</c> lifecycle (GcLib/gstd/Script/
/// Script.hpp), which is not yet retired (see Scripting/DotNetHost.hpp's header comment).
/// </summary>
public sealed class ScriptLoadContext : AssemblyLoadContext
{
    private readonly AssemblyDependencyResolver _resolver;

    public ScriptLoadContext(string scriptAssemblyPath) : base(isCollectible: true)
    {
        _resolver = new AssemblyDependencyResolver(scriptAssemblyPath);
    }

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
        return path is not null ? LoadFromAssemblyPath(path) : null;
    }
}
