using System.ComponentModel;
using System.Reflection;

namespace Danmakufu.Host;

/// <summary>
/// Base class every precompiled script implements - the C# equivalent of the old Danmakufu language's
/// <c>@Initialize</c>/<c>@MainLoop</c> script events. Mark the subclass with <see cref="ScriptAttribute"/> so the
/// script-select screen lists it.
/// </summary>
/// <example>
/// <code>
/// [Script(ScriptType.Single, Id = "ring", Title = "Ring", Text = "A ring of bullets every second")]
/// public sealed class RingAttack : BossStep
/// {
///     public override double Life =&gt; 1500;
///     public override double TimerSeconds =&gt; 40;
///
///     public override void Initialize() =&gt; Boss.Collider(hurtbox: Collider.Circle(32), body: Collider.Circle(24));
///
///     public override IEnumerable&lt;Yield&gt; MainLoop()
///     {
///         AddTask(Work(), owner: Boss);   // ends with the boss
///         yield return Boss.Defeated;
///         Boss.Delete();
///     }
///
///     private IEnumerable&lt;Yield&gt; Work()
///     {
///         while (true)
///         {
///             Shot.Fire(Boss.X, Boss.Y, DS.RICE_S_BLUE, Motion.Linear(speed: 3), Shape.Ring(24));
///             yield return Wait.Frames(60);
///         }
///     }
/// }
/// </code>
/// </example>
public abstract class DanmakufuScript
{
    private TaskManager? _tasks;
    private StageRun? _stage; // set when the engine runs this script as a stage (see EngineStart)
    private string _scriptDirectory = "";

    /// <summary>Called by the engine right after construction, before <see cref="Initialize"/> - never call this yourself.</summary>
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

    private Hud? _hud;

    /// <summary>
    /// The package's HUD, on screen from stage to stage: <c>public MyPackage() => Hud = new MyHud();</c>. It takes the place of the one the
    /// stages this script starts (<see cref="StartStage"/>) would get, and is shown while one of them plays or is held. A stage with
    /// <see cref="ScriptAttribute.CustomHud"/> hides it. Another one can take its place at any time; one set in the middle of a stage that
    /// started without any is shown from the next stage on. Null (the default): every stage has a HUD of its own.
    /// <para>For scripts that are no stage (<c>[Script(..., Stage = false)]</c>); setting it in a stage throws.</para>
    /// </summary>
    /// <exception cref="InvalidOperationException">The script is a stage: only a package script has a HUD to set.</exception>
    protected Hud? Hud
    {
        get => _hud;
        set
        {
            if (value is not null && (GetType().GetCustomAttribute<ScriptAttribute>()?.Stage ?? true))
                throw new InvalidOperationException($"{GetType().Name} is a stage, and Hud is for package scripts ([Script(ScriptType.Package, Stage = false)]). A stage draws its own HUD with CustomHud = true.");
            _hud = value;
        }
    }

    /// <summary>Called once, synchronously, before <see cref="MainLoop"/>'s first frame.</summary>
    public virtual void Initialize() { }

    /// <summary>
    /// The script's main body, a task added after Initialize, so it runs after the tasks Initialize started
    /// (see <see cref="TaskManager"/>).
    /// <c>yield return Wait.Frame;</c> once per frame is the direct equivalent of the old language's
    /// <c>yield;</c>/<c>wait(1);</c>. Falling off the end ends this task, same as the old VM's
    /// thread finishing - but the script itself keeps running as long as any task it spawned
    /// via <see cref="AddTask(IEnumerable{Yield}, ITaskOwner?)"/> is still alive, matching original Danmakufu.
    /// </summary>
    public abstract IEnumerable<Yield> MainLoop();

    /// <summary>
    /// Spawns a new concurrent task in this script's own <see cref="TaskManager"/> - the managed
    /// equivalent of spawning a sub-thread in the old VM. Runs alongside <see cref="MainLoop"/>
    /// and every other already-running task, in the order AddTask was called. It starts at once, as a task call of the old VM did: it
    /// runs up to its first wait before AddTask returns, then the caller (a task, a listener, Initialize) carries on (see
    /// TaskManager). The handle tells whether the task has ended and can stop it; ignore it if you need
    /// neither.
    /// <para>
    /// With an <paramref name="owner"/> the task belongs to that object (a stage or drawn object, or any <see cref="ITaskOwner"/>): it
    /// ends at the wait it is in once the object is deleted, and so do the tasks it adds. No more <c>while (!Boss.IsDeleted)</c> loops:
    /// <code>AddTask(Work(), owner: Boss);</code>
    /// </para>
    /// </summary>
    /// <exception cref="InvalidOperationException">The script is not running yet (in its constructor, say).</exception>
    protected TaskHandle AddTask(IEnumerable<Yield> routine, ITaskOwner? owner = null) => AttachedTasks.Add(routine, owner);

    private TaskManager AttachedTasks => _tasks ?? throw new InvalidOperationException(
        "AddTask can only be called once the script has been loaded (not from a constructor) - the TaskManager isn't attached yet.");

    /// <summary>
    /// <see cref="AddTask(IEnumerable{Yield}, ITaskOwner?)"/> for an async lambda: <c>AddTask(async () => { await Wait.Frames(10); Flash(); });</c>.
    /// The lambda is a <see cref="DanmakuTask"/>, so its awaits are frame waits; it is called once, here, and its code starts as any
    /// added task's.
    /// </summary>
    protected TaskHandle AddTask(Func<DanmakuTask> body, ITaskOwner? owner = null)
    {
        ArgumentNullException.ThrowIfNull(body);
        return AddTask(body(), owner);
    }

    /// <summary>
    /// The old <c>LoadScript</c> + <c>StartScript</c>: runs <paramref name="child"/> as a script of its own (own tasks,
    /// own <see cref="ScriptDirectory"/>) alongside this one. Check <see cref="ChildScript.IsClosed"/> to wait for it.
    /// </summary>
    protected ChildScript StartScript(DanmakufuScript child)
    {
        var tasks = new TaskManager();
        child.Attach(tasks, Scheduler.ScriptDirectoryOf(child.GetType().Assembly));
        TaskManager.RunScriptCode(child.Initialize);
        tasks.AddNextFrame(child.MainLoop());

        var handle = new ChildScript(tasks);
        AttachedTasks.AddNextFrame(handle.Pump()); // (a started script runs from the next frame, as in the original)
        return handle;
    }

    /// <summary>
    /// Starts <paramref name="scene"/> alongside this script, on tasks of its own (as <see cref="StartScript"/>), and returns it: await it for
    /// its result, or watch <see cref="SceneRun{T}.IsDone"/>. It first runs next frame, like a started script (a task added now starts
    /// at once).
    /// </summary>
    protected SceneRun<T> StartScene<T>(Scene<T> scene)
    {
        var run = SceneRun<T>.Create(scene);
        AttachedTasks.AddNextFrame(run.Pump());
        return run;
    }

    /// <summary>Plays <paramref name="scene"/> to its end and returns its result: <c>var choice = await PlayScene(new Title());</c>.</summary>
    protected async DanmakuTask<T> PlayScene<T>(Scene<T> scene) => await StartScene(scene);

    /// <summary>
    /// Plays <paramref name="main"/> as a stage with the default player and HUD around it (the old <c>InitializeStageScene</c> +
    /// <c>SetStageMainScript</c> + <c>StartStageScene</c>). For package scripts: poll <see cref="StageRun.IsFinished"/> /
    /// <see cref="StageRun.Result"/> to follow it. The stage is cleaned up when it ends; only one can run at a time.
    /// <paramref name="player"/> picks the player script (default: the original's Rumia). With a <paramref name="replay"/> the stage's keys are recorded into it (empty), or played back from it (recorded).
    /// <para>
    /// With <paramref name="holdWhenOver"/> an ended stage is not cleaned up: it stays on screen, frozen, until
    /// <see cref="StageRun.Close"/>, so the package can show its game over (with <see cref="StageRun.Continue"/>), retry or stage clear
    /// screen over it. A stage whose player goes out is held at once; a cleared one after its <see cref="StageRun.EndDelayFrames"/>.
    /// Starting the next stage closes a held one.
    /// </para>
    /// <para>
    /// With <paramref name="transitionFade"/> &gt; 0, the engine captures and holds the previous screen before closing any
    /// held stage, and fades it out over <paramref name="transitionFade"/> frames once the new stage has rendered its initial
    /// frames, avoiding black flashes between stages. <paramref name="transitionArea"/> is what that picture covers; left out, it is the whole
    /// screen, unless this package's <see cref="Hud"/> is on screen and stays: then only the stage frame, so the HUD goes on live.
    /// </para>
    /// <para>
    /// A stage starts afresh, unless <paramref name="carry"/> says what it goes on from: score, graze, points, lives, bombs, power
    /// and the place of the player, usually the <see cref="StageRun.EndState"/> of the stage before. It goes over what the player script gives its player. A recording
    /// keeps it (<see cref="StageReplay.Start"/>), and a stage that plays a replay back starts with what the recorded one did instead.
    /// </para>
    /// <para>
    /// <paramref name="carryAreas"/> names the <see cref="CommonData"/> areas that go from stage to stage (a gauge, collected items ...).
    /// They are there for every stage anyway; naming them makes a recording keep them as they are when the stage starts, and playing it
    /// back put them back.
    /// </para>
    /// </summary>
    /// <exception cref="InvalidOperationException">The player script cannot be loaded, the replay cannot be played (one of its bullet programs has changed), or a carried area is too big for a replay.</exception>
    protected StageRun StartStage(
        DanmakufuScript main, StageReplay? replay = null, PlayerChoice? player = null, bool holdWhenOver = false,
        int transitionFade = 0, StageState? carry = null, IEnumerable<string>? carryAreas = null, TransitionArea? transitionArea = null)
    {
        ArgumentNullException.ThrowIfNull(main);
        TaskManager tasks = AttachedTasks;
        var info = main.GetType().GetCustomAttribute<ScriptAttribute>();
        bool showsHud = Hud is not null && StageFramework.DrawsSystemHud(info);
        if (transitionFade > 0)
            StageRun.HoldTransition(transitionArea ?? (showsHud && PackageHud.IsShown ? TransitionArea.Frame : TransitionArea.Screen));

        StageRun run;
        try
        {
            if (StageRun.Active is { IsHeld: true } held) held.Close(); // (a held stage is still there until it is closed)

            run = new StageRun(
                main, Scheduler.ScriptDirectoryOf(main.GetType().Assembly), info, replay, player, carry, carryAreas, packageHud: Hud is not null,
                resetStageOnFinish: true) // the stage's objects, shots and player go away with it
            {
                HoldWhenOver = holdWhenOver,
            };
        }
        catch
        {
            if (transitionFade > 0) Transition.Clear();
            throw;
        }
        if (transitionFade > 0) run.OwnTransition(transitionFade);
        if (!showsHud) PackageHud.Hide(); // (the stage draws its own)
        tasks.AddNextFrame(PumpStage(run, showsHud)); // (a started stage runs from the next frame, as a started script)
        return run;
    }

    private IEnumerable<Yield> PumpStage(StageRun run, bool showsHud)
    {
        int ticks = 0;
        bool held = false, ended = false;
        try
        {
            // (a held stage waits here, frozen, until it is closed or continued)
            while (!run.IsFinished || run.IsHeld)
            {
                run.Tick();
                ticks++;
                if (ticks == 2) run.ReleaseTransition(); // (its first pictures are there now)
                held = run.IsHeld;
                ended = run.IsFinished && !held;
                if (showsHud) PackageHud.Tick(Hud, ended ? null : run); // after the stage, and also while it is held or paused
                yield return Wait.Frame;
            }

            // One the package terminated just now: it has until the next frame to start the next stage, so the HUD does not blink. (One that
            // ended by itself has had that; one the package closed is over at once.)
            if (showsHud && !held && !ended) yield return Wait.Frame;
        }
        finally
        {
            run.ReleaseTransition();
            // the package was stopped while its stage was still going, or still held
            if (!run.IsFinished || run.IsHeld) run.Release(resetStage: true);
            if (StageRun.Active is null) PackageHud.Hide(); // no other stage has taken over
        }
    }

    /// <summary>Ends the whole stage right now - no end delay (the old <c>CloseStgScene()</c>).</summary>
    protected void CloseStage()
    {
        StageFramework.StageClosed = true;
        CloseScript();
    }

    /// <summary>Ends this script at the end of the current frame - every task it started stops (the old <c>CloseScript(GetOwnScriptID())</c>).</summary>
    protected void CloseScript() => _tasks?.StopAllAtEndOfTick();

    // ---- the engine's side: called by the executor through Coral, never by a script ----

    private static int _ticks;

    /// <summary>
    /// Engine entry: starts this script the way the old scheduler did. A stage script (the default) gets the stage framework,
    /// the player and a key recording around it; any other script just runs its tasks. 1 if it started, 0 if not (the reason
    /// is on stderr). <paramref name="playerPath"/>/<paramref name="playerType"/> pick the player script; empty is the default.
    /// </summary>
    [EditorBrowsable(EditorBrowsableState.Never)]
    public int EngineStart(string scriptDirectory, string playerPath, string playerType)
    {
        try
        {
            ScriptLog.ForgetRepeats();
            Scheduler.Remember(GetType().Assembly, scriptDirectory);
            var info = GetType().GetCustomAttribute<ScriptAttribute>();
            if (info?.Stage ?? true)
            {
                // Every stage script records its keys, so the end scene can offer to save a replay
                StageReplay replay = Scheduler.PendingReplay ?? new StageReplay();
                Scheduler.PendingReplay = null;
                PlayerChoice? player = playerPath.Length > 0 && playerType.Length > 0 ? new PlayerChoice(playerPath, playerType) : null;
                _stage = new StageRun(this, scriptDirectory, info, replay, player);
                _stage.EnablePauseMenu(); // a stage run from the list has the engine's pause menu (a package's StartStage does not)
                Scheduler.LastRun = new Scheduler.LastRunInfo(GetType().FullName ?? GetType().Name, _stage, replay);
            }
            else
            {
                _tasks = new TaskManager();
                Attach(_tasks, scriptDirectory);
                TaskManager.RunScriptCode(Initialize);
                _tasks.AddNextFrame(MainLoop()); // after the tasks Initialize started
            }
            return 1;
        }
        catch (Exception ex)
        {
            ScriptLog.Error($"Starting {GetType().FullName}", ex);
            _stage?.Release(resetStage: false);
            _tasks?.Clear();
            return 0;
        }
    }

    /// <summary>Engine entry: one frame. 1 while the script (or, for a stage, the stage) goes on, 0 once it is over.</summary>
    [EditorBrowsable(EditorBrowsableState.Never)]
    public int EngineTick()
    {
        if (++_ticks % 60 == 0) ScriptLoadContext.CheckRetired();

        if (_stage is not null)
        {
            _stage.Tick();
            return _stage.IsFinished ? 0 : 1;
        }
        if (_tasks is null) return 0;

        _tasks.Tick();
        return _tasks.Count > 0 ? 1 : 0; // done once MainLoop and every task it (transitively) spawned have finished
    }

    /// <summary>Engine entry: the script is being unloaded.</summary>
    [EditorBrowsable(EditorBrowsableState.Never)]
    public void EngineStop()
    {
        _stage?.Release(resetStage: false);
        _tasks?.Clear();
        PackageHud.Drop();
    }

    /// <summary>Waits <paramref name="count"/> frames - use as <c>yield return Frames(60);</c> (the old <c>loop(60){yield;}</c> / <c>wait(60)</c>).</summary>
    protected static IEnumerable<Yield> Frames(int count)
    {
        for (int i = 0; i < count; i++) yield return Wait.Frame;
    }
}

/// <summary>A script started by another one (<see cref="DanmakufuScript.StartScript"/>).</summary>
/// <example>
/// <code>
/// ChildScript child = StartScript(new PauseMenu());
/// yield return Wait.Frames(600);
/// if (!child.IsClosed) child.Close();   // ends its tasks now
/// </code>
/// </example>
public sealed class ChildScript
{
    private readonly TaskManager _tasks;

    internal ChildScript(TaskManager tasks) => _tasks = tasks;

    /// <summary>True once the child has finished (or was closed).</summary>
    public bool IsClosed => _tasks.Count == 0;

    /// <summary>Stops the child (the old <c>CloseScript(id)</c>).</summary>
    public void Close() => _tasks.StopAllAtEndOfTick();

    internal IEnumerable<Yield> Pump()
    {
        try
        {
            while (_tasks.Count > 0)
            {
                _tasks.Tick();
                yield return Wait.Frame;
            }
        }
        finally
        {
            _tasks.Clear(); // the parent was stopped first: the child's tasks stop with it
        }
    }
}
