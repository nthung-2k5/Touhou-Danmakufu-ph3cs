using System.Numerics;

namespace Danmakufu.Host;

/// <summary>
/// A shader with values of its own (Godot's ShaderMaterial). Any number of materials can share one shader file, and each object is
/// drawn with the values of the material it was given - where <see cref="Shader"/>'s values are seen by every object drawn with that file.
/// <code>
/// Material glow = Material.Create(ScriptDirectory + "Glow.glsl") ?? throw new InvalidOperationException("no glow shader");
/// glow.Set("strength", 0.8f);                 // uniform float strength;
/// glow.Set("tint", new Rgba(255, 64, 64, 255)); // uniform vec4 tint;  (as 0-1)
/// sprite.SetMaterial(glow);
/// Material blue = glow.Duplicate();          // same shader, a copy of the values
/// blue.Set("tint", new Rgba(64, 64, 255, 255));
/// boss.SetMaterial(blue);                    // shots, items of an item data sheet, enemies and the player take one too
/// </code>
/// A value a material does not set is the shader file's, else the one the GLSL source initialises it with, else zero. Numbers fill a
/// uniform by its declared type (float, int, bool, uint, vectors, mat2-mat4 column by column, arrays of them); fewer numbers than it
/// holds set its first elements. Objects with different materials are drawn in different batches, so share one material between the
/// many shots that look alike. A material stays usable until <see cref="Release"/> or the end of the stage; objects keep theirs either way.
/// </summary>
/// <remarks>Only usable on the engine's thread. It stays usable until <see cref="Release"/> or the end of the stage; the objects drawn with it keep it either way.</remarks>
public sealed class Material
{
    private Material(int handle, string shaderPath)
    {
        Handle = handle;
        ShaderPath = shaderPath;
    }

    internal int Handle { get; }

    /// <summary>The shader it draws with.</summary>
    public string ShaderPath { get; }

    /// <summary>A material drawing with a shader file (or <c>builtin:name</c>); null if it cannot be loaded.</summary>
    public static Material? Create(string shaderPath)
    {
        int handle = Dnh_Material_Create(shaderPath);
        return handle != 0 ? new Material(handle, shaderPath) : null;
    }

    /// <summary>A material drawing with <paramref name="shader"/>; null if it cannot be used.</summary>
    public static Material? Create(Shader shader) => Create(shader.Path);

    /// <summary>A new material with the same shader and a copy of these values (Godot's duplicate()).</summary>
    /// <exception cref="InvalidOperationException">The material was released.</exception>
    public Material Duplicate()
    {
        int handle = Dnh_Material_Duplicate(Handle);
        if (handle == 0) throw new InvalidOperationException("the material was released");
        return new Material(handle, ShaderPath);
    }

    /// <summary>Sets a <c>float</c> uniform of this material.</summary>
    public void Set(string name, float value) => Set(name, [value]);

    /// <summary>Sets a <c>bool</c> uniform of this material.</summary>
    public void Set(string name, bool value) => Set(name, [value ? 1f : 0f]);

    /// <summary>Sets a <c>vec2</c> uniform of this material.</summary>
    public void Set(string name, Vector2 value) => Set(name, [value.X, value.Y]);

    /// <summary>Sets a <c>vec3</c> uniform of this material.</summary>
    public void Set(string name, Vector3 value) => Set(name, [value.X, value.Y, value.Z]);

    /// <summary>Sets a <c>vec4</c> uniform of this material.</summary>
    public void Set(string name, Vector4 value) => Set(name, [value.X, value.Y, value.Z, value.W]);

    /// <summary>A <c>vec4</c> from a colour, as numbers from 0 to 1.</summary>
    public void Set(string name, Rgba color) => Set(name, [color.R / 255f, color.G / 255f, color.B / 255f, color.A / 255f]);

    /// <summary>A <c>mat4</c>, in memory order (see <see cref="Shader.Set(string, Matrix4x4)"/>).</summary>
    public unsafe void Set(string name, Matrix4x4 value) => Set(name, new ReadOnlySpan<float>(&value, 16));

    /// <summary>Numbers as they are: a vector, a matrix column by column, or an array's elements one after another.</summary>
    public unsafe void Set(string name, ReadOnlySpan<float> values)
    {
        if (values.IsEmpty) return;
        fixed (float* p = values) Dnh_Material_SetFloats(Handle, name, p, values.Length);
    }

    /// <summary>A <c>uniform sampler2D</c>: an image file, or a render target's name.</summary>
    public void SetTexture(string name, string texturePath) => Dnh_Material_SetTexture(Handle, name, texturePath);

    /// <summary>Back to the default: the shader file's value, else the GLSL source's.</summary>
    public void Reset(string name) => Dnh_Material_Reset(Handle, name);

    /// <summary>All the numbers the uniform holds for this material; empty for a sampler or a name the shader does not declare.</summary>
    public unsafe float[] Get(string name)
    {
        Span<float> buffer = stackalloc float[1024];
        int count;
        fixed (float* p = buffer) count = Dnh_Material_GetFloats(Handle, name, p, buffer.Length);
        return buffer[..count].ToArray();
    }

    /// <summary>Lets go of the material; objects drawn with it keep it.</summary>
    public void Release() => Dnh_Material_Release(Handle);
}
