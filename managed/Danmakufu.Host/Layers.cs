namespace Danmakufu.Host;

/// <summary>Where a draw layer is drawn; the spaces are drawn in this order.</summary>
public enum LayerSpace
{
    /// <summary>Behind the stage frame, in screen pixels: the frame picture, the side panel.</summary>
    Background,

    /// <summary>
    /// The stage frame, in its own pixels: the stage, the player, enemies, bullets, effects, the boss's HUD. 3D objects here are seen
    /// through the 3D camera; a layer's camera flag says whether the 2D camera (<see cref="Camera2D"/>) moves the rest.
    /// </summary>
    Frame,

    /// <summary>Over everything, in screen pixels: menus, fades, transitions.</summary>
    Screen,
}

/// <summary>
/// Named draw layers: where an object is drawn, by name. Each name says which space it is drawn in, whether the 2D camera moves it,
/// and where it sits among the other names of its space. Objects take a name (<see cref="DanmakufuObject.DrawLayer"/>);
/// render-to-texture and hidden bands take names too (<see cref="LayerRange"/>). There are no draw-order numbers in scripts.
/// <code>
/// Layers.Define("bomb", above: "bullets");                   // once, by the game (or the player script)
/// Layers.Define("cutin", below: "hud", camera: false);
/// var flash = new Sprite2D { DrawLayer = "bomb" };
/// var fade = new Sprite2D { DrawLayer = Layers.Default.Overlay };   // the engine's own names, as constants
/// </code>
/// The names that come with the engine, bottom to top, at the places the original drew those things:
/// <list type="bullet">
/// <item>background: backdrop, panel, panel.text</item>
/// <item>frame: background .. background.top (the stage background's band), player and magiccircle (together), enemies and items
/// (together), bullets, effects, effects.top - all moved by the 2D camera - then hud, hud.top, which stay put</item>
/// <item>screen: overlay, menu, menu.highlight, transition</item>
/// </list>
/// Objects on the same name are drawn in the order they were made, or by their <see cref="DanmakufuObject.DrawOrder"/>. The names
/// scripts define last until the last running script ends: the next run (a restart, a reload, another game) defines its own.
/// </summary>
public static class Layers
{
    /// <summary>
    /// The names of the draw layers that come with the engine, bottom to top in each space, so that a typo is a compile error:
    /// <c>DrawLayer = Layers.Default.Overlay</c>. Background and Screen layers cover the whole window, in window pixels; Frame layers are
    /// the STG frame's, in its own pixels and clipped to it.
    /// </summary>
    public static class Default
    {
        /// <summary>"backdrop" (Background space): the bottom of everything, behind the STG frame: the game's backdrop picture.</summary>
        public const string Backdrop = "backdrop";

        /// <summary>"panel" (Background space): the side panel around the STG frame.</summary>
        public const string Panel = "panel";

        /// <summary>"panel.text" (Background space): the side panel's text (score, lives).</summary>
        public const string PanelText = "panel.text";

        /// <summary>"background" (Frame space): the bottom of the STG frame: the stage background (moved by the 2D camera).</summary>
        public const string Background = "background";

        /// <summary>"background.top" (Frame space): the top of the stage background's band.</summary>
        public const string BackgroundTop = "background.top";

        /// <summary>"player" (Frame space): the player (drawn together with MagicCircle).</summary>
        public const string Player = "player";

        /// <summary>"magiccircle" (Frame space): magic circles (drawn together with Player).</summary>
        public const string MagicCircle = "magiccircle";

        /// <summary>"enemies" (Frame space): enemies and bosses (drawn together with Items).</summary>
        public const string Enemies = "enemies";

        /// <summary>"items" (Frame space): items (drawn together with Enemies).</summary>
        public const string Items = "items";

        /// <summary>"bullets" (Frame space): bullets and lasers.</summary>
        public const string Bullets = "bullets";

        /// <summary>"effects" (Frame space): effects over the bullets.</summary>
        public const string Effects = "effects";

        /// <summary>"effects.top" (Frame space): the top of the effects: the last layer the 2D camera moves.</summary>
        public const string EffectsTop = "effects.top";

        /// <summary>"hud" (Frame space): the boss's HUD inside the frame (life bar, timer); the camera does not move it.</summary>
        public const string Hud = "hud";

        /// <summary>"hud.top" (Frame space): over the HUD, still inside the frame.</summary>
        public const string HudTop = "hud.top";

        /// <summary>"overlay" (Screen space): over everything, on the whole window: fades, full-screen pictures.</summary>
        public const string Overlay = "overlay";

        /// <summary>"menu" (Screen space): menus.</summary>
        public const string Menu = "menu";

        /// <summary>"menu.highlight" (Screen space): a menu's selected item.</summary>
        public const string MenuHighlight = "menu.highlight";

        /// <summary>"transition" (Screen space): the top of everything: scene transitions.</summary>
        public const string Transition = "transition";
    }

    // Every layer has a number in the engine. The engine's own are drawn in the order of their numbers; a defined one gets the next
    // free number and a place in the engine's list, so there is always room between two others.
    private const int FirstDefined = 128, LastDefined = ushort.MaxValue;
    private static int s_nextId = FirstDefined;

    // The end of a range that is open at the top
    internal const int OpenEnd = -1;

    // The original's rule for the 2D camera: it moves the frame's priorities up to this one.
    private const int CameraLast = 69;

    private sealed record Entry(LayerSpace Space, int Id, bool Camera, string? Request);

    // The numbers of the names of each space, bottom to top (the same order as in the engine; names drawn together share one)
    private static readonly Dictionary<LayerSpace, List<int>> s_drawn = new()
    {
        [LayerSpace.Background] = [], [LayerSpace.Frame] = [], [LayerSpace.Screen] = [],
    };

    // The defined layers the engine has not been told of, in the order they were defined: it is when one of them is first used
    private static readonly List<(Entry Entry, int Reference, bool Above)> s_untold = [];

    private static readonly Dictionary<string, Entry> s_named = new();

    // The names ForgetScriptLayers keeps: the engine's own
    private static readonly HashSet<string> s_engineNames;

    static Layers()
    {
        Builtin(Default.Backdrop, LayerSpace.Background, 1);
        Builtin(Default.Panel, LayerSpace.Background, 5);
        Builtin(Default.PanelText, LayerSpace.Background, 10);

        Builtin(Default.Background, LayerSpace.Frame, 20);
        // The default background's own, here so that it has the same place in every run. (A script may define it as the Luau one does.)
        Builtin(IceMountainBackground.SpellLayer, LayerSpace.Frame, 24, $"{Default.Background}||");
        Builtin(Default.BackgroundTop, LayerSpace.Frame, 28);
        Builtin(Default.Player, LayerSpace.Frame, 30);
        Builtin(Default.MagicCircle, LayerSpace.Frame, 30);
        Builtin(Default.Enemies, LayerSpace.Frame, 40);
        Builtin(Default.Items, LayerSpace.Frame, 40);
        Builtin(Default.Bullets, LayerSpace.Frame, 50);
        Builtin(Default.Effects, LayerSpace.Frame, 60);
        Builtin(Default.EffectsTop, LayerSpace.Frame, 65);
        Builtin(Default.Hud, LayerSpace.Frame, 70);
        Builtin(Default.HudTop, LayerSpace.Frame, 75);

        Builtin(Default.Overlay, LayerSpace.Screen, 2);
        Builtin(Default.Menu, LayerSpace.Screen, 10);
        Builtin(Default.MenuHighlight, LayerSpace.Screen, 11);
        Builtin(Default.Transition, LayerSpace.Screen, 100);

        s_engineNames = [.. s_named.Keys];
    }

    // (called bottom to top)
    private static void Builtin(string name, LayerSpace space, int id, string? request = null)
    {
        s_named[name] = new Entry(space, id, space == LayerSpace.Frame && id <= CameraLast, request);
        var ids = s_drawn[space];
        if (ids.Count == 0 || ids[^1] != id) ids.Add(id);
    }

    private static int Position(Entry entry) => s_drawn[entry.Space].IndexOf(entry.Id);

    private static Entry Lookup(string name) =>
        s_named.TryGetValue(name, out var entry) ? entry : throw new ArgumentException($"No draw layer named \"{name}\" (Layers.Define makes one).", nameof(name));

    /// <summary>
    /// Makes the draw layer <paramref name="name"/>, <paramref name="above"/> or <paramref name="below"/> an existing one (exactly one of
    /// the two), in that one's space. <paramref name="camera"/> (frame only) says whether the 2D camera moves it; by default it does what
    /// the name it is put next to does. Defining a name again the same way does nothing (so every script that uses a name can define
    /// it); any other way is an error. The new layer is right next to the one given: of two put above the same one, the later is the
    /// lower.
    /// </summary>
    /// <exception cref="ArgumentException">Neither or both of <paramref name="above"/> and <paramref name="below"/> are given, the neighbour does not exist, or <paramref name="camera"/> is given for a layer outside the frame.</exception>
    /// <exception cref="InvalidOperationException">The name is defined already, placed another way.</exception>
    public static void Define(string name, string? above = null, string? below = null, bool? camera = null)
    {
        ArgumentNullException.ThrowIfNull(name);
        string request = $"{above}|{below}|{camera}";
        if (s_named.TryGetValue(name, out var existing))
        {
            if (existing.Request == request) return;
            throw new InvalidOperationException($"There is a draw layer named \"{name}\" already, placed another way.");
        }
        if ((above is null) == (below is null)) throw new ArgumentException("Layers.Define needs above or below (one of them).");
        string reference = (above ?? below)!;
        var next = Lookup(reference);
        var space = next.Space;
        if (camera is not null && space != LayerSpace.Frame) throw new ArgumentException("Only frame layers have a camera to follow.", nameof(camera));

        if (s_nextId > LastDefined) throw new InvalidOperationException("Too many draw layers.");

        var entry = new Entry(space, s_nextId++, space == LayerSpace.Frame && (camera ?? next.Camera), request);
        s_drawn[space].Insert(Position(next) + (above is not null ? 1 : 0), entry.Id);
        s_named[name] = entry;
        s_untold.Add((entry, next.Id, above is not null));
    }

    /// <summary>
    /// Drops the names scripts defined. This assembly is never unloaded, so without this one run's names would stay for the next. Only
    /// while no script is loaded. The engine drops its side when the next one starts.
    /// </summary>
    internal static void ForgetScriptLayers()
    {
        foreach (string name in s_named.Keys)
            if (!s_engineNames.Contains(name)) s_named.Remove(name);
        foreach (var ids in s_drawn.Values) ids.RemoveAll(id => id >= FirstDefined);
        s_untold.Clear();
        s_nextId = FirstDefined;
    }

    /// <summary>True if <paramref name="name"/> has been made.</summary>
    public static bool Has(string name) => s_named.ContainsKey(name);

    /// <summary>The space of <paramref name="name"/> and whether the 2D camera moves it; throws if there is no such name.</summary>
    /// <exception cref="ArgumentException">The name is not defined.</exception>
    public static (LayerSpace Space, bool Camera) Describe(string name)
    {
        var entry = Lookup(name);
        return (entry.Space, entry.Camera);
    }

    /// <summary>
    /// True if <paramref name="a"/> is drawn under <paramref name="b"/> (both in the same space; throws otherwise). Names drawn together
    /// (enemies, items) are neither.
    /// </summary>
    /// <exception cref="ArgumentException">One of the names is not defined, or the two are in different spaces.</exception>
    public static bool IsBelow(string a, string b)
    {
        Entry first = Lookup(a), second = Lookup(b);
        if (first.Space != second.Space) throw new ArgumentException($"{a} and {b} are not in the same space.");
        return Position(first) < Position(second);
    }

    // Tells the engine of the defined layers it does not know, if `entry` is a defined one: all of them, in the order they were defined,
    // as one may have been put next to another
    private static Entry Told(Entry entry)
    {
        if (entry.Id < FirstDefined) return entry;
        foreach (var (defined, reference, above) in s_untold)
            Dnh_Layer_Define((int)ToRenderLayer(defined.Space), defined.Id, reference, above ? 1 : 0, defined.Camera ? 1 : 0);
        s_untold.Clear();
        return entry;
    }

    /// <summary>The engine's layer and number for <paramref name="name"/>.</summary>
    internal static (RenderLayer Layer, int Id) Place(string name)
    {
        var entry = Told(Lookup(name));
        return (ToRenderLayer(entry.Space), entry.Id);
    }

    /// <summary>The engine's layer and the numbers <paramref name="range"/> goes from and to.</summary>
    internal static (RenderLayer Layer, int Low, int High) Resolve(LayerRange range)
    {
        Entry? from = range.From is null ? null : Told(Lookup(range.From));
        Entry? to = range.To is null ? null : Told(Lookup(range.To));
        var space = range.Space ?? from?.Space ?? to?.Space
            ?? throw new ArgumentException("A range of draw layers needs a name or a space.", nameof(range));
        if ((from is not null && from.Space != space) || (to is not null && to.Space != space))
            throw new ArgumentException("A range of draw layers stays in one space.", nameof(range));
        if (from is not null && to is not null && Position(from) > Position(to))
            throw new ArgumentException($"{range.From} is above {range.To}.", nameof(range));
        return (ToRenderLayer(space), from?.Id ?? 0, to?.Id ?? OpenEnd);
    }

    private static RenderLayer ToRenderLayer(LayerSpace space) => space switch
    {
        LayerSpace.Background => RenderLayer.Background,
        LayerSpace.Frame => RenderLayer.World,
        _ => RenderLayer.Stage,
    };
}

/// <summary>
/// A run of draw layers in one space, for <see cref="RenderTexture"/>: one name (<c>"background"</c>), from one name to another
/// (<see cref="Between"/>; either end may be left out for the bottom or the top of the space) or all of a space (<see cref="All"/>).
/// </summary>
/// <param name="From">The lowest layer of the run; null for the bottom of the space.</param>
/// <param name="To">The highest layer of the run; null for the top of the space.</param>
/// <param name="Space">The space, when neither end names a layer.</param>
/// <example>
/// <code>
/// RenderTexture.SetVisible("effects", false);   // one layer
/// RenderTexture.SetVisible(LayerRange.Between("background", "bullets"), true);
/// RenderTexture.SetVisible(LayerRange.All(LayerSpace.Screen), true);
/// </code>
/// </example>
public readonly record struct LayerRange(string? From, string? To, LayerSpace? Space = null)
{
    /// <summary>That draw layer alone.</summary>
    public static implicit operator LayerRange(string name) => new(name, name);

    /// <summary>From <paramref name="from"/> to <paramref name="to"/>, both included; null for the bottom or the top of the space.</summary>
    public static LayerRange Between(string? from, string? to) => new(from, to);

    /// <summary>Everything in <paramref name="space"/>.</summary>
    public static LayerRange All(LayerSpace space) => new(null, null, space);
}
