using System.Runtime.InteropServices;

namespace Danmakufu.Host;

/// <summary>
/// A rectangle of a picture drawn in 2D (the old <c>ObjSprite2D_*</c> functions): give it a texture and place it with the members of
/// <see cref="DanmakufuObject"/>. <see cref="QuadObject.SourceRect"/> picks a part of the texture, <see cref="QuadObject.DestRect"/> the
/// place and size it is drawn at.
/// </summary>
public sealed partial class Sprite2D : QuadObject
{
    /// <summary>ObjPrim_Create(OBJ_SPRITE_2D): makes a 2D sprite; give it a texture and the rectangles.</summary>
    public Sprite2D() : base(Dnh_Sprite2D_Create()) { }

    private protected override void PushSourceRect(RectF rect) => Dnh_Sprite2D_SetSourceRect(Handle, rect.X, rect.Y, rect.Width, rect.Height);
    private protected override void PushDestRect(RectF rect) => Dnh_Sprite2D_SetDestRect(Handle, rect.X, rect.Y, rect.Width, rect.Height);

    private protected override bool PushDestCenter()
    {
        Dnh_Sprite2D_SetDestCenter(Handle);
        return true;
    }
}
