# Shaders

An object can be drawn with a shader of your own, from C# or from Luau alike. The shader is a file, in one of two forms:

- the engine's **shader language**, written the way Godot's shaders are (a file that starts with `shader_type canvas_item;` or
  `shader_type spatial;`), which the engine translates when it loads it ([below](#the-shader-language-godot-style));
- **GLSL**, one file for both stages (`#ifdef VERTEX_SHADER` / `#ifdef FRAGMENT_SHADER`, no `#version` line) that follows the
  contract at the top of the engine's `source/DnhExecutor/Graphics/shaders/sprite2d.glsl`. The Luau samples' `.glsl` files
  (`script/sample/`, `SamplePS01`-`PS03`, `SampleVS01`-`VS03`, `SampleRC02`) are good starting points.

Everything that takes a shader takes either form, and `builtin:<name>` names one of the engine's own.

## Using a shader

| | C# | Luau |
| --- | --- | --- |
| draw an object with it | `sprite.SetShader(path)` | `sprite:setShader(path)` |
| back to the engine's own (also takes a material off) | `sprite.ResetShader()` | `sprite:resetShader()` |
| load it, to set its values | `Shader.Load(path)` (null if it cannot be loaded) | `Shader.load(path)` (`@std/shader`) |
| a value | `shader.Set("frame_", t)` (a float, a `Vector2`-`4`, a `Matrix4x4`, or a span of floats) | `shader:setFloat("frame_", t)`, `shader:setFloats("waveColor_", { 1, 0.1, 0.1 })` |
| a texture (`uniform sampler2D`, texture unit 1 and up) | `shader.SetTexture("textureMask_", path)` | `shader:setTexture("textureMask_", "mask.png")` |

`SetShader` works on render objects (sprites, primitives, text, meshes ...) and on shots, items of an item data sheet, enemies and the
player alike, but not on built-in items, which are drawn together.

```csharp
Shader wave = Shader.Load(ScriptDirectory + "Wave.glsl") ?? throw new InvalidOperationException("no wave shader");
sprite.SetShader(wave.Path);
wave.Set("frame_", frame);                              // uniform float frame_;
wave.Set("waveColor_", new Vector3(1, 0.1f, 0.1f));     // uniform vec3 waveColor_;
wave.SetTexture("textureMask_", ScriptDirectory + "mask.png");
```

```lua
local shader = Shader.load(script.directory() .. "Wave.glsl")
sprite:setShader(shader.path)
shader:setFloat("frame_", t)                    -- uniform float frame_;
shader:setFloats("waveColor_", { 1, 0.1, 0.1 }) -- uniform vec3 waveColor_;
shader:setTexture("textureMask_", "mask.png")   -- uniform sampler2D textureMask_;
```

The values set this way belong to the program: every object drawn with it sees them. A name the shader does not declare is ignored.

### Materials: values of one object's own

For values of one object's own, give it a **material** (Godot's ShaderMaterial): a shader with values of its own, which any number of
materials can share.

```csharp
Material glow = Material.Create(ScriptDirectory + "Glow.glsl") ?? throw new InvalidOperationException("no glow shader");
glow.Set("strength", 0.8f);                     // uniform float strength;
glow.Set("tint", new Rgba(255, 64, 64, 255));   // uniform vec4 tint; (as 0-1)
sprite.SetMaterial(glow);
Material blue = glow.Duplicate();               // same shader, a copy of the values
blue.Set("tint", new Rgba(64, 64, 255, 255));
Boss.SetMaterial(blue);                         // shots, items of an item data sheet, enemies and the player too
```

```lua
local glow = Material.new(script.directory() .. "Glow.glsl")    -- @std/material
glow:set("strength", 0.8)             -- a number, boolean, list of numbers, or a texture name; nil = back to the default
glow:setColor("tint", 0xFFFF4040)     -- vec4 from packed ARGB
sprite:setMaterial(glow)
local blue = glow:duplicate()         -- same shader, a copy of the values
blue:setColor("tint", 0xFF4040FF)
boss:setMaterial(blue)
print(blue:get("strength"))           -- 0.8
```

A value a material does not set is the shader's (`shader.Set` / `shader:setFloat`), else the one the GLSL source initialises it with
(`uniform float strength = 0.5;`), else zero. Values fill a uniform by its declared type (float, int, bool, uint, vectors, `mat2`-`mat4`
column by column, arrays of them). Objects with different materials are drawn in different batches: share one material between the many
shots that look alike. In C#, `material.Release()` lets go of a material (objects drawn with it keep it); otherwise it lasts until the
end of the stage.

### Fully transparent pixels

The engine's own shaders do not draw a pixel whose alpha (the texture's times the object's) is 0, whatever the blend mode. Some modes do
not look at alpha (`Multiply`, `AddRgb`, `Shadow`, `InvDestRgb`, `None`), and would otherwise show the colour a picture has stored under
its transparent parts. In those modes a pixel that is only nearly transparent is still drawn at full strength. A `spatial`
shader (below) skips such pixels too; a `canvas_item` or plain GLSL one decides for itself: `if (COLOR.a <= 0.0) discard;` at the end of
`fragment()` (`o_Color.a` in GLSL) does the same.

### A whole range of layers

To change how a whole range of draw layers looks (what the old `SetShaderI` did), either put a full-screen sprite above them whose
shader reads the screen (`hint_screen_texture`, below), or draw them into a texture with `RenderTexture.Render` /
`RenderTexture.render` and show that texture with a sprite that has the shader (the Luau samples `SamplePS01`, `SamplePS02`).

## The shader language (Godot-style)

A shader file that starts with `shader_type canvas_item;` or `shader_type spatial;` is written the way Godot's are, and the engine
translates it into the GLSL contract when it loads it.

```glsl
shader_type canvas_item;
render_mode blend_add;

uniform vec4 tint : source_color = vec4(1.0, 0.5, 0.2, 1.0);
uniform float strength : hint_range(0.0, 1.0) = 0.5;
uniform sampler2D mask;
varying vec2 local;

void vertex() {
    local = VERTEX;
}

void fragment() {
    float wave = sin(UV.y * 20.0 + TIME * 4.0) * strength;
    COLOR = texture(TEXTURE, UV + vec2(wave * 0.01, 0.0)) * tint;
    COLOR.a *= texture(mask, UV).r;
}
```

- `canvas_item` is for everything 2D: sprites, primitives, text, shots, items. `vertex()` gets `VERTEX` (vec2, the object's own space),
  `UV` and `COLOR`; `fragment()` gets `UV`, `COLOR` (the vertex colour already times the texture, as in Godot), `TEXTURE`,
  `TEXTURE_PIXEL_SIZE` and `FRAGCOORD`, and writes `COLOR`.
- `spatial` is for 3D sprites, primitives and meshes. `vertex()` can move `VERTEX` and `NORMAL`; `fragment()` sets `ALBEDO`, `ALPHA`,
  `EMISSION` and `NORMAL`, and the engine then lights the result (its one directional light) and fogs it, as its own 3D shader does.
  Unlike Godot, `ALBEDO` and `ALPHA` start as the vertex colour times the object's texture, so a shader that only adds `EMISSION` keeps
  the object's look, and `VERTEX` and `NORMAL` in `fragment()` are in world space, not view space.
- Both: `TIME`, `MODEL_MATRIX`, `VIEW_MATRIX`, `PROJECTION_MATRIX`, `INV_VIEW_MATRIX`, `CAMERA_POSITION_WORLD`, `PI`, `TAU`, `E`,
  `SCREEN_UV` and `SCREEN_PIXEL_SIZE`.
- Reading the screen (distortion, heat haze, a lens): declare `uniform sampler2D screen_tex : hint_screen_texture;` (Godot 4) or use
  `SCREEN_TEXTURE` (Godot 3), and sample it at `SCREEN_UV`:

    ```glsl
    shader_type canvas_item;
    uniform sampler2D screen_tex : hint_screen_texture;
    void fragment() {
        vec2 wobble = vec2(sin(SCREEN_UV.y * 40.0 + TIME * 6.0), 0.0) * SCREEN_PIXEL_SIZE * 3.0;
        COLOR = vec4(texture(screen_tex, SCREEN_UV + wobble).rgb, 1.0);
    }
    ```

    The picture is what has been drawn so far, copied at the first object of each draw layer whose shader reads it: everything in lower
    layers is in it, and objects of the same layer share one copy, so they do not see each other. Inside a `RenderTexture.Render` pass it
    is that texture's picture so far. Each copy costs one full-screen copy, so give a screen-reading shader to a few large objects rather
    than to many bullets on different layers. A plain GLSL shader gets the same picture by declaring `uniform sampler2D g_ScreenTexture;`
    (and `g_TargetSize` in `ObjectData` is the screen's size in pixels).

- `render_mode`: `blend_mix`, `blend_add`, `blend_sub`, `blend_mul`, `blend_disabled` (in place of the object's blend mode), `unshaded`;
  for `spatial` also `fog_disabled`, `cull_back`, `cull_front`, `cull_disabled`, `depth_draw_opaque`, `depth_draw_always`,
  `depth_draw_never`, `depth_test_disabled`.
- Uniform hints (`: hint_range(...)`, `: source_color`, `: filter_nearest` ...) are accepted and have no effect yet; defaults (`= 0.5`)
  are kept and are what a material starts from. A uniform the shader never uses is dropped by the GLSL compiler and cannot be set.
- Compile errors name the lines of your file: in `0(12) : error ...` the `0` is your file and `12` its line.
- Not available yet: `light()`, `instance` and `global` uniforms, `hint_depth_texture` and `hint_normal_roughness_texture`, and 3D
  particle lists, which draw instanced and need a hand-written GLSL shader.

## Porting an old shader

The renderer is OpenGL, so an HLSL shader of the old engine has to be rewritten, in the shader language above or in GLSL. The old
functions map as follows; [Porting from Danmakufu](porting-from-dnh.md#not-available-and-what-to-do-instead) lists what has no
equivalent.

| Old | C# | Luau |
| --- | --- | --- |
| `ObjRender_SetShaderO`, `ObjShader_ResetShader` | `obj.SetShader(path)`, `obj.ResetShader()` | `obj:setShader(path)`, `obj:resetShader()` |
| `ObjShader_SetFloat`, `_SetVector`, `_SetMatrix`, `_SetTexture` | `shader.Set(name, ...)`, `shader.SetTexture(name, path)` | `shader:setFloat`, `setFloats`, `setTexture` |
| several `ObjShader_Create` objects on one file | a `Material` each | a `Material` each |
| `ObjShader_SetTechnique` | none: GLSL has no techniques | none |
| `SetShaderI`, `ResetShaderI` | see [A whole range of layers](#a-whole-range-of-layers) | the same |
