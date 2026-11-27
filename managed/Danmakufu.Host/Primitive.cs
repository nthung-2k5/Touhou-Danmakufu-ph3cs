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
/// <summary>A vertex of a <see cref="Primitive2D"/> or <see cref="Primitive3D"/>.</summary>
public readonly record struct PrimitiveVertex(System.Numerics.Vector3 Position, Rgb Color, int Alpha);

public abstract partial class PrimitiveBase : DanmakufuObject, IDisposable
{
    /// <summary>
    /// Deletes the object (the same as <see cref="DanmakufuObject.Delete"/>), so that <c>using var sprite = ...;</c> in a task removes it when
    /// the task ends or is stopped. Calling it twice, or after the stage ended, does nothing. Never needed for cleanup at the end of a stage:
    /// the engine removes everything a script made then.
    /// </summary>
    public void Dispose() => Delete();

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

    /// <summary>ObjPrim_GetVertexPosition / GetVertexColor / GetVertexAlpha: the vertex as the engine has it, or null if there is none.</summary>
    public unsafe PrimitiveVertex? GetVertex(int index)
    {
        double* v = stackalloc double[7]; // x, y, z, alpha, red, green, blue
        if (Dnh_Primitive_GetVertex(Handle, index, v) == 0) return null;
        return new PrimitiveVertex(
            new System.Numerics.Vector3((float)v[0], (float)v[1], (float)v[2]), new Rgb((byte)v[4], (byte)v[5], (byte)v[6]), (int)v[3]);
    }
}

/// <summary>Managed wrapper over <c>ObjPrim2D</c> - a directly vertex-editable 2D mesh.</summary>
public sealed partial class Primitive2D : PrimitiveBase
{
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

    public Primitive2D() : base(Dnh_Primitive2D_Create()) { }
}

/// <summary>Managed wrapper over <c>ObjPrim3D</c> - a directly vertex-editable 3D mesh.</summary>
public sealed partial class Primitive3D : PrimitiveBase
{
    public Primitive3D() : base(Dnh_Primitive3D_Create()) { }
}
