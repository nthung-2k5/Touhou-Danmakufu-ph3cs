using System.Reflection;

namespace Danmakufu.Host;

/// <summary>
/// Per-process script lifecycle manager - loads/unloads script assemblies (see
/// <see cref="ScriptLoadContext"/>) and owns one <see cref="TaskManager"/> per loaded script,
/// the managed equivalent of one <c>script_machine</c> per script in the old VM. A script ends once its
/// TaskManager empties out (its MainLoop and every task it ever spawned have all finished).
///
/// Scripts that run on the STG stage (the default; <see cref="ScriptAttribute.Stage"/>) also get the stage
/// framework (<see cref="StageFramework"/>: default player, system HUD ...) - see <see cref="StageRun"/>, which also
/// keeps the stage up for <see cref="EndDelayFrames"/> after the script finished so the last shots clear.
/// </summary>
public sealed class Scheduler
{
    public static Scheduler Instance { get; } = new();

    /// <summary>Frames the stage stays up after the script itself has finished.</summary>
    public const int EndDelayFrames = StageRun.EndDelayFrames;

    private sealed class LoadedScript
    {
        public required ScriptLoadContext Context;
        public TaskManager? Tasks; // scripts that don't run on the stage
        public StageRun? Stage; // stage scripts
    }

    /// <summary>What the end scene needs to save a replay of the stage script that just ran.</summary>
    public sealed record LastRunInfo(string ScriptName, StageRun Run, StageReplay Replay);

    public LastRunInfo? LastRun { get; private set; }

    private readonly Dictionary<int, LoadedScript> _scripts = new();
    private int _nextHandle = 1;
    private int _ticks;

    private Scheduler() { }

    public int LoadScript(string assemblyPath, string? typeName = null, PlayerChoice? player = null, StageReplay? replay = null)
    {
        var context = new ScriptLoadContext(assemblyPath);

        Assembly assembly;
        DanmakufuScript? script;
        try
        {
            // The engine's own scripts (the end scene) live in the host assembly, which must not be loaded twice
            assembly = string.Equals(Path.GetFileName(assemblyPath), "Danmakufu.Host.dll", StringComparison.OrdinalIgnoreCase)
                ? typeof(DanmakufuScript).Assembly
                : context.LoadScriptAssembly(assemblyPath);
            script = CreateScriptInstance(assembly, typeName);
        }
        catch (Exception ex)
        {
            Console.Error.WriteLine($"Failed to load script assembly '{assemblyPath}': {ex}");
            context.Retire();
            return 0;
        }

        if (script is null)
        {
            Console.Error.WriteLine($"'{assemblyPath}' has no public DanmakufuScript subclass{(typeName is null ? "" : $" named '{typeName}'")}.");
            context.Retire();
            return 0;
        }

        var info = script.GetType().GetCustomAttribute<ScriptAttribute>();
        var loaded = new LoadedScript { Context = context };

        try
        {
            string directory = ScriptDirectoryOf(assemblyPath);
            if (info?.Stage ?? true)
            {
                // Every stage script records its keys, so the end scene can offer to save a replay (or plays back the one it was given)
                replay ??= new StageReplay();
                loaded.Stage = new StageRun(script, directory, info, replay, player);
                LastRun = new LastRunInfo(script.GetType().FullName ?? script.GetType().Name, loaded.Stage, replay);
            }
            else
            {
                loaded.Tasks = new TaskManager();
                script.Attach(loaded.Tasks, directory);
                script.Initialize();
                loaded.Tasks.Add(script.MainLoop()); // MainLoop is always this script's first task
            }
        }
        catch (Exception ex)
        {
            Console.Error.WriteLine($"Script '{assemblyPath}' threw during Initialize/MainLoop setup: {ex}");
            loaded.Tasks?.Clear();
            context.Retire();
            return 0;
        }

        int handle = _nextHandle++;
        _scripts[handle] = loaded;
        return handle;
    }

    /// <summary>True while the script is loaded: running, or (stage scripts) in the wind-down after it finished.</summary>
    public bool IsRunning(int handle) => _scripts.ContainsKey(handle);

    public void UnloadScript(int handle)
    {
        if (!_scripts.Remove(handle, out LoadedScript? loaded)) return;
        loaded.Tasks?.Clear();
        loaded.Stage?.Release(resetStage: false);
        loaded.Context.Retire();
    }

    public void Tick()
    {
        if (++_ticks % 60 == 0) ScriptLoadContext.CheckRetired();

        // Snapshot handles first - a task can load/unload another script mid-tick.
        foreach (int handle in _scripts.Keys.ToArray())
        {
            if (!_scripts.TryGetValue(handle, out LoadedScript? loaded)) continue;

            if (loaded.Stage is not null)
            {
                loaded.Stage.Tick();
                if (loaded.Stage.IsFinished) UnloadScript(handle);
            }
            else if (loaded.Tasks is not null)
            {
                // Done once MainLoop and every task it (transitively) spawned have all finished.
                loaded.Tasks.Tick();
                if (loaded.Tasks.Count == 0) UnloadScript(handle);
            }
        }
    }

    internal static string ScriptDirectoryOf(Assembly assembly) => ScriptDirectoryOf(ScriptLoadContext.PathOf(assembly) ?? "");

    internal static string ScriptDirectoryOf(string assemblyPath)
    {
        if (assemblyPath.Length == 0) return "";
        string dir = Path.GetDirectoryName(Path.GetFullPath(assemblyPath)) ?? "";
        string rel = Path.GetRelativePath(Directory.GetCurrentDirectory(), dir).Replace('\\', '/');
        return rel is "." or "" ? "" : rel.TrimEnd('/') + "/";
    }

    private static DanmakufuScript? CreateScriptInstance(Assembly assembly, string? typeName)
    {
        if (typeName is not null)
        {
            Type? named = assembly.GetType(typeName, throwOnError: false);
            if (named is null || named.IsAbstract || !typeof(DanmakufuScript).IsAssignableFrom(named)) return null;
            return (DanmakufuScript?)Activator.CreateInstance(named);
        }

        foreach (Type type in assembly.GetTypes())
        {
            if (type.IsAbstract || !typeof(DanmakufuScript).IsAssignableFrom(type)) continue;
            return (DanmakufuScript?)Activator.CreateInstance(type);
        }
        return null;
    }
}
