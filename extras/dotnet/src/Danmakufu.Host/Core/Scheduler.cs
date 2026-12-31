using System.Collections.Concurrent;
using System.Reflection;
using System.Runtime.CompilerServices;
using System.Runtime.Loader;

namespace Danmakufu;

/// <summary>
/// What the old scheduler kept besides the tasks: the run a replay can be saved from, and where each script's folder is.
/// (Loading, ticking and unloading scripts is the executor's job now - DotNetBackend.)
/// </summary>
public static class Scheduler
{
    /// <summary>What the end scene needs to save a replay of the stage script that just ran.</summary>
/// <param name="ScriptName">The stage script's name.</param>
/// <param name="Run">The run, with how it ended.</param>
/// <param name="Replay">What was recorded.</param>
    public sealed record LastRunInfo(string ScriptName, StageRun Run, StageReplay Replay);

    /// <summary>The stage that ran last, for the end screen's "save replay"; null before any.</summary>
    public static LastRunInfo? LastRun { get; internal set; }

    /// <summary>A recorded stage the next stage script to start plays back (the replay test), instead of recording a new one.</summary>
    internal static StageReplay? PendingReplay { get; set; }

    // An assembly the engine loaded from memory has no Location: the folder each script DLL came from is told to us at start
    private static readonly ConditionalWeakTable<Assembly, string> Directories = new();

    // The same, by the name of the load context the engine made for the script: known before the script's first line runs
    private static readonly ConcurrentDictionary<string, string> ContextDirectories = new();

    internal static void Remember(Assembly assembly, string scriptDirectory) => Directories.AddOrUpdate(assembly, scriptDirectory);

    internal static void RememberContext(string contextName, string scriptDirectory) => ContextDirectories[contextName] = scriptDirectory;

    /// <summary>No script is loaded any more: their contexts' names are never used again.</summary>
    internal static void ForgetContexts() => ContextDirectories.Clear();

    /// <summary>
    /// The folder of the DLL <paramref name="assembly"/> was loaded from (usually <c>typeof(MyScript).Assembly</c>), relative to the
    /// executable and ending with '/' (absolute for a DLL outside the game folder, such as a project's output run with
    /// <c>dotnet run</c>); empty if unknown. It is the static form of <see cref="DanmakufuScript.ScriptDirectory"/>: it
    /// works in a static field initializer or a static helper, where there is no script instance to ask:
    /// <c>static readonly string Dir = Scheduler.DirectoryOf(typeof(MyScript).Assembly);</c>
    /// </summary>
    public static string DirectoryOf(Assembly assembly) => ScriptDirectoryOf(assembly);

    /// <summary>The folder of the DLL a script type was loaded from, relative to the executable (absolute outside it) and ending with '/' (empty if unknown).</summary>
    internal static string ScriptDirectoryOf(Assembly assembly)
    {
        if (Directories.TryGetValue(assembly, out string? known)) return known;
        if (AssemblyLoadContext.GetLoadContext(assembly)?.Name is { } name && ContextDirectories.TryGetValue(name, out string? byContext)) return byContext;

        // Loaded by ScriptLoadContext (the player): it knows the file
        string? path = ScriptLoadContext.PathOf(assembly);
        if (path is null || path.Length == 0) return "";
        string dir = Path.GetDirectoryName(Path.GetFullPath(path)) ?? "";
        string rel = Path.GetRelativePath(Directory.GetCurrentDirectory(), dir).Replace(Path.DirectorySeparatorChar, '/');
        if (rel is "." or "") return "";
        // Outside the game folder (a project's own output, started with --script-dir): the absolute folder
        if (rel.StartsWith("..", StringComparison.Ordinal) || Path.IsPathRooted(rel)) rel = dir.Replace(Path.DirectorySeparatorChar, '/');
        return rel.TrimEnd('/') + "/";
    }
}
