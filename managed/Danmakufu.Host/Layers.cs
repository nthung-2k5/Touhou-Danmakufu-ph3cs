namespace Danmakufu.Host;

/// <summary>
/// Named draw layers: where something is drawn, by name instead of by a layer and a render priority number.
/// <code>
/// Layers.Define("bomb", RenderLayer.World, 59);          // once, by the game (or the player script)
/// var flash = new Sprite2D { DrawLayer = "effects" };
/// </code>
/// A name stands for one of the three layers and the render priority inside it (0 to 100). The engine defines these, at the priorities
/// the original gave those things: background (20), player (30), enemies and items (40), bullets (50) and effects (60, above the bullets
/// and under the HUD), all on the world layer. A game adds its own, or moves these, with <see cref="Define"/>.
/// </summary>
public static class Layers
{
    private static readonly Dictionary<string, (RenderLayer Layer, int Priority)> s_named = new()
    {
        ["background"] = (RenderLayer.World, 20),
        ["player"] = (RenderLayer.World, 30),
        ["enemies"] = (RenderLayer.World, 40),
        ["items"] = (RenderLayer.World, 40),
        ["bullets"] = (RenderLayer.World, 50),
        ["effects"] = (RenderLayer.World, 60),
    };

    /// <summary>Gives <paramref name="name"/> a layer and a render priority within it (0 to 100). Objects already on it stay where they are.</summary>
    public static void Define(string name, RenderLayer layer, int priority)
    {
        ArgumentOutOfRangeException.ThrowIfLessThan(priority, 0);
        ArgumentOutOfRangeException.ThrowIfGreaterThan(priority, 100);
        s_named[name] = (layer, priority);
    }

    /// <summary>The layer and render priority of <paramref name="name"/>; throws if there is no such name.</summary>
    public static (RenderLayer Layer, int Priority) Get(string name) =>
        s_named.TryGetValue(name, out var entry) ? entry : throw new ArgumentException($"No draw layer named \"{name}\" (Layers.Define makes one).", nameof(name));

    /// <summary>True if <paramref name="name"/> has been defined.</summary>
    public static bool Has(string name) => s_named.ContainsKey(name);
}
