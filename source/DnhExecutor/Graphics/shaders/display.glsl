// display.glsl - final composite pass: blits the frame accumulator to the window through
// DisplaySettings::mDisplayMatrix (letterboxing/aspect correction, passed as ObjectData's
// g_Model) and an optional colour tint (g_Color). Procedural fullscreen triangle, same
// technique as composite.glsl. See sprite2d.glsl for the binding contract.

layout(std140, binding = 1) uniform ObjectData {
  mat4 g_Model;
  vec4 g_Color;
  float g_Time;
  uint g_Flags;
  vec2 _objectPad0;
};

#ifdef VERTEX_SHADER
layout(location = 0) out vec2 v_UV;

void main() {
  v_UV = vec2(float((gl_VertexID << 1) & 2), float(gl_VertexID & 2));
  vec2 ndc = v_UV * vec2(2.0, -2.0) + vec2(-1.0, 1.0);
  gl_Position = g_Model * vec4(ndc, 0.0, 1.0);
}
#endif

#ifdef FRAGMENT_SHADER
layout(binding = 0) uniform sampler2D g_MainTex;

layout(location = 0) in vec2 v_UV;

layout(location = 0) out vec4 o_Color;

void main() { o_Color = texture(g_MainTex, v_UV) * g_Color; }
#endif
