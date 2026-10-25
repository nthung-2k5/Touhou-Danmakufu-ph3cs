using System.Runtime.InteropServices;

namespace Danmakufu.Host;

/// <summary>Managed wrapper over <c>ObjSprite3D</c> (a 4-vertex textured quad in 3D space, optional billboard mode).</summary>
public sealed partial class Sprite3D : DanmakufuObject
{
    public Sprite3D() : base(Dnh_Sprite3D_Create()) { }

    public RectF SourceRect
    {
        get;
        set
        {
            field = value;
            Dnh_Sprite3D_SetSourceRect(Handle, value.X, value.Y, value.Width, value.Height);
        }
    }

    public RectF DestRect
    {
        get;
        set
        {
            field = value;
            Dnh_Sprite3D_SetDestRect(Handle, value.X, value.Y, value.Width, value.Height);
        }
    }

    /// <summary>When enabled, the quad always faces the world camera regardless of the object's own angle.</summary>
    public bool Billboard
    {
        get;
        set
        {
            field = value;
            Dnh_Sprite3D_SetBillboard(Handle, value ? 1 : 0);
        }
    }

    /// <summary>
    /// Convenience for setting <see cref="SourceRect"/> and <see cref="DestRect"/> to the same
    /// rect - goes through both properties' own setters (two native calls) rather than the
    /// dedicated single-call native SetSourceDestRect, since `field` is only writable from
    /// inside its own property, so there'd be no way to keep the cached SourceRect/DestRect in
    /// sync with a single call that bypasses their setters.
    /// </summary>
    public void SetSourceDestRect(RectF rect)
    {
        SourceRect = rect;
        DestRect = rect;
    }

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial int Dnh_Sprite3D_Create();

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Dnh_Sprite3D_SetSourceRect(int handle, float x, float y, float w, float h);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Dnh_Sprite3D_SetDestRect(int handle, float x, float y, float w, float h);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Dnh_Sprite3D_SetBillboard(int handle, int enable);
}
