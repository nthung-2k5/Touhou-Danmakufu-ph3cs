namespace Danmakufu.Host;

/// <summary>
/// A stage object drawn as a sprite of its own picture: <see cref="Enemy"/> and <see cref="Player"/>. (Shots and items take theirs from
/// a shot or item sheet.) Give it a texture and its rectangles, or let a sprite animation file pick them (<see cref="Animate"/>).
/// </summary>
public abstract partial class StgSpriteObject : StgObject
{
    private (float Width, float Height) _sourceSize;

    private protected StgSpriteObject(int handle) : base(handle) { }

    /// <summary>ObjPrim_SetTexture: the picture the object is drawn from.</summary>
    public void SetTexture(string path) => Stg_Object_SetTexture(Handle, path);

    /// <summary>ObjSprite2D_SetSourceRect: the part of the texture drawn, in texture pixels.</summary>
    public void SetSourceRect(RectF rect)
    {
        _sourceSize = (rect.Width, rect.Height);
        Stg_Sprite_SetSourceRect(Handle, rect.X, rect.Y, rect.Width, rect.Height);
    }

    /// <summary>ObjSprite2D_SetDestCenter: draws the current source rectangle centred on the object (call after <see cref="SetSourceRect"/>).</summary>
    public void SetDestCenter() =>
        SetDestRect(new RectF(-_sourceSize.Width / 2, -_sourceSize.Height / 2, _sourceSize.Width, _sourceSize.Height));

    /// <summary>ObjSprite2D_SetDestRect: where the picture is drawn, relative to the object's position.</summary>
    public void SetDestRect(RectF rect) => Stg_Sprite_SetDestRect(Handle, rect.X, rect.Y, rect.Width, rect.Height);
}
