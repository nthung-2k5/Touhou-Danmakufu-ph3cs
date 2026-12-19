using System.Collections;
using System.Numerics;
using System.Runtime.InteropServices;
using static Danmakufu.Host.Native;

namespace Danmakufu.Host;

/// <summary>Which part of a primitive's vertices a <see cref="VertexArray{T}"/> reads and writes (the engine's numbering).</summary>
internal enum VertexAttribute
{
    Position = 0,
    Uv = 1,
    Color = 2,
    Normal = 3,
}

/// <summary>
/// One part of every vertex of a primitive, as an array: <see cref="PrimitiveBase.Positions"/>, <see cref="PrimitiveBase.Uvs"/>,
/// <see cref="PrimitiveBase.Colors"/> or <see cref="Primitive3D.Normals"/>. It is a view of the engine's vertices, not a copy: what is
/// set shows on the next frame, and it is as long as <see cref="PrimitiveBase.VertexCount"/>. One element at a time with the indexer,
/// many in one engine call with <see cref="Set"/>, <see cref="CopyTo"/> and <see cref="Fill"/>.
/// <code>
/// ring.VertexCount = points.Length;
/// ring.Positions.Set(points);          // every position at once
/// ring.Colors.Fill(Rgba.White);
/// ring.Positions[0] = new(0, 0, 0);    // or one of them
/// foreach (Vector3 p in ring.Positions) { ... }
/// </code>
/// </summary>
/// <typeparam name="T"><see cref="Vector3"/> for positions and normals, <see cref="Vector2"/> for texture coordinates, <see cref="Rgba"/> for colours.</typeparam>
public sealed class VertexArray<T> : IReadOnlyList<T> where T : unmanaged
{
    private readonly PrimitiveBase _owner;
    private readonly VertexAttribute _attribute;

    internal VertexArray(PrimitiveBase owner, VertexAttribute attribute)
    {
        _owner = owner;
        _attribute = attribute;
    }

    // How many floats the engine passes for one element: colours go as red, green, blue, alpha.
    private static int Width => typeof(T) == typeof(Rgba) ? 4 : Marshal.SizeOf<T>() / sizeof(float);

    /// <summary>How many vertices there are: the primitive's <see cref="PrimitiveBase.VertexCount"/>.</summary>
    public int Count => _owner.VertexCount;

    /// <summary>The part of vertex <paramref name="index"/> (from 0).</summary>
    /// <exception cref="ArgumentOutOfRangeException">There is no such vertex.</exception>
    public T this[int index]
    {
        get
        {
            CheckRange(index, 1);
            Span<T> one = stackalloc T[1];
            Read(index, one);
            return one[0];
        }
        set
        {
            CheckRange(index, 1);
            Write(index, [value]);
        }
    }

    /// <summary>Sets the part of the vertices from <paramref name="start"/> on to <paramref name="values"/>, in one engine call.</summary>
    /// <exception cref="ArgumentOutOfRangeException">The values run past the last vertex.</exception>
    public void Set(ReadOnlySpan<T> values, int start = 0)
    {
        CheckRange(start, values.Length);
        Write(start, values);
    }

    /// <summary>Sets the part of every vertex to <paramref name="value"/>.</summary>
    public void Fill(T value)
    {
        var values = new T[Count];
        Array.Fill(values, value);
        Write(0, values);
    }

    /// <summary>
    /// Copies the part of the vertices from <paramref name="start"/> on into <paramref name="destination"/>, as many as fit or are left;
    /// returns how many.
    /// </summary>
    /// <exception cref="ArgumentOutOfRangeException"><paramref name="start"/> is not a vertex (or the end).</exception>
    public int CopyTo(Span<T> destination, int start = 0)
    {
        CheckRange(start, 0);
        return Read(start, destination[..Math.Min(destination.Length, Count - start)]);
    }

    /// <summary>The part of every vertex, copied into a new array.</summary>
    public T[] ToArray()
    {
        var values = new T[Count];
        int read = Read(0, values);
        return read == values.Length ? values : values[..read];
    }

    /// <summary>Goes through a copy of the part of every vertex, taken when the loop starts.</summary>
    public IEnumerator<T> GetEnumerator() => ((IEnumerable<T>)ToArray()).GetEnumerator();

    IEnumerator IEnumerable.GetEnumerator() => GetEnumerator();

    private void CheckRange(int start, int length)
    {
        if (start < 0 || length < 0 || start > Count - length)
            throw new ArgumentOutOfRangeException(nameof(start), $"vertices {start} to {start + length - 1} of a primitive with {Count}");
    }

    private unsafe void Write(int start, ReadOnlySpan<T> values)
    {
        if (values.IsEmpty) return;
        if (typeof(T) != typeof(Rgba))
        {
            ReadOnlySpan<float> floats = MemoryMarshal.Cast<T, float>(values);
            fixed (float* p = floats) Dnh_Primitive_SetVertexData(_owner.Handle, (int)_attribute, start, p, floats.Length);
            return;
        }
        ReadOnlySpan<Rgba> colors = MemoryMarshal.Cast<T, Rgba>(values);
        float[] buffer = new float[colors.Length * 4];
        for (int i = 0; i < colors.Length; i++)
        {
            buffer[i * 4] = colors[i].R;
            buffer[i * 4 + 1] = colors[i].G;
            buffer[i * 4 + 2] = colors[i].B;
            buffer[i * 4 + 3] = colors[i].A;
        }
        fixed (float* p = buffer) Dnh_Primitive_SetVertexData(_owner.Handle, (int)_attribute, start, p, buffer.Length);
    }

    // Fills `destination` from vertex `start`; returns how many elements the engine had (fewer once the object is deleted).
    private unsafe int Read(int start, Span<T> destination)
    {
        if (destination.IsEmpty) return 0;
        if (typeof(T) != typeof(Rgba))
        {
            Span<float> floats = MemoryMarshal.Cast<T, float>(destination);
            fixed (float* p = floats)
                return Dnh_Primitive_GetVertexData(_owner.Handle, (int)_attribute, start, p, floats.Length) / Width;
        }
        float[] buffer = new float[destination.Length * 4];
        int n;
        fixed (float* p = buffer) n = Dnh_Primitive_GetVertexData(_owner.Handle, (int)_attribute, start, p, buffer.Length) / 4;
        Span<Rgba> colors = MemoryMarshal.Cast<T, Rgba>(destination);
        for (int i = 0; i < n; i++)
            colors[i] = new Rgba((byte)buffer[i * 4], (byte)buffer[i * 4 + 1], (byte)buffer[i * 4 + 2], (byte)buffer[i * 4 + 3]);
        return n;
    }
}

/// <summary>
/// The order a primitive's vertices are drawn in (<see cref="PrimitiveBase.Indices"/>), each a vertex number from 0. With none set the
/// vertices are drawn as they are numbered; with a list, one vertex can be part of several triangles or lines.
/// <code>
/// quad.VertexCount = 4;                      // corners: 0 top-left, 1 top-right, 2 bottom-left, 3 bottom-right
/// quad.Indices.Set([0, 1, 2, 2, 1, 3]);      // two triangles sharing an edge
/// </code>
/// Making <see cref="PrimitiveBase.VertexCount"/> smaller than a set list needs drops the list (back to the vertices in order).
/// </summary>
public sealed class PrimitiveIndices
{
    private readonly PrimitiveBase _owner;

    internal PrimitiveIndices(PrimitiveBase owner) => _owner = owner;

    /// <summary>How many indices are drawn: as many as there are vertices while none were set.</summary>
    public int Count => Dnh_Primitive_GetIndexCount(_owner.Handle);

    /// <summary>Draws the vertices in the order <paramref name="indices"/> gives; an empty list is <see cref="Reset"/>.</summary>
    /// <exception cref="ArgumentOutOfRangeException">An index is not a vertex of the primitive (then nothing changes).</exception>
    public unsafe void Set(ReadOnlySpan<int> indices)
    {
        if (indices.IsEmpty)
        {
            Reset();
            return;
        }
        int done;
        fixed (int* p = indices) done = Dnh_Primitive_SetIndices(_owner.Handle, p, indices.Length);
        if (done == 0 && !_owner.IsDeleted)
            throw new ArgumentOutOfRangeException(nameof(indices), $"an index is not one of the primitive's {_owner.VertexCount} vertices");
    }

    /// <summary>Back to drawing the vertices as they are numbered, as before any list was set.</summary>
    public unsafe void Reset() => Dnh_Primitive_SetIndices(_owner.Handle, null, 0);

    /// <summary>The indices drawn, copied into a new array.</summary>
    public unsafe int[] ToArray()
    {
        var indices = new int[Count];
        int n;
        fixed (int* p = indices) n = indices.Length == 0 ? 0 : Dnh_Primitive_GetIndices(_owner.Handle, p, indices.Length);
        return n == indices.Length ? indices : indices[..n];
    }
}
