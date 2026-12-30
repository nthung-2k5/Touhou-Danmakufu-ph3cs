---
id: API-046
title: "The GLSL contract"
type: reference
track: api-reference
audience: shader-artist
build_scope: runtime
version: "develop (engine 1.4.0.1, scripting API 1.0.0)"
prerequisites: [../shaders.md]
related: [../shaders.md, shader-language.md, ../guides/materials.md]
---

# The GLSL contract

What a shader written in plain GLSL has to look like. Most shaders are shorter in the [shader language](shader-language.md), which is translated to this.

## Summary

- One file holds both stages, between `#ifdef VERTEX_SHADER` and `#ifdef FRAGMENT_SHADER`. The engine compiles it twice.
- The version is GLSL 4.60 core. **Write no `#version` line**: the engine adds it.
- Matrices are column-major: `g_ViewProjection * g_Model * vec4(position, 1.0)`.
- `v = 0` is the top of an image.
- A shader declares only the blocks it uses, but a block it declares must match byte for byte.

`builtin:<name>` loads one of the engine's own: `sprite2d`, `sprite3d`, `unlit3d`, `instanced2d` and `instanced3d`. The files `composite`, `display` and `hitbox`
are for the engine's own passes.

## Uniform blocks

All are `std140`.

| Binding | Block | Members |
| --- | --- | --- |
| 0 | `CameraData` | `mat4 g_ViewProjection; mat4 g_View; mat4 g_Projection; vec3 g_ViewPosition; float` (unused) |
| 1 | `ObjectData` | `mat4 g_Model; vec4 g_Color; float g_Time; uint g_Flags; vec2 g_TargetSize;` |
| 2 | `FogData` | `vec4 g_FogColor; float g_FogStart; float g_FogEnd; float g_FogDensity; int g_FogMode;` |
| 3 | `LightData` | `vec3 g_LightDirection; int g_LightEnable; vec4 g_LightAmbient; vec4 g_LightDiffuse; vec4 g_LightSpecular;` |

| Member | Meaning |
| --- | --- |
| `g_Color` | the object's colour and opacity, to be multiplied in |
| `g_Time` | seconds of drawing since the engine started |
| `g_Flags` | bit 0 (`1u`): the object has a texture; bit 1 (`2u`): invert the RGB of the result |
| `g_TargetSize` | the size of the target drawn into, in pixels |
| `g_FogMode` | 0 none, 1 linear, 2 exponential, 3 exponential squared |

| Sampler | Meaning |
| --- | --- |
| `layout(binding = 0) uniform sampler2D g_MainTex` | the object's texture |
| `uniform sampler2D g_ScreenTexture` | what has been drawn so far; costs one full-screen copy for each layer that uses it |
| any other `uniform sampler2D` | set with `Shader.SetTexture` / `shader:setTexture`, or by a material |

Uniforms outside the blocks are the shader's own values.

## Vertex inputs

| Location | Type | Value |
| --- | --- | --- |
| 0 | `vec3` | position |
| 1 | `vec4` | colour |
| 2 | `vec2` | texture coordinates |
| 3 | `vec3` | normal; 3D objects only |

Particle lists are drawn instanced and add one set for each particle:

| Location | Type | Value |
| --- | --- | --- |
| 4 | `vec4` | colour |
| 5 | `vec4` | position; `w` is the user value x |
| 6 | `vec4` | scale; `w` is the user value y |
| 7 | `vec4` | angle; `w` is the user value z |

The fragment stage writes one `vec4` at location 0.

## Example

```glsl
layout(std140, binding = 0) uniform CameraData {
  mat4 g_ViewProjection;
  mat4 g_View;
  mat4 g_Projection;
  vec3 g_ViewPosition;
  float _cameraPad0;
};
layout(std140, binding = 1) uniform ObjectData {
  mat4 g_Model;
  vec4 g_Color;
  float g_Time;
  uint g_Flags;
  vec2 g_TargetSize;
};

uniform float frame_;

#ifdef VERTEX_SHADER
layout(location = 0) in vec3 a_Position;
layout(location = 1) in vec4 a_Color;
layout(location = 2) in vec2 a_UV;
layout(location = 0) out vec4 v_Color;
layout(location = 1) out vec2 v_UV;

void main() {
  gl_Position = g_ViewProjection * g_Model * vec4(a_Position, 1.0);
  v_Color = a_Color * g_Color;
  v_UV = a_UV;
}
#endif

#ifdef FRAGMENT_SHADER
layout(binding = 0) uniform sampler2D g_MainTex;
layout(location = 0) in vec4 v_Color;
layout(location = 1) in vec2 v_UV;
layout(location = 0) out vec4 o_Color;

void main() {
  vec2 uv = v_UV + vec2(sin(v_UV.y * 20.0 + frame_ * 0.1) * 0.01, 0.0);
  o_Color = texture(g_MainTex, uv) * v_Color;
  if (o_Color.a <= 0.0) discard;
}
#endif
```

## Errors

- A shader that does not compile is logged with the compiler's messages. The call that loads it returns null or `nil`, or `false` from `SetShader`.
- In `0(12) : error ...` the `0` is your file and `12` its line.
- Setting a value the shader does not declare, or does not use, does nothing.
- A block whose members differ from the table reads wrong values, without an error.
