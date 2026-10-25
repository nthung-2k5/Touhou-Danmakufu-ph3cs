using System.Reflection;

namespace Danmakufu.Host;

/// <summary>
/// Base class every precompiled script implements - the C# equivalent of the old Danmakufu language's
/// <c>@Initialize</c>/<c>@MainLoop</c> script events. Mark the subclass with <see cref="ScriptAttribute"/> so the
/// script-select screen lists it.
/// </summary>
public abstract class DanmakufuScript : StageEventHandler
{
    private TaskManager? _tasks;
    private string _scriptDirectory = "";

    /// <summary>Called by <see cref="Scheduler"/> right after construction, before <see cref="Initialize"/> - never call this yourself.</summary>
    internal void Attach(TaskManager tasks, string scriptDirectory)
    {
        _tasks = tasks;
        _scriptDirectory = scriptDirectory;
    }

    /// <summary>
    /// The folder this script's DLL lives in, relative to the executable and ending with '/'
    /// (the old <c>GetCurrentScriptDirectory()</c>): <c>ScriptDirectory + "ExRumia.png"</c>.
    /// </summary>
    protected string ScriptDirectory => _scriptDirectory;

    /// <summary>Called once, synchronously, before <see cref="MainLoop"/>'s first frame.</summary>
    public virtual void Initialize() { }

    /// <summary>
    /// The script's main body, registered as this script's first task (see <see cref="TaskManager"/>).
    /// <c>yield return null;</c> once per frame is the direct equivalent of the old language's
    /// <c>yield;</c>/<c>wait(1);</c>. Falling off the end ends this task, same as the old VM's
    /// thread finishing - but the script itself keeps running as long as any task it spawned
    /// via <see cref="AddTask"/> is still alive, matching original Danmakufu.
    /// </summary>
    public abstract IEnumerable<object?> MainLoop();

    /// <summary>
    /// Spawns a new concurrent task in this script's own <see cref="TaskManager"/> - the managed
    /// equivalent of spawning a sub-thread in the old VM. Runs alongside <see cref="MainLoop"/>
    /// and every other already-running task, in the order AddTask was called, starting on the
    /// NEXT frame rather than the one it was called during (see TaskManager).
    /// </summary>
    protected void AddTask(IEnumerable<object?> routine)
    {
        if (_tasks is null)
        {
            throw new InvalidOperationException(
                "AddTask can only be called once the script has been loaded (not from a constructor) - " +
                "the TaskManager isn't attached yet."
            );
        }
        _tasks.Add(routine);
    }

    /// <summary>
    /// The old <c>LoadScript</c> + <c>StartScript</c>: runs <paramref name="child"/> as a script of its own (own tasks,
    /// own <see cref="ScriptDirectory"/>) alongside this one. Check <see cref="ChildScript.IsClosed"/> to wait for it.
    /// </summary>
    protected ChildScript StartScript(DanmakufuScript child)
    {
        var tasks = new TaskManager();
        child.Attach(tasks, Scheduler.ScriptDirectoryOf(child.GetType().Assembly.Location));
        child.Initialize();
        tasks.Add(child.MainLoop());

        var handle = new ChildScript(tasks);
        AddTask(handle.Pump());
        return handle;
    }

    /// <summary>
    /// Plays <paramref name="main"/> as a stage with the default player and HUD around it (the old <c>InitializeStageScene</c> +
    /// <c>SetStageMainScript</c> + <c>StartStageScene</c>). For package scripts: poll <see cref="StageRun.IsFinished"/> /
    /// <see cref="StageRun.Result"/> to follow it. The stage is cleaned up when it ends; only one can run at a time.
    /// <paramref name="player"/> picks the player script (default: the original's Rumia). With a <paramref name="replay"/> the stage's keys are recorded into it (empty), or played back from it (recorded).
    /// </summary>
    protected StageRun StartStage(DanmakufuScript main, StageReplay? replay = null, PlayerChoice? player = null)
    {
        var info = main.GetType().GetCustomAttribute<ScriptAttribute>();
        var run = new StageRun(main, Scheduler.ScriptDirectoryOf(main.GetType().Assembly.Location), info, replay, player)
        {
            ResetStageOnFinish = true, // the stage's objects, shots and player go away with it
        };
        AddTask(PumpStage(run));
        return run;
    }

    private static IEnumerable<object?> PumpStage(StageRun run)
    {
        while (!run.IsFinished)
        {
            run.Tick();
            yield return null;
        }
    }

    /// <summary>Ends the whole stage right now - no end delay (the old <c>CloseStgScene()</c>).</summary>
    protected void CloseStage()
    {
        StageFramework.StageClosed = true;
        CloseScript();
    }

    /// <summary>Ends this script at the end of the current frame - every task it started stops (the old <c>CloseScript(GetOwnScriptID())</c>).</summary>
    protected void CloseScript() => _tasks?.RequestStop();

    /// <summary>Waits <paramref name="count"/> frames - use as <c>yield return Frames(60);</c> (the old <c>loop(60){yield;}</c> / <c>wait(60)</c>).</summary>
    protected static IEnumerable<object?> Frames(int count)
    {
        for (int i = 0; i < count; i++) yield return null;
    }
}

/// <summary>A script started by another one (<see cref="DanmakufuScript.StartScript"/>).</summary>
public sealed class ChildScript
{
    private readonly TaskManager _tasks;

    internal ChildScript(TaskManager tasks) => _tasks = tasks;

    /// <summary>True once the child has finished (or was closed).</summary>
    public bool IsClosed => _tasks.Count == 0;

    /// <summary>Stops the child (the old <c>CloseScript(id)</c>).</summary>
    public void Close() => _tasks.RequestStop();

    internal IEnumerable<object?> Pump()
    {
        while (_tasks.Count > 0)
        {
            _tasks.Tick();
            yield return null;
        }
    }
}
