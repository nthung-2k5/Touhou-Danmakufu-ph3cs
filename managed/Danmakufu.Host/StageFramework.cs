namespace Danmakufu.Host;

/// <summary>
/// What the original engine supplied around every stage script through its default system and player scripts
/// (script/default_system, script/player/default_player): the shot sheet, the player and (later) the HUD. Ported
/// once as framework code rather than as scripts to be loaded alongside - <see cref="Scheduler"/> starts it for
/// every script that runs on the stage.
/// </summary>
public static class StageFramework
{
    public const string DefaultSystemDirectory = "script/default_system/";

    /// <summary>The running default player, or null before the stage framework started.</summary>
    internal static PlayerScript? Player { get; private set; }

    /// <summary>How often the player was hit / used a bomb since the stage began (the boss scene's capture rules).</summary>
    internal static int PlayerShootdowns { get; set; }

    internal static int PlayerBombs { get; set; }

    /// <summary>Set by <c>CloseStage()</c>: the script asked for the stage to end immediately.</summary>
    internal static bool StageClosed { get; set; }

    /// <summary>True once the player has no lives left (state End).</summary>
    internal static bool PlayerIsOut => Player?.Player.State == PlayerState.End;

    internal static void End()
    {
        Player = null;
        PlayerShootdowns = 0;
        PlayerBombs = 0;
        StageClosed = false;
    }

    internal static void Begin(TaskManager framework, ScriptAttribute? info, PlayerScript player)
    {
        // The default enemy shot sheet (Default_ShotConst.txt's LoadEnemyShotData); DS.* ids refer to it.
        Shot.LoadEnemyShotData(DefaultSystemDirectory + "Default_ShotData.txt");

        Player = player;
        Player.Create();
        Player.Run(framework);

        framework.Add(new SystemHud().Run());
        framework.Add(MagicCircle.Watch(framework));

        // The IceMountain background
        if (info is not null && info.Background.Contains("IceMountain", StringComparison.OrdinalIgnoreCase))
            framework.Add(IceMountainBackground.Run());
    }
}
