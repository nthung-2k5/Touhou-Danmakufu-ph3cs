// intersect_visual_a.glsl - built-in shader for the hitbox debug visualizer's instanced
// circles (StgIntersectionManager's per-shape scale+translate-only draw): a flattened,
// rotation-free instance transform using a single uniform scale. See sprite2d.glsl for the
// binding/location contract.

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
  vec2 _objectPad0;
};

#ifdef VERTEX_SHADER
layout(location = 0) in vec3 a_Position;
layout(location = 1) in vec4 a_Color;
layout(location = 2) in vec2 a_UV;

layout(location = 4) in vec4 a_InstColor;
layout(location = 5) in vec4 a_InstPosEx;   // xyz = position, w = user data x
layout(location = 6) in vec4 a_InstScaleEx; // x = uniform scale (y/z unused)
layout(location = 7) in vec4 a_InstAngleEx; // unused

layout(location = 0) out vec4 v_Color;
layout(location = 1) out vec2 v_UV;

void main() {
  vec3 worldPos = a_Position * a_InstScaleEx.x + a_InstPosEx.xyz;

  gl_Position = g_ViewProjection * vec4(worldPos, 1.0);
  v_Color = a_Color * a_InstColor * g_Color;
  v_UV = a_UV;
}
#endif

#ifdef FRAGMENT_SHADER
layout(location = 0) in vec4 v_Color;
layout(location = 1) in vec2 v_UV;

layout(location = 0) out vec4 o_Color;

void main() { o_Color = v_Color; }
#endif
