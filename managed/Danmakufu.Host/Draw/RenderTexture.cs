using System.Runtime.InteropServices;

namespace Danmakufu.Host;

/// <summary>
/// Render-to-texture (the old <c>RenderToTextureA1/B1</c>) and hiding draw layers (<c>SetInvalidRenderPriorityA1</c>), by
/// <see cref="LayerRange"/>: a name, <c>LayerRange.Between("background", "background.top")</c> or <c>LayerRange.All(LayerSpace.Frame)</c>.
/// Targets are named textures the size of the render area - the three reserved ones (<see cref="Reserved"/>) are free
/// to use. Pass names to <see cref="TexturedObject.SetTexture"/> like file paths. Requests are carried out at the end
/// of the frame, in order, before the layers are drawn.
/// </summary>
/// <example>
/// <code>
/// RenderTexture.Create("mirror", 384, 448);
/// var mirror = new Sprite2D { DrawLayer = Layers.Default.Hud, Position = new(192, 224) };
/// mirror.SetTexture("mirror");
/// mirror.SetDestCenter();
/// while (true)
/// {
///     RenderTexture.Render("mirror", LayerRange.Between("background", "effects"));
///     yield return Wait.Frame;
/// }
/// </code>
/// </example>
public static partial class RenderTexture
{
    /// <summary>The name of reserved render target <paramref name="index"/> (0-2) - GetReservedRenderTargetName.</summary>
    public static string Reserved(int index) => $"__RESERVED_RENDER_TARGET__{index}";

    /// <summary>
    /// RenderToTextureA1: draws the draw layers of <paramref name="range"/> into <paramref name="target"/>, hidden ones included. The
    /// frame's layers appear inside the stage frame's rectangle of the texture, laid out as on screen.
    /// </summary>
    public static void Render(string target, LayerRange range, bool clear = true)
    {
        var (layer, low, high) = Layers.Resolve(range);
        Dnh_RenderToTexture(target, (int)layer, low, high, clear ? 1 : 0);
    }

    /// <summary>RenderToTextureB1: draws one object into <paramref name="target"/> in screen coordinates, even if it is hidden.</summary>
    public static void RenderObject(string target, DanmakufuObject obj, bool clear = false) =>
        Dnh_RenderObjectToTexture(target, obj.Handle, clear ? 1 : 0);

    /// <summary>Hides or shows the draw layers of <paramref name="range"/> on screen; their objects can still be drawn into textures. (SetInvalidRenderPriorityA1)</summary>
    public static void SetVisible(LayerRange range, bool visible)
    {
        var (layer, low, high) = Layers.Resolve(range);
        Dnh_SetRenderPriorityVisible((int)layer, low, high, visible ? 1 : 0);
    }

    /// <summary>Every draw layer visible again. (ClearInvalidRenderPriority)</summary>
    public static void ShowAll() => Dnh_ClearRenderPriorityVisibility();

    /// <summary>
    /// CreateRenderTarget / CreateRenderTargetEx: a render target of your own, <paramref name="width"/> x <paramref name="height"/>
    /// pixels (0, 0: the render size), kept until <see cref="Texture.Unload"/>. False if a picture of that name is in the way. A
    /// target that exists already keeps its size.
    /// </summary>
    public static bool Create(string name, int width = 0, int height = 0) => Dnh_RenderTarget_Create(name, width, height) != 0;

    /// <summary>
    /// ClearRenderTargetA1-A3: fills a render target with <paramref name="color"/> (transparent black when null) - all of it, or
    /// only <paramref name="rect"/> (pixels from its top-left corner) - at the end of the frame, in order with the render requests.
    /// </summary>
    public static void Clear(string name, Rgba? color = null, (int Left, int Top, int Right, int Bottom)? rect = null)
    {
        var c = color ?? new Rgba(0, 0, 0, 0);
        var (left, top, right, bottom) = rect ?? (0, 0, 0, 0);
        Dnh_RenderTarget_Clear(name, c.R, c.G, c.B, c.A, left, top, right, bottom, rect is null ? 0 : 1);
    }
}
