namespace Danmakufu.Host;

/// <summary>
/// A playable character (the old <c>#TouhouDanmakufu[Player]</c> scripts): creates the stage's player object and drives it -
/// pose, shots, bombs, effects. Mark the subclass with <see cref="ScriptAttribute"/> (<see cref="ScriptType.Player"/>) so the
/// player-select screen lists it; the stage loads the chosen one next to the stage script.
/// </summary>
/// <example>
/// <code>
/// [Script(ScriptType.Player, Id = "me", Title = "Me", Text = "A player of its own", ReplayName = "Me")]
/// public sealed class Me : PlayerScript
/// {
///     public override void Create()
///     {
///         Player = Player.Create();
///         Player.SetTexture(StageFramework.DefaultSystemDirectory + "Me.png");
///         Player.SetSourceRect(new RectF(0, 0, 32, 48));
///         Player.SetDestCenter();
///         Player.WalkSpeed = (4, 1.6);
///         Player.Collider(Collider.Circle(1), graze: 20);
///     }
///
///     public override void Run(TaskManager tasks)
///     {
///         tasks.Add(Fire());
///     }
///
///     private IEnumerable&lt;Yield&gt; Fire()
///     {
///         while (true)
///         {
///             if (Actions.Shot.IsDown &amp;&amp; Player.CanShoot) Shot.CreatePlayerShot(Player.X, Player.Y, 15, 270, 3, 1, 1);
///             yield return Wait.Frames(5);
///         }
///     }
/// }
/// </code>
/// </example>
public abstract class PlayerScript
{
    /// <summary>The player object; valid after <see cref="Create"/>.</summary>
    public Player Player { get; protected set; } = null!;

    /// <summary>Creates the player object and loads what it needs (called before the stage script's Initialize, so scripts can fetch the player there).</summary>
    public abstract void Create();

    /// <summary>Starts the player's tasks in the stage framework's task manager.</summary>
    public abstract void Run(TaskManager tasks);

    /// <summary>The stage framework's task manager, where the player's tasks run; set before <see cref="Run"/>.</summary>
    protected TaskManager Tasks { get; private set; } = null!;

    internal void Attach(TaskManager framework) => Tasks = framework;

    /// <summary>
    /// Starts <paramref name="scene"/> - a bomb, say - on tasks of its own, ticked among the player's: await it, watch it, or close it. It first
    /// runs next frame, like a started script (a task added now starts at once).
    /// </summary>
    protected SceneRun<T> StartScene<T>(Scene<T> scene)
    {
        var run = SceneRun<T>.Create(scene);
        Tasks.AddNextFrame(run.Pump());
        return run;
    }
}

/// <summary>Which player script a stage uses: the DLL (relative to the executable) and the class inside it.</summary>
/// <param name="AssemblyPath">The player script's DLL, relative to the executable.</param>
/// <param name="TypeName">The full name of the <see cref="PlayerScript"/> class in it.</param>
/// <example>
/// <code>
/// var choice = new PlayerChoice("script/MyGame/MyGame.dll", "MyGame.Me");
/// </code>
/// </example>
public sealed record PlayerChoice(string AssemblyPath, string TypeName)
{
    /// <summary>The player a stage gets when none was chosen (the original's Default_Player_Rumia).</summary>
    public static PlayerChoice Default { get; } =
        new("script/player/default_player/DefaultPlayer.dll", "DefaultPlayer.RumiaPlayer");
}
