namespace Danmakufu.Host;

/// <summary>
/// What there is to show on a <see cref="Hud"/>, as it is now. Between two stages it keeps the last numbers, without the boss.
/// </summary>
public sealed record HudState
{
    /// <summary>The score (<see cref="Stage.Score"/>).</summary>
    public long Score { get; init; }

    /// <summary>The graze count (<see cref="Stage.Graze"/>).</summary>
    public long Graze { get; init; }

    /// <summary>The point items (<see cref="Stage.Point"/>).</summary>
    public long Point { get; init; }

    /// <summary>Lives left (<see cref="Player.Life"/>); below 0 once the player is out.</summary>
    public double Life { get; init; }

    /// <summary>Bombs left (<see cref="Player.Spell"/>).</summary>
    public double Spell { get; init; }

    /// <summary>The player's power (<see cref="Player.Power"/>).</summary>
    public double Power { get; init; }

    /// <summary>The boss fight that is running (<see cref="BossScene.Current"/>), for its life, timer and steps; null outside one.</summary>
    public BossScene? Boss { get; init; }

    /// <summary>The stage has ended and is held on screen (<see cref="StageRun.IsHeld"/>).</summary>
    public bool IsHeld { get; init; }

    /// <summary>The package has paused the stage (<see cref="StageRun.Paused"/>).</summary>
    public bool IsPaused { get; init; }

    internal static HudState Current(StageRun? run)
    {
        var state = new HudState
        {
            Score = Stage.Score,
            Graze = Stage.Graze,
            Point = Stage.Point,
            Boss = BossScene.Current,
            IsHeld = run is { IsHeld: true },
            IsPaused = run is { Paused: true },
        };
        return Player.Current is { } player ? state with { Life = player.Life, Spell = player.Spell, Power = player.Power } : state;
    }
}

/// <summary>
/// The heads-up display of a package: one HUD that stays on screen while the package swaps stages. Give it to the package's
/// <see cref="DanmakufuScript.Hud"/>; the engine updates it every frame after the stage, shows it while a stage plays or is held, and hides
/// it otherwise. Derive from <see cref="DefaultHud"/> to change parts of the engine's own, or from this to draw everything.
/// <para>
/// What a HUD makes in the methods below belongs to it: no stage's end takes it away. Make objects in <see cref="Create"/>, not in a
/// constructor or a field initializer. A HUD only shows: changing the stage from it, or using the stage's random numbers, would make
/// replays drift.
/// </para>
/// </summary>
/// <example>
/// <code>
/// public sealed class SmallHud : Hud
/// {
///     private Text? _score;
///
///     protected override void Create() =&gt;
///         _score = new Text { FontSize = 18, Position = new(440, 40), DrawLayer = Layers.Default.PanelText };
///
///     protected override void Update(HudState state) =&gt; _score!.Content = state.Score.ToString("N0");
/// }
/// </code>
/// </example>
public abstract class Hud
{
    // The scopes of Dnh_World_SetScope: who owns what is made
    internal const int StageScope = 1;
    internal const int HudScope = 2;

    private TaskManager? _tasks;
    private int _scope;
    private HudState _state = new();
    private object? _stage; // tells one stage from the next
    private object? _seenStage;

    /// <summary>Tells one stage from the next.</summary>
    internal object? CurrentStage => _stage;

    /// <summary>False hides the whole HUD, whatever its objects say.</summary>
    public bool Visible { get; set; } = true;

    /// <summary>Called once, before the first <see cref="Update"/>: make the objects here.</summary>
    protected virtual void Create() { }

    /// <summary>
    /// Called when a stage has started, before the first <see cref="Update"/> of it. The listeners of <see cref="Events"/> go with their
    /// stage: connect them here.
    /// </summary>
    protected virtual void OnStageStarted() { }

    /// <summary>Called every frame, after the stage, also while it is held or paused.</summary>
    protected abstract void Update(HudState state);

    /// <summary>
    /// Adds a task to the HUD's own, which go on from stage to stage; it starts at once, as <see cref="DanmakufuScript.AddTask(IEnumerable{Yield}, ITaskOwner?)"/>.
    /// Also when a stage's event adds it, what it makes belongs to the HUD.
    /// </summary>
    /// <exception cref="InvalidOperationException">Called in the HUD's constructor; add tasks from <see cref="Create"/> on.</exception>
    protected TaskHandle AddTask(IEnumerable<Yield> routine, ITaskOwner? owner = null)
    {
        TaskManager tasks = _tasks ?? throw new InvalidOperationException("A HUD adds tasks from Create on, not in its constructor.");
        TaskHandle? handle = null;
        InScope(() => handle = tasks.Add(routine, owner));
        return handle!;
    }

    /// <summary><see cref="AddTask(IEnumerable{Yield}, ITaskOwner?)"/> for an async lambda.</summary>
    protected TaskHandle AddTask(Func<DanmakuTask> body, ITaskOwner? owner = null)
    {
        ArgumentNullException.ThrowIfNull(body);
        return AddTask(body(), owner);
    }

    /// <summary>Runs <paramref name="code"/> with what it makes belonging to the HUD, whoever calls (a stage's event, say).</summary>
    internal void InScope(Action code)
    {
        int previous = TrySetWorldScope(_scope);
        try
        {
            code();
        }
        finally
        {
            TrySetWorldScope(previous);
        }
    }

    /// <summary>One frame of it, of the stage <paramref name="stage"/> stands for.</summary>
    internal void Tick(HudState state, object? stage, int scope)
    {
        _state = state;
        _stage = stage;
        if (_tasks is null)
        {
            _scope = scope;
            _tasks = new TaskManager();
            _tasks.AddNextFrame(Work());
        }
        InScope(_tasks.Tick);
    }

    /// <summary>Ends its tasks; it starts anew, from <see cref="Create"/>, when it is ticked again.</summary>
    internal void Stop()
    {
        _tasks?.Close();
        _tasks = null;
        _seenStage = null;
    }

    private IEnumerable<Yield> Work()
    {
        Create();
        while (true)
        {
            if (_stage != _seenStage)
            {
                _seenStage = _stage;
                OnStageStarted();
            }
            Update(_state);
            yield return Wait.Frame;
        }
    }
}

/// <summary>The HUD of the package that is running, over its stages (one package plays one stage at a time).</summary>
internal static class PackageHud
{
    private static Hud? _current;
    private static HudState? _lastState;
    private static StageRun? _lastRun;

    /// <summary>Whether it is on screen.</summary>
    public static bool IsShown { get; private set; }

    /// <summary>
    /// One frame of <paramref name="hud"/>, the package's, over <paramref name="run"/> (null: the stage has just ended, and the next may be
    /// about to start: it goes on showing what it did). Another HUD than the last time takes its place.
    /// </summary>
    public static void Tick(Hud? hud, StageRun? run)
    {
        if (hud != _current)
        {
            Drop();
            _current = hud;
        }
        if (hud is null) return;

        if (run is not null)
        {
            _lastRun = run;
            _lastState = HudState.Current(run);
        }
        else if (_lastState is not null)
        {
            _lastState = _lastState with { Boss = null }; // (it went with the stage)
        }
        else
        {
            return;
        }
        Show(hud.Visible);
        hud.Tick(_lastState, _lastRun, Hud.HudScope);
    }

    public static void Hide()
    {
        if (IsShown) Show(false);
    }

    /// <summary>Stops it and takes its objects away: its package is unloaded, or has another one.</summary>
    public static void Drop()
    {
        Hud? hud = _current;
        (_current, _lastState, _lastRun) = (null, null, null); // (nothing here may keep the package's assembly loaded)
        if (hud is null) return;
        hud.Stop();
        Hide();
        Dnh_World_ClearHud();
    }

    private static void Show(bool visible)
    {
        IsShown = visible;
        Dnh_World_SetHudVisible(visible ? 1 : 0);
    }
}
