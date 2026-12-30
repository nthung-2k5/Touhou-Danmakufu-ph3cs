// SampleVS01.glsl - a shader for a 2D primitive that scrolls its texture along the strip by `frame_` (the original sample's
// SampleVS01_HLSL.txt does the same in the pixel stage). The vertex stage is the engine's own transform, written out so it can be changed.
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

#ifdef VERTEX_SHADER
layout(location = 0) in vec3 a_Position;
layout(location = 1) in vec4 a_Color;
layout(location = 2) in vec2 a_UV;

layout(location = 0) out vec4 v_Color;
layout(location = 1) out vec2 v_UV;

void main() {
  gl_Position = g_ViewProjection * (g_Model * vec4(a_Position, 1.0));
  v_Color = a_Color * g_Color;
  v_UV = a_UV;
}
#endif

#ifdef FRAGMENT_SHADER
layout(binding = 0) uniform sampler2D g_MainTex;
uniform float frame_; // how far the texture has scrolled, in whole textures

layout(location = 0) in vec4 v_Color;
layout(location = 1) in vec2 v_UV;

layout(location = 0) out vec4 o_Color;

void main() {
  vec4 color = v_Color;
  // (the texture repeats: fract wraps the coordinate)
  if ((g_Flags & OBJECT_FLAG_HAS_TEXTURE) != 0u) color *= texture(g_MainTex, fract(v_UV - vec2(frame_, 0.0)));
  o_Color = color;
}
#endif
