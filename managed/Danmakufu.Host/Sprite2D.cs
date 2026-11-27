using System.Runtime.InteropServices;

namespace Danmakufu.Host;

/// <summary>
/// Managed wrapper over <c>ObjSprite2D</c> (a 4-vertex textured quad) - see
/// <c>GcLib/DxScriptInterop.hpp</c>'s Sprite2D section. Generic position/color/texture/shader
/// properties are inherited from <see cref="DanmakufuObject"/>.
/// </summary>
public sealed partial class Sprite2D : DanmakufuObject, IDisposable
{
    /// <summary>
    /// Deletes the object (the same as <see cref="DanmakufuObject.Delete"/>), so that <c>using var sprite = ...;</c> in a task removes it when
    /// the task ends or is stopped. Calling it twice, or after the stage ended, does nothing. Never needed for cleanup at the end of a stage:
    /// the engine removes everything a script made then.
    /// </summary>
    public void Dispose() => Delete();

    public Sprite2D() : base(Dnh_Sprite2D_Create()) { }

    public RectF SourceRect
    {
        get;
        set
        {
            field = value;
            Dnh_Sprite2D_SetSourceRect(Handle, value.X, value.Y, value.Width, value.Height);
        }
    }

    public RectF DestRect
    {
        get;
        set
        {
            field = value;
            Dnh_Sprite2D_SetDestRect(Handle, value.X, value.Y, value.Width, value.Height);
        }
    }

    /// <summary>Centers the destination rect on the object's own position, sized to <see cref="SourceRect"/> - an action, not a settable value, since it's derived from other state.</summary>
    /// <summary>ObjRender_SetPermitCamera: whether the <see cref="Camera2D"/> moves the object (it does by default).</summary>
    public bool PermitCamera
    {
        get;
        set
        {
            field = value;
            Dnh_Primitive2D_SetPermitCamera(Handle, value ? 1 : 0);
        }
    } = true;

    public void SetDestCenter() => Dnh_Sprite2D_SetDestCenter(Handle);
}
