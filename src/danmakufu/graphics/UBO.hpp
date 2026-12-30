#pragma once

#include "danmakufu/core/Math.hpp"

namespace danmakufu {
// The structs below mirror the GLSL std140 uniform-block layouts declared by the built-in shaders
// (Graphics/shaders/*.glsl, std140) byte-for-byte - see the binding contract documented in sprite2d.glsl
// (Camera at binding 0, Object at 1, Fog at 2, Light at 3 - UniformStream::Binding).
struct alignas(16) CameraData {
  alignas(16) mat4 viewProjectionMatrix; // Offset: 0   | Size: 64
  alignas(16) mat4 viewMatrix;           // Offset: 64  | Size: 64
  alignas(16) mat4 projectionMatrix;     // Offset: 128 | Size: 64

  alignas(16) vec3 viewPosition; // Offset: 192 | Size: 12
  float _padding0;               // Offset: 204 | Size: 4 (Pad to 16 bytes)
}; // Total Size: 208 bytes

static_assert(sizeof(CameraData) == 208, "CameraData size mismatch");

enum class FogMode : int32_t {
  None = 0,
  Linear,
  Exponential,
  Exponential2,
};

struct alignas(16) FogData {
  // float4, not u8color4: the shader blends fog linearly and needs a normalized color:
  // an 8-bit-per-channel color here would only occupy 4 of the 16 bytes std140 expects,
  // misaligning every field after it.
  alignas(16) vec4 color; // Offset: 0   | Size: 16

  alignas(4) float start;   // Offset: 16  | Size: 4
  alignas(4) float end;     // Offset: 20  | Size: 4
  alignas(4) float density; // Offset: 24  | Size: 4
  alignas(4) FogMode mode;  // Offset: 28  | Size: 4
}; // Total Size: 32 bytes

static_assert(sizeof(FogData) == 32, "FogData size mismatch");

struct alignas(16) LightData {
  alignas(16) vec3 direction; // Offset: 0   | Size: 12
  alignas(4) int enable;      // Offset: 12  | Size: 4

  alignas(16) vec4 ambient;  // Offset: 16  | Size: 16
  alignas(16) vec4 diffuse;  // Offset: 32  | Size: 16
  alignas(16) vec4 specular; // Offset: 48  | Size: 16
}; // Total Size: 64 bytes

static_assert(sizeof(LightData) == 64, "LightData size mismatch");

struct alignas(16) MaterialData {
  alignas(16) vec4 ambientMatrix;  // Offset: 0   | Size: 16
  alignas(16) vec4 diffuseMatrix;  // Offset: 16  | Size: 16
  alignas(16) vec4 specularMatrix; // Offset: 32  | Size: 16

  alignas(4) float shininessMatrix; // Offset: 48  | Size: 4
  float _padding0[3];               // Offset: 52  | Size: 12 (Pad struct to multiple of 16)
}; // Total Size: 64 bytes

static_assert(sizeof(MaterialData) == 64, "MaterialData size mismatch");

// Per-draw data pushed alongside CameraData. Mirrors the built-in shaders' ObjectData
// cbuffer (b1/space1 for the model matrix + b2/space3 usage flags).
struct alignas(16) ObjectData {
  alignas(16) mat4 modelMatrix; // Offset: 0  | Size: 64
  alignas(16) vec4 color;       // Offset: 64 | Size: 16 (modulates vertex color)
  alignas(4) float time;        // Offset: 80 | Size: 4
  alignas(4) u32 flags;         // Offset: 84 | Size: 4 (bit0: hasTexture, bit1: invertRGB)
  vec2 targetSize;              // Offset: 88 | Size: 8 (the framebuffer drawn into, in pixels: SCREEN_UV of the shader language)
}; // Total Size: 96 bytes

static_assert(sizeof(ObjectData) == 96, "ObjectData size mismatch");

enum ObjectFlags : u32 {
  OBJECT_FLAG_HAS_TEXTURE = 1u << 0,
  OBJECT_FLAG_INVERT_RGB = 1u << 1,
};
} // namespace danmakufu