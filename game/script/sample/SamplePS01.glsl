// SamplePS01.glsl - a pixel shader: monotone. The vertex stage is the engine's own (Graphics/shaders/sprite2d.glsl); the fragment stage
// averages the colour channels (the original sample's SamplePS01_HLSL.txt).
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

layout(location = 0) in vec4 v_Color;
layout(location = 1) in vec2 v_UV;

layout(location = 0) out vec4 o_Color;

void main() {
  vec4 color = v_Color;
  if ((g_Flags & OBJECT_FLAG_HAS_TEXTURE) != 0u) color *= texture(g_MainTex, v_UV);

  // the monotone: the average of the three channels
  o_Color = vec4(vec3((color.r + color.g + color.b) * 0.3333), color.a);
}
#endif
