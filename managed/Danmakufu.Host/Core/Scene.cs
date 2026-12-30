namespace Danmakufu.Host;

/// <summary>
/// A scene: a part of the game (a title screen, a boss fight, a stage's events) that runs on tasks of its own and ends with a result
/// of type <typeparamref name="T"/>. Scenes are started by other scripts and scenes and awaited like anything else, so a game is one tree:
/// <code>
/// public sealed class BossFight : Scene&lt;IReadOnlyList&lt;StepResult&gt;&gt;
/// {
///     protected override DanmakuTask&lt;IReadOnlyList&lt;StepResult&gt;&gt; Play() =&gt; BossScene.Fight(new Attack(), new Spell());
/// }
///
/// var results = await PlayScene(new BossFight());            // or: var fight = StartScene(new BossFight()); ... await fight;
/// </code>
/// <see cref="Play"/> is its main loop: the scene is over once it has returned and every task it added with <c>AddTask</c> has ended.
/// Closing the scene, or stopping the task that started it, stops them all. A scene is a script, so it can also be played on its own (with
/// a <see cref="ScriptAttribute"/>), its result then unused.
/// </summary>
public abstract class Scene<T> : DanmakufuScript
{
    private T _result = default!;

    /// <summary>True once <see cref="Play"/> has returned.</summary>
    public bool HasResult { get; private set; }

    /// <summary>What <see cref="Play"/> returned. Throws if it has not (yet).</summary>
    /// <exception cref="InvalidOperationException">The scene has no result: it has not ended, or was closed.</exception>
    public T Result => HasResult ? _result : throw new InvalidOperationException($"The scene {GetType().Name} has no result: it has not finished.");

    /// <summary>The scene: what it does, and what it ends with.</summary>
    protected abstract DanmakuTask<T> Play();

    /// <summary>Runs <see cref="Play"/> and keeps its result; a scene overrides <see cref="Play"/> instead.</summary>
    public sealed override IEnumerable<Yield> MainLoop() => Main();

    private async DanmakuTask Main()
    {
        _result = await Play();
        HasResult = true;
    }
}

/// <summary>A scene that is running (<see cref="DanmakufuScript.StartScene{T}"/>): await it for its result, ask it, or close it.</summary>
/// <example>
/// <code>
/// SceneRun&lt;StageResult&gt; ending = StartScene(new Ending());
/// while (!ending.IsDone)
/// {
///     if (Actions.Cancel.IsPressed) ending.Close();   // it then has no result
///     yield return Wait.Frame;
/// }
/// </code>
/// </example>
public sealed class SceneRun<T>
{
    private readonly TaskManager _tasks;
    private readonly Scene<T> _scene;

    // The scene on tasks of its own, initialized and its main loop added; whoever starts it ticks Pump().
    internal static SceneRun<T> Create(Scene<T> scene)
    {
        var tasks = new TaskManager();
        scene.Attach(tasks, Scheduler.ScriptDirectoryOf(scene.GetType().Assembly));
        TaskManager.RunScriptCode(scene.Initialize);
        tasks.AddNextFrame(scene.MainLoop());
        return new SceneRun<T>(tasks, scene);
    }

    internal SceneRun(TaskManager tasks, Scene<T> scene)
    {
        _tasks = tasks;
        _scene = scene;
    }

    /// <summary>
    /// True once its <c>Play</c> has returned and every task of the scene has ended (or it was closed). Seen in the frame the last of them
    /// ends, by the tasks that run after the scene's.
    /// </summary>
    public bool IsDone => _tasks.Count == 0;

    /// <summary>What the scene's <c>Play</c> returned. Throws if it has not (it is still running, or was closed first).</summary>
    public T Result => _scene.Result;

    /// <summary>True if it has a result (false while it runs, or if it was closed before its <c>Play</c> returned).</summary>
    public bool HasResult => _scene.HasResult;

    /// <summary>Stops the scene and all its tasks now (from one of its own tasks: at the end of the frame's tick).</summary>
    public void Close() => _tasks.Close();

    /// <summary>A wait for its end, for <c>Wait.Any</c> / <c>Wait.All</c> (it does not close the scene if it loses).</summary>
    public Yield Done => Wait.Until(() => IsDone);

    /// <summary>Lets an <c>async DanmakuTask</c> wait for it: <c>var result = await fight;</c>. Throws if it was closed without a result.</summary>
    public ResultAwaiter<T> GetAwaiter() => new(Done, () => _scene.Result);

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
            _tasks.Clear(); // the parent was stopped first: the scene's tasks stop with it
        }
    }
}
