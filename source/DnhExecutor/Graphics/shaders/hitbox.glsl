// hitbox.glsl - built-in shader for the hitbox debug display (StgIntersectionManager). One instanced quad per hit area, each a
// box with half extents, turned to an axis, plus a corner radius: a circle (no box), a rectangle (no radius), and a capsule or
// rounded rectangle in between. See sprite2d.glsl for the binding/location contract.
//
// Instance stream:
//   posEx   x, y = centre, w = radius
//   scaleEx x, y = half extents of the box, along and across the axis
//   angleEx x, y = the axis as {cos, sin}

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
layout(location = 0) in vec3 a_Position; // a corner of the square -1..1
layout(location = 1) in vec4 a_Color;
layout(location = 2) in vec2 a_UV;

layout(location = 4) in vec4 a_InstColor;
layout(location = 5) in vec4 a_InstPosEx;
layout(location = 6) in vec4 a_InstScaleEx;
layout(location = 7) in vec4 a_InstAngleEx;

layout(location = 0) out vec4 v_Color;
layout(location = 1) out vec2 v_Local; // in the box's own frame, pixels from its centre
layout(location = 2) flat out vec2 v_Half;
layout(location = 3) flat out float v_Radius;

void main() {
  vec2 halfExtent = a_InstScaleEx.xy;
  float radius = a_InstPosEx.w;
  vec2 axis = a_InstAngleEx.xy;

  vec2 local = a_Position.xy * (halfExtent + radius + 1.0); // a pixel to spare for the soft edge
  vec2 world = a_InstPosEx.xy + axis * local.x + vec2(-axis.y, axis.x) * local.y;

  gl_Position = g_ViewProjection * vec4(world, 0.0, 1.0);
  v_Color = a_InstColor * g_Color;
  v_Local = local;
  v_Half = halfExtent;
  v_Radius = radius;
}
#endif

#ifdef FRAGMENT_SHADER
layout(location = 0) in vec4 v_Color;
layout(location = 1) in vec2 v_Local;
layout(location = 2) flat in vec2 v_Half;
layout(location = 3) flat in float v_Radius;

layout(location = 0) out vec4 o_Color;

void main() {
  // signed distance to the edge: negative inside
  vec2 q = abs(v_Local) - v_Half;
  float distance = length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - v_Radius;
  float pixel = max(fwidth(distance), 1e-4);

  float coverage = clamp(0.5 - distance / pixel, 0.0, 1.0);
  float outline = clamp(distance / pixel + 1.5, 0.0, 1.0); // the outermost pixel is solid, the inside see-through
  o_Color = vec4(v_Color.rgb, v_Color.a * coverage * mix(0.35, 1.0, outline));
}
#endif
