using System.Runtime.InteropServices;

namespace Danmakufu.Host;

/// <summary>A rectangle of a picture drawn in the 3D scene, optionally always facing the camera (the old <c>ObjSprite3D_*</c> functions).</summary>
public sealed partial class Sprite3D : DanmakufuObject, IDisposable
{
    /// <summary>
    /// Deletes the object (the same as <see cref="DanmakufuObject.Delete"/>), so that <c>using var sprite = ...;</c> in a task removes it when
    /// the task ends or is stopped. Calling it twice, or after the stage ended, does nothing. Never needed for cleanup at the end of a stage:
    /// the engine removes everything a script made then.
    /// </summary>
    public void Dispose() => Delete();

    private RectF? _sourceRect, _destRect; // null until set: the engine knows what it draws with then

    /// <summary>ObjPrim_Create(OBJ_SPRITE_3D): makes a sprite in the 3D scene.</summary>
    public Sprite3D() : base(Dnh_Sprite3D_Create()) => ZTest = true; // (as the engine makes it)

    /// <summary>ObjSprite3D_SetSourceRect: the part of the texture drawn, in texture pixels (x, y, width, height). The whole texture until it is set.</summary>
    public RectF SourceRect
    {
        get => _sourceRect ?? SpriteRects.Read(Handle).Source;
        set
        {
            _sourceRect = value;
            Dnh_Sprite3D_SetSourceRect(Handle, value.X, value.Y, value.Width, value.Height);
        }
    }

    /// <summary>ObjSprite3D_SetDestRect: the size and offset of the sprite around its position, in world units (x, y, width, height). Until it is set, as large as <see cref="SourceRect"/> (0, 0, width, height), one unit for each pixel; 0, 0, 1, 1 without a texture.</summary>
    public RectF DestRect
    {
        get => _destRect ?? SpriteRects.Read(Handle).Destination;
        set
        {
            _destRect = value;
            Dnh_Sprite3D_SetDestRect(Handle, value.X, value.Y, value.Width, value.Height);
        }
    }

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

    /// <summary>Sets <see cref="SourceRect"/> and <see cref="DestRect"/> to the same rectangle (ObjSprite3D_SetSourceDestRect).</summary>
    public void SetSourceDestRect(RectF rect)
    {
        SourceRect = rect;
        DestRect = rect;
    }
}
