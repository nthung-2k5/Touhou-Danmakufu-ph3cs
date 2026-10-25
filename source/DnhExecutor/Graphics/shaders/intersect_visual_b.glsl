// intersect_visual_b.glsl - built-in shader for the hitbox debug visualizer's non-instanced
// shapes (lines/polygons already expressed in world space by the caller). Skips the object
// model matrix entirely and projects vertex positions directly. See sprite2d.glsl for the
// binding/location contract.

layout(std140, binding = 0) uniform CameraData {
  mat4 g_ViewProjection;
  mat4 g_View;
  mat4 g_Projection;
  vec3 g_ViewPosition;
  float _cameraPad0;
};

layout(std140, binding = 1) uniform ObjectData {
  mat4 g_Model; // unused - intentionally not applied, see file comment above
  vec4 g_Color;
  float g_Time;
  uint g_Flags;
  vec2 _objectPad0;
};

#ifdef VERTEX_SHADER
layout(location = 0) in vec3 a_Position;
layout(location = 1) in vec4 a_Color;
layout(location = 2) in vec2 a_UV;

layout(location = 0) out vec4 v_Color;
layout(location = 1) out vec2 v_UV;

void main() {
  gl_Position = g_ViewProjection * vec4(a_Position, 1.0);
  v_Color = a_Color * g_Color;
  v_UV = a_UV;
}
#endif

#ifdef FRAGMENT_SHADER
layout(location = 0) in vec4 v_Color;
layout(location = 1) in vec2 v_UV;

layout(location = 0) out vec4 o_Color;

void main() { o_Color = v_Color; }
#endif
