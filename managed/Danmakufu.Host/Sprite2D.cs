using System.Runtime.InteropServices;

namespace Danmakufu.Host;

/// <summary>
/// A rectangle of a picture drawn in 2D (the old <c>ObjSprite2D_*</c> functions): set its texture, <see cref="SourceRect"/> and
/// <see cref="DestRect"/>, then place it with the members of <see cref="DanmakufuObject"/>.
/// </summary>
public sealed partial class Sprite2D : DanmakufuObject, IDisposable
{
    /// <summary>
    /// Deletes the object (the same as <see cref="DanmakufuObject.Delete"/>), so that <c>using var sprite = ...;</c> in a task removes it when
    /// the task ends or is stopped. Calling it twice, or after the stage ended, does nothing. Never needed for cleanup at the end of a stage:
    /// the engine removes everything a script made then.
    /// </summary>
    public void Dispose() => Delete();

    /// <summary>ObjPrim_Create(OBJ_SPRITE_2D): makes a 2D sprite; give it a texture and the rectangles.</summary>
    public Sprite2D() : base(Dnh_Sprite2D_Create()) { }

    /// <summary>ObjSprite2D_SetSourceRect: the part of the texture drawn, in texture pixels (x, y, width, height). Empty (all 0) at first: set it to show a picture.</summary>
    public RectF SourceRect
    {
        get;
        set
        {
            field = value;
            Dnh_Sprite2D_SetSourceRect(Handle, value.X, value.Y, value.Width, value.Height);
        }
    }

    /// <summary>ObjSprite2D_SetDestRect: where the picture is drawn, relative to <see cref="DanmakufuObject.Position"/>, in pixels (x, y, width, height). One pixel (0, 0, 1, 1) at first.</summary>
    public RectF DestRect
    {
        get;
        set
        {
            field = value;
            Dnh_Sprite2D_SetDestRect(Handle, value.X, value.Y, value.Width, value.Height);
        }
    } = new(0, 0, 1, 1);

    /// <summary>Centers the destination rect on the object's own position, sized to <see cref="SourceRect"/> - an action, not a settable value, since it's derived from other state.</summary>
    public void SetDestCenter() => Dnh_Sprite2D_SetDestCenter(Handle);
}
