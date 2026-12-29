namespace Danmakufu.Host;

/// <summary>
/// What the original engine supplied around every stage script through its default system and player scripts
/// (script/default_system, script/player/default_player): the shot sheet, the player and (later) the HUD. Ported
/// once as framework code rather than as scripts to be loaded alongside - <see cref="Scheduler"/> starts it for
/// every script that runs on the stage.
/// </summary>
public static class StageFramework
{
    /// <summary>The folder of the engine's default HUD, background and shot pictures, relative to the engine folder.</summary>
    public const string DefaultSystemDirectory = "script/default_system/";

    /// <summary>The running default player, or null before the stage framework started.</summary>
    internal static PlayerScript? Player { get; private set; }

    /// <summary>How often the player was hit / used a bomb since the stage began (the boss scene's capture rules).</summary>
    internal static int PlayerShootdowns { get; set; }

    internal static int PlayerBombs { get; set; }

    /// <summary>Set by <c>CloseStage()</c>: the script asked for the stage to end immediately.</summary>
    /// <summary>
    /// A player script calls this when the player bombs (<see cref="Events.PlayerSpell"/>). A boss step that is a spell card
    /// is only "captured" (its bonus paid) when the player neither bombed nor was shot down during it.
    /// </summary>
    public static void CountBomb() => PlayerBombs++;

    /// <summary>A player script calls this when the player was shot down (<see cref="Events.PlayerShootdown"/>): see <see cref="CountBomb"/>.</summary>
    public static void CountShootdown() => PlayerShootdowns++;

    internal static bool StageClosed { get; set; }

    /// <summary>StartSlow / StopSlow.</summary>
    internal static SlowMotion Slow;

    internal static void SetSlow(int fps) => Slow = new SlowMotion(fps);

    /// <summary>True once the player has no lives left (state End).</summary>
    internal static bool PlayerIsOut => Player?.Player.State == PlayerState.End;

    internal static void End()
    {
        Player = null;
        BossScene.ForgetCurrent();
        Slow = default;
        Camera.ForgetSettings(); // the engine puts its camera back to the defaults when a stage ends
        PlayerShootdowns = 0;
        PlayerBombs = 0;
        StageClosed = false;
        Events.Reset();
    }

    /// <summary>
    /// Whether a stage gets a HUD and the magic circle: not when it asks for a
    /// <see cref="ScriptAttribute.CustomHud"/>.
    /// </summary>
    internal static bool DrawsSystemHud(ScriptAttribute? info) => info is not { CustomHud: true };

    // The default HUD of one stage: it comes and goes with it
    private static IEnumerable<Yield> RunHud()
    {
        var hud = new DefaultHud();
        while (true)
        {
            hud.Tick(HudState.Current(null), hud, Hud.StageScope);
            yield return Wait.Frame;
        }
    }

    internal static void Begin(TaskManager framework, ScriptAttribute? info, PlayerScript player, StageState? start = null, bool packageHud = false)
    {
        Events.Reset(); // no listener outlives its stage

        // The default enemy shot sheet (Default_ShotConst.txt's LoadEnemyShotData); DS.* ids refer to it.
        Shot.LoadEnemyShotData(DefaultSystemDirectory + "Default_ShotData.txt");

        Player = player;
        Player.Attach(framework);
        TaskManager.RunScriptCode(() =>
        {
            Player.Create();
            start?.Apply(); // what was carried over goes over the player's own starting values
            Player.Run(framework); // the player's tasks start at once, as those its @Initialize started
        });

        if (DrawsSystemHud(info))
        {
            if (!packageHud) framework.AddNextFrame(RunHud()); // (a package with a HUD of its own runs that one)
            framework.AddNextFrame(MagicCircle.Watch(framework));
        }

        // The IceMountain background
        if (info is not null && info.Background.Contains("IceMountain", StringComparison.OrdinalIgnoreCase))
            framework.AddNextFrame(IceMountainBackground.Run());
    }
}
