using System.Runtime.InteropServices;

namespace Danmakufu.Host;

/// <summary>A rectangle of a picture drawn in the 3D scene, optionally always facing the camera (the old <c>ObjSprite3D_*</c> functions).</summary>
public sealed partial class Sprite3D : QuadObject
{
    /// <summary>ObjPrim_Create(OBJ_SPRITE_3D): makes a sprite in the 3D scene.</summary>
    public Sprite3D() : base(Dnh_Sprite3D_Create()) => ZTest = true; // (as the engine makes it)

    /// <summary>When enabled, the quad always faces the world camera regardless of the object's own angle. False at first.</summary>
    public bool Billboard
    {
        get;
        set
        {
            field = value;
            Dnh_Sprite3D_SetBillboard(Handle, value ? 1 : 0);
        }
    }

    private protected override void PushSourceRect(RectF rect) => Dnh_Sprite3D_SetSourceRect(Handle, rect.X, rect.Y, rect.Width, rect.Height);
    private protected override void PushDestRect(RectF rect) => Dnh_Sprite3D_SetDestRect(Handle, rect.X, rect.Y, rect.Width, rect.Height);
}
