using System.Runtime.InteropServices;

namespace Danmakufu.Host;

/// <summary>
/// Managed wrapper over <c>ObjSpriteList2D</c> - a batch of 2D sprites sharing one texture and
/// draw call. Usage matches the native/old-Danmakufu idiom: set Position/AngleZ/Scale/Color
/// (inherited from <see cref="DanmakufuObject"/>) then call <see cref="AddVertex"/> to bake the
/// current transform into the next quad, repeat, then optionally <see cref="CloseVertex"/>.
/// </summary>
public sealed partial class SpriteList2D : DanmakufuObject, IDisposable
{
    /// <summary>
    /// Deletes the object (the same as <see cref="DanmakufuObject.Delete"/>), so that <c>using var sprite = ...;</c> in a task removes it when
    /// the task ends or is stopped. Calling it twice, or after the stage ended, does nothing. Never needed for cleanup at the end of a stage:
    /// the engine removes everything a script made then.
    /// </summary>
    public void Dispose() => Delete();

    public SpriteList2D() : base(Dnh_SpriteList2D_Create()) { }

    public RectF SourceRect
    {
        get;
        set
        {
            field = value;
            Dnh_SpriteList2D_SetSourceRect(Handle, value.X, value.Y, value.Width, value.Height);
        }
    }

    public RectF DestRect
    {
        get;
        set
        {
            field = value;
            Dnh_SpriteList2D_SetDestRect(Handle, value.X, value.Y, value.Width, value.Height);
        }
    }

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

    /// <summary>ObjSpriteList2D_SetAutoClearVertexCount: the quads are forgotten after every frame they were drawn in.</summary>
    public bool AutoClearVertices
    {
        get;
        set
        {
            field = value;
            Dnh_SpriteList2D_SetAutoClearVertexCount(Handle, value ? 1 : 0);
        }
    }

    public void SetDestCenter() => Dnh_SpriteList2D_SetDestCenter(Handle);

    /// <summary>Bakes the object's current Position/AngleZ/Scale (see <see cref="DanmakufuObject"/>) as the next quad in the batch.</summary>
    public void AddVertex() => Dnh_SpriteList2D_AddVertex(Handle);

    /// <summary>ObjSpriteList2D_ClearVertexCount: drops every baked quad - call each frame before re-adding them.</summary>
    public void ClearVertexCount() => Dnh_SpriteList2D_ClearVertexCount(Handle);

    /// <summary>Marks the batch closed and resets Position/Angle/Scale to identity, matching the native AddVertex/CloseVertex idiom.</summary>
    public void CloseVertex() => Dnh_SpriteList2D_CloseVertex(Handle);
}
