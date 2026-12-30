namespace Danmakufu.Host;

/// <summary>What kind of script a class is: the old <c>#TouhouDanmakufu[Single|Plural|Stage|Package|Player]</c> header.</summary>
public enum ScriptType
{
    /// <summary>One boss attack or spell card: a <see cref="BossStep"/> (<c>#TouhouDanmakufu[Single]</c>).</summary>
    Single = 0,
    /// <summary>A boss fight of several steps (<c>[Plural]</c>).</summary>
    Plural = 1,
    /// <summary>A stage (<c>[Stage]</c>).</summary>
    Stage = 2,
    /// <summary>A whole game: title, stages, menus (<c>[Package]</c>); not run as a stage.</summary>
    Package = 3,
    /// <summary>A player character: a <see cref="PlayerScript"/> (<c>[Player]</c>).</summary>
    Player = 4,
}

/// <summary>
/// Marks a <see cref="DanmakufuScript"/> subclass as a script the engine's script-select screen lists, the
/// equivalent of the old <c>#TouhouDanmakufu[..] #Title[..] #Text[..] #Image[..]</c> script header. The engine reads
/// this straight from the assembly's metadata (<see cref="ScriptCatalog"/>) WITHOUT loading or running the DLL, so
/// every argument must be a compile-time constant. One DLL may contain several scripts.
/// </summary>
/// <param name="type">What kind of script it is.</param>
/// <example>
/// <code>
/// [Script(ScriptType.Stage, Id = "forest", Title = "Forest", Text = "The first stage", ReplayName = "Forest")]
/// public sealed class Forest : DanmakufuScript
/// {
///     public override IEnumerable&lt;Yield&gt; MainLoop()
///     {
///         yield return Wait.Frames(120);
///     }
/// }
/// </code>
/// </example>
[AttributeUsage(AttributeTargets.Class, AllowMultiple = false, Inherited = false)]
public sealed class ScriptAttribute(ScriptType type) : Attribute
{
    /// <summary>What kind of script it is.</summary>
    public ScriptType Type { get; } = type;

    /// <summary>Optional stable id (used by the old header's #ID); defaults to the class name.</summary>
    public string? Id { get; init; }

    /// <summary>Name shown in the script list (#Title). Scripts without a title are not listed.</summary>
    public string Title { get; init; } = "";

    /// <summary>Description shown under the list (#Text); supports the engine's text markup ([r], [font ..], [ruby ..]).</summary>
    public string Text { get; init; } = "";

    /// <summary>Preview image path (#Image). A leading "./" is relative to the script's DLL folder, otherwise relative to the executable.</summary>
    public string Image { get; init; } = "";

    /// <summary>Replay name shown for player scripts (#ReplayName).</summary>
    public string ReplayName { get; init; } = "";

    /// <summary>
    /// Run on the STG stage (default player, HUD, shot sheet, return to the list a few seconds after the script ends).
    /// Set false for scripts that only draw with the render-object API and manage their own lifetime.
    /// </summary>
    public bool Stage { get; init; } = true;

    /// <summary>
    /// The stage's background (<c>#Background</c>). A value with "IceMountain" in it, in any case, draws the engine's built-in ice
    /// mountains (<see cref="IceMountainBackground"/>); anything else draws nothing.
    /// </summary>
    public string Background { get; init; } = "";

    /// <summary>The system script it asks for (#System); kept as information, not used yet.</summary>
    public string System { get; init; } = "";

    /// <summary>
    /// The stage draws its own interface (Luau's <c>--@customHud true</c>): the stage framework then draws none of its own - no frame
    /// artwork, no Score / Graze / Player / Spell counters, no boss life bar, timer or spell-bonus text. Everything such a HUD shows can be read: <see cref="Stage.Score"/>, <see cref="Stage.Graze"/>,
    /// <see cref="Player.Current"/> (lives, bombs), <see cref="BossScene.Current"/> (life, steps, timer,
    /// <see cref="BossScene.SpellGained"/>), and <see cref="Stage.Frame"/> moves the playfield. A package's <see cref="Hud"/> is hidden
    /// during such a stage.
    /// </summary>
    public bool CustomHud { get; init; }

    /// <summary>
    /// Leaves the script out of the script-select screen (Luau's <c>--@hidden true</c>): for a stage only its package plays, say. It
    /// runs as any other: a package starts it, a <c>th_dnh.def</c> can name it, and a hidden player script is still offered by the
    /// scripts that name it in their <see cref="Players"/>.
    /// </summary>
    public bool Hidden { get; init; }

    /// <summary>Player scripts this script offers (#Player), empty = the default player list.</summary>
    public string[] Players { get; init; } = [];
}
