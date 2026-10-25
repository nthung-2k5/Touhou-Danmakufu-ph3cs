using System.Runtime.InteropServices;

namespace Danmakufu.Host;

/// <summary>
/// Managed wrapper over <c>ObjSpriteList2D</c> - a batch of 2D sprites sharing one texture and
/// draw call. Usage matches the native/old-Danmakufu idiom: set Position/AngleZ/Scale/Color
/// (inherited from <see cref="DanmakufuObject"/>) then call <see cref="AddVertex"/> to bake the
/// current transform into the next quad, repeat, then optionally <see cref="CloseVertex"/>.
/// </summary>
public sealed partial class SpriteList2D : DanmakufuObject
{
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

    public void SetDestCenter() => Dnh_SpriteList2D_SetDestCenter(Handle);

    /// <summary>Bakes the object's current Position/AngleZ/Scale (see <see cref="DanmakufuObject"/>) as the next quad in the batch.</summary>
    public void AddVertex() => Dnh_SpriteList2D_AddVertex(Handle);

    /// <summary>ObjSpriteList2D_ClearVertexCount: drops every baked quad - call each frame before re-adding them.</summary>
    public void ClearVertexCount() => Dnh_SpriteList2D_ClearVertexCount(Handle);

    /// <summary>Marks the batch closed and resets Position/Angle/Scale to identity, matching the native AddVertex/CloseVertex idiom.</summary>
    public void CloseVertex() => Dnh_SpriteList2D_CloseVertex(Handle);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial int Dnh_SpriteList2D_Create();

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Dnh_SpriteList2D_SetSourceRect(int handle, float x, float y, float w, float h);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Dnh_SpriteList2D_SetDestRect(int handle, float x, float y, float w, float h);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Dnh_SpriteList2D_SetDestCenter(int handle);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Dnh_SpriteList2D_AddVertex(int handle);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Dnh_SpriteList2D_CloseVertex(int handle);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Dnh_SpriteList2D_ClearVertexCount(int handle);
}
