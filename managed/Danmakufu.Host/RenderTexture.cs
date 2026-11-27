using System.Runtime.InteropServices;

namespace Danmakufu.Host;

/// <summary>
/// Render-to-texture (the old <c>RenderToTextureA1/B1</c>) and hiding render priorities (<c>SetInvalidRenderPriorityA1</c>).
/// Targets are named textures the size of the render area - the three reserved ones (<see cref="Reserved"/>) are free
/// to use. Pass names to <see cref="DanmakufuObject.SetTexture"/> like file paths. Requests are carried out at the end
/// of the frame, in order, before the layers are drawn.
/// </summary>
public static partial class RenderTexture
{
    /// <summary>The name of reserved render target <paramref name="index"/> (0-2) - GetReservedRenderTargetName.</summary>
    public static string Reserved(int index) => $"__RESERVED_RENDER_TARGET__{index}";

    /// <summary>
    /// RenderToTextureA1: draws render priorities <paramref name="priorityMin"/>..<paramref name="priorityMax"/> of <paramref name="layer"/>
    /// into <paramref name="target"/>, hidden ones included. World content appears inside the stage frame's rectangle of
    /// the texture, laid out as on screen.
    /// </summary>
    public static void Render(string target, RenderLayer layer, int priorityMin, int priorityMax, bool clear = true) =>
        Dnh_RenderToTexture(target, (int)layer, priorityMin, priorityMax, clear ? 1 : 0);

    /// <summary>RenderToTextureB1: draws one object into <paramref name="target"/> in screen coordinates, even if it is hidden.</summary>
    public static void RenderObject(string target, DanmakufuObject obj, bool clear = false) =>
        Dnh_RenderObjectToTexture(target, obj.Handle, clear ? 1 : 0);

    /// <summary>Hides or shows a range of render priorities on screen; their objects can still be drawn into textures. (SetInvalidRenderPriorityA1)</summary>
    public static void SetRenderPrioritiesVisible(RenderLayer layer, int priorityMin, int priorityMax, bool visible) =>
        Dnh_SetRenderPriorityVisible((int)layer, priorityMin, priorityMax, visible ? 1 : 0);

    /// <summary>Everything visible again. (ClearInvalidRenderPriority)</summary>
    public static void ClearHiddenRenderPriorities() => Dnh_ClearRenderPriorityVisibility();
}
