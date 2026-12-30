using System.Runtime.InteropServices;

namespace Danmakufu;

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

/// <summary>
/// A vertex of a <see cref="Primitive2D"/> or <see cref="Primitive3D"/>, as <see cref="PrimitiveBase.this[int]">prim[i]</see> reads
/// and writes it. Change one part with <c>with</c>: <c>prim[2] = prim[2] with { Color = Rgba.White };</c>
/// </summary>
/// <param name="Position">Where it is, relative to the object's position.</param>
/// <param name="Uv">Where on the texture it is, as 0..1 fractions of the texture's width and height.</param>
/// <param name="Color">Its colour and opacity.</param>
public readonly record struct PrimitiveVertex(System.Numerics.Vector3 Position, System.Numerics.Vector2 Uv, Rgba Color)
{
    /// <summary>A white, opaque vertex at <paramref name="position"/>, at the texture's top-left corner.</summary>
    public PrimitiveVertex(System.Numerics.Vector3 position) : this(position, default, Rgba.White) { }

    /// <summary>A vertex at <paramref name="position"/> and <paramref name="uv"/>, white and opaque.</summary>
    public PrimitiveVertex(System.Numerics.Vector3 position, System.Numerics.Vector2 uv) : this(position, uv, Rgba.White) { }
}

// The native side's vertex-editing functions dispatch through the common DxScriptPrimitiveObject base whichever concrete
// type a handle is, so one set of calls covers both.
/// <summary>
/// What <see cref="Primitive2D"/> and <see cref="Primitive3D"/> share (the old <c>ObjPrim_*</c> functions): a shape of vertices
/// you place yourself, drawn as lines or triangles, optionally textured.
/// </summary>
public abstract partial class PrimitiveBase : TexturedObject
{
    /// <summary>Wraps a primitive the engine made; <paramref name="handle"/> is its number.</summary>
    protected PrimitiveBase(int handle) : base(handle) { }

    /// <summary>ObjPrim_SetPrimitiveType: how the vertices are joined. <see cref="Danmakufu.PrimitiveType.TriangleList"/> at first.</summary>
    public PrimitiveType PrimitiveType
    {
        get;
        set
        {
            field = value;
            Dnh_Primitive_SetPrimitiveType(Handle, (int)value);
        }
    } = PrimitiveType.TriangleList;

    /// <summary>The most vertices a primitive can have.</summary>
    public const int MaxVertices = 65536;

    /// <summary>
    /// ObjPrim_SetVertexCount: how many vertices there are; set it before the vertices. 0 at first; new vertices are at 0, 0, 0, white
    /// and opaque. More than <see cref="MaxVertices"/> is <see cref="MaxVertices"/>.
    /// </summary>
    /// <exception cref="ArgumentOutOfRangeException">The count is negative.</exception>
    public int VertexCount
    {
        get;
        set
        {
            ArgumentOutOfRangeException.ThrowIfNegative(value);
            field = Math.Min(value, MaxVertices);
            Dnh_Primitive_SetVertexCount(Handle, field);
        }
    }

    /// <summary>
    /// Vertex <paramref name="index"/> (from 0) whole: position, texture coordinates and colour. To change one of them across many
    /// vertices, <see cref="Positions"/>, <see cref="Uvs"/> and <see cref="Colors"/> do it in one call.
    /// <code>
    /// prim[0] = new PrimitiveVertex(new(0, 0, 0), new(0, 0), Rgba.White);
    /// prim[1] = prim[1] with { Color = new Rgba(255, 0, 0, 128) };
    /// </code>
    /// </summary>
    /// <exception cref="ArgumentOutOfRangeException">There is no such vertex.</exception>
    public PrimitiveVertex this[int index]
    {
        get => new(Positions[index], Uvs[index], Colors[index]);
        set
        {
            Positions[index] = value.Position;
            Uvs[index] = value.Uv;
            Colors[index] = value.Color;
        }
    }

    /// <summary>
    /// The vertices' positions, relative to the object's position, as one array: <c>prim.Positions[i] = p</c>, or all of them in one call
    /// with <see cref="VertexArray{T}.Set"/>. A view of the engine's vertices, not a copy.
    /// </summary>
    public VertexArray<System.Numerics.Vector3> Positions => field ??= new(this, VertexAttribute.Position);

    /// <summary>
    /// The vertices' texture coordinates as 0..1 fractions of the texture (<see cref="SetVertexUVT"/> takes pixels), as one array.
    /// </summary>
    public VertexArray<System.Numerics.Vector2> Uvs => field ??= new(this, VertexAttribute.Uv);

    /// <summary>The vertices' colours and opacity, as one array: <c>prim.Colors.Fill(Rgba.White)</c>.</summary>
    public VertexArray<Rgba> Colors => field ??= new(this, VertexAttribute.Color);

    /// <summary>
    /// The order the vertices are drawn in. Unset, they are drawn as they are numbered; set, vertices can be shared:
    /// a square of 4 vertices as two triangles is <c>prim.Indices.Set([0, 1, 2, 2, 1, 3])</c>.
    /// </summary>
    public PrimitiveIndices Indices => field ??= new(this);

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

    /// <summary>
    /// ObjPrim_GetVertexPosition / GetVertexColor / GetVertexAlpha: the vertex as the engine has it, or null if there is none (where
    /// <see cref="this[int]"/> throws).
    /// </summary>
    public PrimitiveVertex? GetVertex(int index) => index >= 0 && index < VertexCount && !IsDeleted ? this[index] : null;
}

/// <summary>A shape of vertices drawn in 2D (<c>ObjPrim2D</c>).</summary>
/// <example>
/// <code>
/// var triangle = new Primitive2D { PrimitiveType = PrimitiveType.TriangleList, VertexCount = 3, DrawLayer = "effects" };
/// triangle.Positions.Set([new(0, -40, 0), new(40, 40, 0), new(-40, 40, 0)]);
/// triangle.Colors.Fill(new Rgba(255, 0, 0, 128));
/// triangle.Position = new(192, 224);
/// </code>
/// </example>
public sealed partial class Primitive2D : PrimitiveBase
{
    /// <summary>ObjPrim_Create(OBJ_PRIMITIVE_2D): makes an empty 2D primitive.</summary>
    public Primitive2D() : base(Dnh_Primitive2D_Create()) { }
}

/// <summary>A shape of vertices drawn in the 3D scene (<c>ObjPrim3D</c>).</summary>
/// <example>
/// <code>
/// var floor = new Primitive3D { PrimitiveType = PrimitiveType.TriangleStrip, VertexCount = 4, DrawLayer = Layers.Default.Background };
/// floor.Positions.Set([new(-200, 0, -200), new(200, 0, -200), new(-200, 0, 200), new(200, 0, 200)]);
/// floor.Normals.Fill(new(0, 1, 0));
/// floor.CullingMode = CullMode.None;
/// </code>
/// </example>
public sealed partial class Primitive3D : PrimitiveBase
{
    /// <summary>ObjPrim_Create(OBJ_PRIMITIVE_3D): makes an empty 3D primitive.</summary>
    public Primitive3D() : base(Dnh_Primitive3D_Create()) => ZTest = true; // (as the engine makes it)

    /// <summary>The vertices' normals, for lighting: (0, 0, 1) at first. As one array, like <see cref="PrimitiveBase.Positions"/>.</summary>
    public VertexArray<System.Numerics.Vector3> Normals => field ??= new(this, VertexAttribute.Normal);
}
