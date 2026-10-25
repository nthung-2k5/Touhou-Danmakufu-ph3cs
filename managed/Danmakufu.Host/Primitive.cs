using System.Runtime.InteropServices;

namespace Danmakufu.Host;

/// <summary>Mirrors danmakufu::PrimitiveType (Graphics/RenderState.hpp) - no PointList/TriangleFan (both removed).</summary>
public enum PrimitiveType
{
    LineList = 0,
    LineStrip = 1,
    TriangleList = 2,
    TriangleStrip = 3,
}

/// <summary>
/// Shared base for <see cref="Primitive2D"/>/<see cref="Primitive3D"/> (<c>ObjPrim2D</c>/<c>ObjPrim3D</c>) -
/// the native side's vertex-editing functions dispatch through the common DxScriptPrimitiveObject
/// base regardless of which concrete mesh type a handle owns, so one set of P/Invokes covers both.
/// </summary>
public abstract partial class PrimitiveBase : DanmakufuObject
{
    protected PrimitiveBase(int handle) : base(handle) { }

    public PrimitiveType PrimitiveType
    {
        get;
        set
        {
            field = value;
            Dnh_Primitive_SetPrimitiveType(Handle, (int)value);
        }
    } = PrimitiveType.TriangleList;

    public int VertexCount
    {
        get;
        set
        {
            field = value;
            Dnh_Primitive_SetVertexCount(Handle, value);
        }
    }

    public void SetVertexPosition(int index, float x, float y, float z) =>
        Dnh_Primitive_SetVertexPosition(Handle, index, x, y, z);

    /// <summary>Texture coordinates as 0..1 fractions of the texture.</summary>
    public void SetVertexUV(int index, float u, float v) => Dnh_Primitive_SetVertexUV(Handle, index, u, v);

    /// <summary>ObjPrim_SetVertexUVT: texture coordinates in pixels of the current texture (set the texture first).</summary>
    public void SetVertexUVT(int index, float u, float v) => Dnh_Primitive_SetVertexUVT(Handle, index, u, v);

    public void SetVertexColor(int index, int r, int g, int b) => Dnh_Primitive_SetVertexColor(Handle, index, r, g, b);

    public void SetVertexAlpha(int index, int alpha) => Dnh_Primitive_SetVertexAlpha(Handle, index, alpha);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Dnh_Primitive_SetPrimitiveType(int handle, int primitiveType);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Dnh_Primitive_SetVertexCount(int handle, int count);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Dnh_Primitive_SetVertexPosition(int handle, int index, float x, float y, float z);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Dnh_Primitive_SetVertexUV(int handle, int index, float u, float v);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Dnh_Primitive_SetVertexUVT(int handle, int index, float u, float v);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Dnh_Primitive_SetVertexColor(int handle, int index, int r, int g, int b);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Dnh_Primitive_SetVertexAlpha(int handle, int index, int alpha);
}

/// <summary>Managed wrapper over <c>ObjPrim2D</c> - a directly vertex-editable 2D mesh.</summary>
public sealed partial class Primitive2D : PrimitiveBase
{
    public Primitive2D() : base(Dnh_Primitive2D_Create()) { }

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial int Dnh_Primitive2D_Create();
}

/// <summary>Managed wrapper over <c>ObjPrim3D</c> - a directly vertex-editable 3D mesh.</summary>
public sealed partial class Primitive3D : PrimitiveBase
{
    public Primitive3D() : base(Dnh_Primitive3D_Create()) { }

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial int Dnh_Primitive3D_Create();
}
