// composite.glsl - fullscreen pass used by FrameRenderer to composite a RenderLayer's
// offscreen target back into the frame accumulator when the layer has a script-attached
// effect shader. Procedural fullscreen triangle (no vertex buffer): gl_VertexID 0/1/2 cover
// the whole clip volume. See sprite2d.glsl for the binding contract.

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
  gl_Position = vec4(v_UV * vec2(2.0, -2.0) + vec2(-1.0, 1.0), 0.0, 1.0);
}
#endif

#ifdef FRAGMENT_SHADER
layout(binding = 0) uniform sampler2D g_MainTex;

layout(location = 0) in vec2 v_UV;

layout(location = 0) out vec4 o_Color;

void main() { o_Color = texture(g_MainTex, v_UV) * g_Color; }
#endif
