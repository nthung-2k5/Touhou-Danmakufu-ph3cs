// SampleVS03.glsl - a shader for a 3D primitive: the engine's transform and linear fog, written out, with the texture scrolled by `frame_`
// (the original sample's SampleVS03_HLSL.txt).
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

layout(std140, binding = 2) uniform FogData {
  vec4 g_FogColor;
  float g_FogStart;
  float g_FogEnd;
  float g_FogDensity;
  int g_FogMode; // 0: none, 1: linear, 2: exponential, 3: exponential squared
};

#define OBJECT_FLAG_HAS_TEXTURE 1u

#ifdef VERTEX_SHADER
layout(location = 0) in vec3 a_Position;
layout(location = 1) in vec4 a_Color;
layout(location = 2) in vec2 a_UV;
layout(location = 3) in vec3 a_Normal;

layout(location = 0) out vec4 v_Color;
layout(location = 1) out vec2 v_UV;
layout(location = 2) out float v_Fog;

void main() {
  vec4 viewPos = g_View * (g_Model * vec4(a_Position, 1.0));

  v_Color = a_Color * g_Color;
  v_UV = a_UV;
  v_Fog = 1.0;
  if (g_FogMode == 1) v_Fog = clamp((g_FogEnd - length(viewPos.xyz)) / max(g_FogEnd - g_FogStart, 0.0001), 0.0, 1.0);

  gl_Position = g_Projection * viewPos;
}
#endif

#ifdef FRAGMENT_SHADER
layout(binding = 0) uniform sampler2D g_MainTex;
uniform float frame_; // how far the texture has scrolled, in whole textures

layout(location = 0) in vec4 v_Color;
layout(location = 1) in vec2 v_UV;
layout(location = 2) in float v_Fog;

layout(location = 0) out vec4 o_Color;

void main() {
  vec4 color = vec4(1.0);
  if ((g_Flags & OBJECT_FLAG_HAS_TEXTURE) != 0u) color = texture(g_MainTex, fract(v_UV - vec2(frame_, 0.0)));
  color.rgb = mix(g_FogColor.rgb, color.rgb, v_Fog);
  o_Color = color * v_Color;
}
#endif
