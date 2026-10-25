namespace Danmakufu.Host;

/// <summary>
/// A playable character (the old <c>#TouhouDanmakufu[Player]</c> scripts): creates the stage's player object and drives it -
/// pose, shots, bombs, effects. Mark the subclass with <see cref="ScriptAttribute"/> (<see cref="ScriptType.Player"/>) so the
/// player-select screen lists it; the stage loads the chosen one next to the stage script.
/// </summary>
public abstract class PlayerScript : StageEventHandler
{
    /// <summary>The player object; valid after <see cref="Create"/>.</summary>
    public Player Player { get; protected set; } = null!;

    /// <summary>Creates the player object and loads what it needs (called before the stage script's Initialize, so scripts can fetch the player there).</summary>
    public abstract void Create();

    /// <summary>Starts the player's tasks in the stage framework's task manager.</summary>
    public abstract void Run(TaskManager tasks);
}

/// <summary>Which player script a stage uses: the DLL (relative to the executable) and the class inside it.</summary>
public sealed record PlayerChoice(string AssemblyPath, string TypeName)
{
    /// <summary>The player a stage gets when none was chosen (the original's Default_Player_Rumia).</summary>
    public static PlayerChoice Default { get; } =
        new("script/player/default_player/DefaultPlayer.dll", "DefaultPlayer.RumiaPlayer");
}
