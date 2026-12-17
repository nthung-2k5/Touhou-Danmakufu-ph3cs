using System.Runtime.InteropServices;

namespace Danmakufu.Host;

/// <summary>How the vertices of a <see cref="PrimitiveBase"/> are joined (the old <c>PRIMITIVE_*</c>).</summary>
public enum PrimitiveType
{
    /// <summary>Every two vertices make a line (<c>PRIMITIVE_LINELIST</c>).</summary>
    LineList = 0,
    /// <summary>A line through the vertices in order (<c>PRIMITIVE_LINESTRIP</c>).</summary>
    LineStrip = 1,
    /// <summary>Every three vertices make a triangle (<c>PRIMITIVE_TRIANGLELIST</c>).</summary>
    TriangleList = 2,
    /// <summary>Each vertex after the second makes a triangle with the two before it (<c>PRIMITIVE_TRIANGLESTRIP</c>).</summary>
    TriangleStrip = 3,
}

/// <summary>A vertex of a <see cref="Primitive2D"/> or <see cref="Primitive3D"/>.</summary>
/// <param name="Position">Where it is, relative to the object's position.</param>
/// <param name="Color">Its colour.</param>
/// <param name="Alpha">Its opacity, 0 to 255.</param>
public readonly record struct PrimitiveVertex(System.Numerics.Vector3 Position, Rgb Color, int Alpha);

// The native side's vertex-editing functions dispatch through the common DxScriptPrimitiveObject base whichever concrete
// type a handle is, so one set of calls covers both.
/// <summary>
/// What <see cref="Primitive2D"/> and <see cref="Primitive3D"/> share (the old <c>ObjPrim_*</c> functions): a shape of vertices
/// you place yourself, drawn as lines or triangles, optionally textured.
/// </summary>
public abstract partial class PrimitiveBase : DanmakufuObject, IDisposable
{
    /// <summary>
    /// Deletes the object (the same as <see cref="DanmakufuObject.Delete"/>), so that <c>using var sprite = ...;</c> in a task removes it when
    /// the task ends or is stopped. Calling it twice, or after the stage ended, does nothing. Never needed for cleanup at the end of a stage:
    /// the engine removes everything a script made then.
    /// </summary>
    public void Dispose() => Delete();

    /// <summary>Wraps a primitive the engine made; <paramref name="handle"/> is its number.</summary>
    protected PrimitiveBase(int handle) : base(handle) { }

    /// <summary>ObjPrim_SetPrimitiveType: how the vertices are joined. <see cref="Host.PrimitiveType.TriangleList"/> at first.</summary>
    public PrimitiveType PrimitiveType
    {
        get;
        set
        {
            field = value;
            Dnh_Primitive_SetPrimitiveType(Handle, (int)value);
        }
    } = PrimitiveType.TriangleList;

    /// <summary>ObjPrim_SetVertexCount: how many vertices there are; set it before the vertices. 0 at first; new vertices are at 0, 0, 0, white and opaque.</summary>
    public int VertexCount
    {
        get;
        set
        {
            field = value;
            Dnh_Primitive_SetVertexCount(Handle, value);
        }
    }

    /// <summary>ObjPrim_SetVertexPosition: where vertex <paramref name="index"/> (from 0) is, relative to the object's position.</summary>
    public void SetVertexPosition(int index, float x, float y, float z) =>
        Dnh_Primitive_SetVertexPosition(Handle, index, x, y, z);

    /// <summary>Texture coordinates as 0..1 fractions of the texture.</summary>
    public void SetVertexUV(int index, float u, float v) => Dnh_Primitive_SetVertexUV(Handle, index, u, v);

    /// <summary>ObjPrim_SetVertexUVT: texture coordinates in pixels of the current texture (set the texture first).</summary>
    public void SetVertexUVT(int index, float u, float v) => Dnh_Primitive_SetVertexUVT(Handle, index, u, v);

    /// <summary>ObjPrim_SetVertexColor: the colour of vertex <paramref name="index"/>, each part 0 to 255.</summary>
    public void SetVertexColor(int index, int r, int g, int b) => Dnh_Primitive_SetVertexColor(Handle, index, r, g, b);

    /// <summary>ObjPrim_SetVertexAlpha: the opacity of vertex <paramref name="index"/>, 0 to 255.</summary>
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

/// <summary>A shape of vertices drawn in 2D (<c>ObjPrim2D</c>).</summary>
public sealed partial class Primitive2D : PrimitiveBase
{
    /// <summary>ObjPrim_Create(OBJ_PRIMITIVE_2D): makes an empty 2D primitive.</summary>
    public Primitive2D() : base(Dnh_Primitive2D_Create()) { }
}

/// <summary>A shape of vertices drawn in the 3D scene (<c>ObjPrim3D</c>).</summary>
public sealed partial class Primitive3D : PrimitiveBase
{
    /// <summary>ObjPrim_Create(OBJ_PRIMITIVE_3D): makes an empty 3D primitive.</summary>
    public Primitive3D() : base(Dnh_Primitive3D_Create()) => ZTest = true; // (as the engine makes it)
}
