// SampleRC02.glsl - the instanced 2D particle shader of the engine (Graphics/shaders/instanced2d.glsl) with one change: the
// alpha of a particle is multiplied by its first "extra" number (a_InstPosEx.w), clamped to 0..1. The original sample did the same
// in HLSL (SampleRC02_HLSL.txt).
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
  uint g_Flags; // bit0: has texture, bit1: invert RGB
  vec2 _objectPad0;
};

#define OBJECT_FLAG_HAS_TEXTURE 1u
#define OBJECT_FLAG_INVERT_RGB 2u

#ifdef VERTEX_SHADER
layout(location = 0) in vec3 a_Position;
layout(location = 1) in vec4 a_Color;
layout(location = 2) in vec2 a_UV;

layout(location = 4) in vec4 a_InstColor;
layout(location = 5) in vec4 a_InstPosEx;   // xyz = position, w = extra 1
layout(location = 6) in vec4 a_InstScaleEx; // xyz = scale,    w = extra 2
layout(location = 7) in vec4 a_InstAngleEx; // xyz = angle,    w = extra 3

layout(location = 0) out vec4 v_Color;
layout(location = 1) out vec2 v_UV;
layout(location = 2) out float v_ExAlpha;

mat3 eulerToMatrix(vec3 angle) {
  float sx = sin(angle.x), cx = cos(angle.x);
  float sy = sin(angle.y), cy = cos(angle.y);
  float sz = sin(angle.z), cz = cos(angle.z);

  mat3 rx = mat3(1.0, 0.0, 0.0, 0.0, cx, sx, 0.0, -sx, cx);
  mat3 ry = mat3(cy, 0.0, -sy, 0.0, 1.0, 0.0, sy, 0.0, cy);
  mat3 rz = mat3(cz, sz, 0.0, -sz, cz, 0.0, 0.0, 0.0, 1.0);

  return ry * rx * rz;
}

void main() {
  mat3 rotation = eulerToMatrix(a_InstAngleEx.xyz);
  vec3 worldPos = rotation * (a_Position * a_InstScaleEx.xyz) + a_InstPosEx.xyz;

  gl_Position = g_ViewProjection * vec4(worldPos, 1.0);
  v_Color = a_Color * a_InstColor * g_Color;
  v_UV = a_UV;
  v_ExAlpha = clamp(a_InstPosEx.w, 0.0, 1.0);
}
#endif

#ifdef FRAGMENT_SHADER
layout(binding = 0) uniform sampler2D g_MainTex;

layout(location = 0) in vec4 v_Color;
layout(location = 1) in vec2 v_UV;
layout(location = 2) in float v_ExAlpha;

layout(location = 0) out vec4 o_Color;

void main() {
  vec4 color = v_Color;

  if ((g_Flags & OBJECT_FLAG_HAS_TEXTURE) != 0u) {
    color *= texture(g_MainTex, v_UV);
  }

  color.a *= v_ExAlpha;
  o_Color = color;
}
#endif
