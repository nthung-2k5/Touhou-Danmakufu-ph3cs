using System.Numerics;

namespace Danmakufu.Host;

/// <summary>
/// A shader program of your own (the old <c>ObjShader_*</c>). A file that starts with <c>shader_type canvas_item;</c> or
/// <c>shader_type spatial;</c> is in the engine's Godot-style shader language (docs/scripting/shaders.md);
/// otherwise it is a GLSL file that follows the contract at the top of the engine's
/// <c>Graphics/shaders/sprite2d.glsl</c> - both stages in the one file, under <c>#ifdef VERTEX_SHADER</c> and
/// <c>#ifdef FRAGMENT_SHADER</c>, without a <c>#version</c> line.
/// <code>
/// Shader wave = Shader.Load(ScriptDirectory + "Wave.glsl") ?? throw new InvalidOperationException("no wave shader");
/// sprite.SetShader(wave.Path);      // the shader an object is drawn with
/// wave.Set("frame_", frame);        // uniform float frame_;
/// </code>
/// A value belongs to the program: every object drawn with it sees it (for values of one object's own, see <see cref="Material"/>). A name the shader does not declare is ignored. The engine
/// lets go of the programs when the stage ends.
/// </summary>
public sealed class Shader
{
    private Shader(string path) => Path = path;

    /// <summary>What <see cref="DanmakufuObject.SetShader"/> takes.</summary>
    public string Path { get; }

    /// <summary>Loads a shader file, or one of the engine's own as <c>builtin:name</c>; null if it cannot be loaded.</summary>
    public static Shader? Load(string path) => Dnh_Shader_Load(path) != 0 ? new Shader(path) : null;

    /// <summary>ObjShader_SetFloat: sets a <c>float</c> uniform of the shader.</summary>
    public void Set(string name, float value) => Set(name, [value]);

    /// <summary>ObjShader_SetVector: sets a <c>vec2</c> uniform.</summary>
    public void Set(string name, Vector2 value) => Set(name, [value.X, value.Y]);

    /// <summary>ObjShader_SetVector: sets a <c>vec3</c> uniform.</summary>
    public void Set(string name, Vector3 value) => Set(name, [value.X, value.Y, value.Z]);

    /// <summary>ObjShader_SetVector: sets a <c>vec4</c> uniform.</summary>
    public void Set(string name, Vector4 value) => Set(name, [value.X, value.Y, value.Z, value.W]);

    /// <summary>
    /// A <c>mat4</c>. The numbers go over in memory order, which gives a GLSL matrix that does to column vectors what
    /// <paramref name="value"/> does to row vectors: <c>matrix * point</c> in the shader.
    /// </summary>
    public unsafe void Set(string name, Matrix4x4 value) => Set(name, new ReadOnlySpan<float>(&value, 16));

    /// <summary>Floats as they are: 1 to 4 for a float or vector, 9 for a <c>mat3</c>, 16 for a <c>mat4</c> (column by column).</summary>
    public unsafe void Set(string name, ReadOnlySpan<float> values)
    {
        if (values.IsEmpty) return;
        fixed (float* p = values) Dnh_Shader_SetFloats(Path, name, p, values.Length);
    }

    /// <summary>A <c>uniform sampler2D</c>: an image file, or a render target's name (<see cref="RenderTexture.Reserved"/>).</summary>
    public void SetTexture(string name, string texturePath) => Dnh_Shader_SetTexture(Path, name, texturePath);

    /// <summary>Back to the value the GLSL source gives it.</summary>
    public void Reset(string name) => Dnh_Shader_Reset(Path, name);

    /// <summary>All the numbers the uniform holds; empty for a sampler or a name the shader does not declare.</summary>
    public unsafe float[] Get(string name)
    {
        Span<float> buffer = stackalloc float[1024];
        int count;
        fixed (float* p = buffer) count = Dnh_Shader_GetFloats(Path, name, p, buffer.Length);
        return buffer[..count].ToArray();
    }
}
