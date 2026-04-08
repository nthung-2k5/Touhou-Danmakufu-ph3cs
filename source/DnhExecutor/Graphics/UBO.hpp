#pragma once

#include "Core/Math.hpp"

struct alignas(16) CameraData {
  alignas(16) mat4 viewProjectionMatrix; // Offset: 0   | Size: 64
  alignas(16) mat4 viewMatrix;           // Offset: 64  | Size: 64
  alignas(16) mat4 projectionMatrix;     // Offset: 128 | Size: 64

  alignas(16) vec3 viewPosition; // Offset: 192 | Size: 12
  float _padding0;               // Offset: 204 | Size: 4 (Pad to 16 bytes)
}; // Total Size: 208 bytes

enum class FogMode : int32_t {
  None = 0,
  Linear,
  Exponential,
  Exponential2,
};

struct alignas(16) FogData {
  alignas(16) u8color4 color; // Offset: 0   | Size: 16

  alignas(4) float start;   // Offset: 16  | Size: 4
  alignas(4) float end;     // Offset: 20  | Size: 4
  alignas(4) float density; // Offset: 24  | Size: 4
  alignas(4) FogMode mode;  // Offset: 28  | Size: 4
}; // Total Size: 32 bytes

struct alignas(16) LightData {
  alignas(16) vec3 direction; // Offset: 0   | Size: 12
  float _padding0;            // Offset: 12  | Size: 4 (vec3 leaves 4 bytes empty)

  alignas(16) vec4 ambient;  // Offset: 16  | Size: 16
  alignas(16) vec4 diffuse;  // Offset: 32  | Size: 16
  alignas(16) vec4 specular; // Offset: 48  | Size: 16
}; // Total Size: 64 bytes

struct alignas(16) MaterialData {
  alignas(16) vec4 ambientMatrix;  // Offset: 0   | Size: 16
  alignas(16) vec4 diffuseMatrix;  // Offset: 16  | Size: 16
  alignas(16) vec4 specularMatrix; // Offset: 32  | Size: 16

  alignas(4) float shininessMatrix; // Offset: 48  | Size: 4
  float _padding0[3];               // Offset: 52  | Size: 12 (Pad struct to multiple of 16)
}; // Total Size: 64 bytes