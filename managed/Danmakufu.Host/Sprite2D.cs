using System.Runtime.InteropServices;

namespace Danmakufu.Host;

/// <summary>
/// A rectangle of a picture drawn in 2D (the old <c>ObjSprite2D_*</c> functions): give it a texture and place it with the members of
/// <see cref="DanmakufuObject"/>. <see cref="SourceRect"/> picks a part of the texture, <see cref="DestRect"/> the place and size it is drawn at.
/// </summary>
public sealed partial class Sprite2D : DanmakufuObject, IDisposable
{
    /// <summary>
    /// Deletes the object (the same as <see cref="DanmakufuObject.Delete"/>), so that <c>using var sprite = ...;</c> in a task removes it when
    /// the task ends or is stopped. Calling it twice, or after the stage ended, does nothing. Never needed for cleanup at the end of a stage:
    /// the engine removes everything a script made then.
    /// </summary>
    public void Dispose() => Delete();

    private RectF? _sourceRect, _destRect; // null until set: the engine knows what it draws with then

    /// <summary>ObjPrim_Create(OBJ_SPRITE_2D): makes a 2D sprite; give it a texture and the rectangles.</summary>
    public Sprite2D() : base(Dnh_Sprite2D_Create()) { }

    /// <summary>ObjSprite2D_SetSourceRect: the part of the texture drawn, in texture pixels (x, y, width, height). The whole texture until it is set.</summary>
    public RectF SourceRect
    {
        get => _sourceRect ?? SpriteRects.Read(Handle).Source;
        set
        {
            _sourceRect = value;
            Dnh_Sprite2D_SetSourceRect(Handle, value.X, value.Y, value.Width, value.Height);
        }
    }

    /// <summary>ObjSprite2D_SetDestRect: where the picture is drawn, relative to <see cref="DanmakufuObject.Position"/>, in pixels (x, y, width, height). Until it is set, as large as <see cref="SourceRect"/>, to the right and down from the position; one pixel (0, 0, 1, 1) without a texture.</summary>
    public RectF DestRect
    {
        get => _destRect ?? SpriteRects.Read(Handle).Destination;
        set
        {
            _destRect = value;
            Dnh_Sprite2D_SetDestRect(Handle, value.X, value.Y, value.Width, value.Height);
        }
    }

    /// <summary>Centers the destination rect on the object's own position, sized to <see cref="SourceRect"/> - an action, not a settable value, since it's derived from other state.</summary>
    public void SetDestCenter()
    {
        _destRect = null;
        Dnh_Sprite2D_SetDestCenter(Handle);
    }
}
