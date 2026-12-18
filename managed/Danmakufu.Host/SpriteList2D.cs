using System.Runtime.InteropServices;

namespace Danmakufu.Host;

/// <summary>
/// Many 2D quads of one texture drawn in one go (the old <c>ObjSpriteList2D_*</c> functions): set the position, angle, scale and colour
/// (the members of <see cref="DanmakufuObject"/>) and the rectangles, call <see cref="AddVertex"/> to add a quad there, repeat, then
/// <see cref="CloseVertex"/> if you like.
/// </summary>
public sealed partial class SpriteList2D : DanmakufuObject, IDisposable
{
    /// <summary>
    /// Deletes the object (the same as <see cref="DanmakufuObject.Delete"/>), so that <c>using var sprite = ...;</c> in a task removes it when
    /// the task ends or is stopped. Calling it twice, or after the stage ended, does nothing. Never needed for cleanup at the end of a stage:
    /// the engine removes everything a script made then.
    /// </summary>
    public void Dispose() => Delete();

    private RectF? _sourceRect, _destRect; // null until set: the engine knows what it draws with then

    /// <summary>ObjPrim_Create(OBJ_SPRITE_LIST_2D): makes an empty list of quads drawn in one go.</summary>
    public SpriteList2D() : base(Dnh_SpriteList2D_Create()) { }

    /// <summary>ObjSpriteList2D_SetSourceRect: the part of the texture the next quad shows, in texture pixels. The whole texture until it is set: give the list its texture before <see cref="AddVertex"/>.</summary>
    public RectF SourceRect
    {
        get => _sourceRect ?? SpriteRects.Read(Handle).Source;
        set
        {
            _sourceRect = value;
            Dnh_SpriteList2D_SetSourceRect(Handle, value.X, value.Y, value.Width, value.Height);
        }
    }

    /// <summary>ObjSpriteList2D_SetDestRect: where the next quad is drawn, in pixels. Until it is set, as large as <see cref="SourceRect"/>, to the right and down from the position; one pixel (0, 0, 1, 1) without a texture.</summary>
    public RectF DestRect
    {
        get => _destRect ?? SpriteRects.Read(Handle).Destination;
        set
        {
            _destRect = value;
            Dnh_SpriteList2D_SetDestRect(Handle, value.X, value.Y, value.Width, value.Height);
        }
    }

    /// <summary>ObjSpriteList2D_SetAutoClearVertexCount: the quads are forgotten after every frame they were drawn in. False at first.</summary>
    public bool AutoClearVertices
    {
        get;
        set
        {
            field = value;
            Dnh_SpriteList2D_SetAutoClearVertexCount(Handle, value ? 1 : 0);
        }
    }

    /// <summary>ObjSpriteList2D_SetDestCenter: centres the next quad on the position, at the size of <see cref="SourceRect"/>.</summary>
    public void SetDestCenter()
    {
        _destRect = null;
        Dnh_SpriteList2D_SetDestCenter(Handle);
    }

    /// <summary>Bakes the object's current Position/AngleZ/Scale (see <see cref="DanmakufuObject"/>) as the next quad in the batch.</summary>
    public void AddVertex() => Dnh_SpriteList2D_AddVertex(Handle);

    /// <summary>ObjSpriteList2D_ClearVertexCount: drops every baked quad - call each frame before re-adding them.</summary>
    public void ClearVertexCount() => Dnh_SpriteList2D_ClearVertexCount(Handle);

    /// <summary>ObjSpriteList2D_CloseVertex: ends the batch and puts the position, angle and scale back to where they started.</summary>
    public void CloseVertex() => Dnh_SpriteList2D_CloseVertex(Handle);
}
