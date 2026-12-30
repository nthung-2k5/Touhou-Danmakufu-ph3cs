---
id: DOC-025
title: "The shader language"
type: reference
track: none
audience: shader-artist
build_scope: runtime
version: "develop (engine 1.4.0.1, scripting API 1.0.0)"
prerequisites: [../concepts/coordinates.md]
related: [../shaders.md, ../guides/materials.md]
---

<!-- page: DOC-025 -->
# The shader language

The engine's own shader language, written the way Godot's shaders are. The engine translates it to GLSL when it loads the file. Using a shader
is in [Draw with a shader](../shaders.md); shaders written in GLSL are in [The GLSL contract](glsl-contract.md).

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

## canvas_item and spatial

The file starts with one of them.

| | `shader_type canvas_item;` | `shader_type spatial;` |
| --- | --- | --- |
| for | sprites, primitives, text, shots, items | 3D sprites, 3D primitives, meshes |
| `vertex()` | gets and may change `VERTEX` (`vec2`, the object's own space), `UV`, `COLOR` | may change `VERTEX` and `NORMAL` |
| `fragment()` | writes `COLOR` | sets `ALBEDO`, `ALPHA`, `EMISSION`, `NORMAL` |
| afterwards | nothing | the engine lights the result with its one directional light, and fogs it |
| a pixel with alpha 0 | is drawn, unless the shader discards it | is skipped |

Every function is optional.

## Built-in names

| Name | In | Value |
| --- | --- | --- |
| `UV` | both | texture coordinates |
| `COLOR` | both | the vertex colour times the object's; in `fragment()` of a `canvas_item` shader also times the texture |
| `TEXTURE`, `TEXTURE_PIXEL_SIZE` | `fragment()`, `canvas_item` | the object's texture; the size of one of its pixels in UV |
| `FRAGCOORD` | `fragment()` | the pixel's place on the target |
| `ALBEDO`, `ALPHA`, `EMISSION`, `NORMAL` | `fragment()`, `spatial` | the surface; `ALBEDO` and `ALPHA` start as the vertex colour times the texture |
| `TIME` | both | seconds of drawing since the engine started; not the stage's time |
| `MODEL_MATRIX`, `VIEW_MATRIX`, `PROJECTION_MATRIX`, `INV_VIEW_MATRIX` | both | the transforms |
| `CAMERA_POSITION_WORLD` | both | where the camera is |
| `SCREEN_UV` | `fragment()` | the pixel's place on the target, 0 to 1 |
| `SCREEN_PIXEL_SIZE` | both | the size of one pixel of the target, in the same units |
| `PI`, `TAU`, `E` | both | constants |

## Reading the screen

Declare a sampler with `hint_screen_texture`, or use `SCREEN_TEXTURE`, and sample it at `SCREEN_UV`.

```glsl
shader_type canvas_item;
uniform sampler2D screen_tex : hint_screen_texture;
void fragment() {
    vec2 wobble = vec2(sin(SCREEN_UV.y * 40.0 + TIME * 6.0), 0.0) * SCREEN_PIXEL_SIZE * 3.0;
    COLOR = vec4(texture(screen_tex, SCREEN_UV + wobble).rgb, 1.0);
}
```

- The picture is what has been drawn so far, copied at the first object of each draw layer whose shader reads it. Objects of one layer share a copy and
  do not see each other.
- **Each layer that reads the screen costs one full-screen copy.** Use it on a few large objects, not on bullets spread over layers.
- Inside `RenderTexture.Render` it is the picture of that texture so far.

## render_mode

| Mode | For | Effect |
| --- | --- | --- |
| `blend_mix`, `blend_add`, `blend_sub`, `blend_mul`, `blend_disabled` | both | used in place of the object's blend mode |
| `unshaded` | both | no light |
| `fog_disabled` | `spatial` | no fog |
| `cull_back`, `cull_front`, `cull_disabled` | `spatial` | which side of a face is not drawn |
| `depth_draw_always`, `depth_draw_never` | `spatial` | depth is written, or not; `depth_draw_opaque` is accepted and changes nothing |
| `depth_test_disabled` | `spatial` | depth is not tested |

## Uniform hints

- `hint_screen_texture` works as above. **The other hints (`hint_range`, `source_color`, `filter_nearest` ...) are accepted and have no effect yet.**
- A default (`= 0.5`) is kept. It is what a material starts from.
- A uniform the shader never uses is dropped by the compiler and cannot be set.
- Compile errors name the lines of your file: in `0(12) : error ...` the `12` is the line.

## Differences from Godot

- `ALBEDO` and `ALPHA` start as the object's look, not white. A shader that only adds `EMISSION` keeps the picture.
- In `fragment()` of a `spatial` shader, `VERTEX` and `NORMAL` are in world space, not in view space.
- There is one directional light, and no `light()` function.

## Not available

- `light()`
- `instance` and `global` uniforms
- `hint_depth_texture` and `hint_normal_roughness_texture`
- 3D particle lists: they are drawn instanced and need a shader written in [GLSL](glsl-contract.md)
