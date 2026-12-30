// instanced2d.glsl - built-in shader for hardware-instanced 2D particles (ObjParticleList2D).
// See sprite2d.glsl for the binding/location contract.
//
// InstanceData (graphics/Vertex.hpp) packs position/scale/angle as full vec3 + one spare
// float each (posEx.w/scaleEx.w/angleEx.w carry the script's SetInstanceUserData x/y/z), so the
// per-instance transform below is a plain TRS build.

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

// Per-instance stream (buffer slot 1)
layout(location = 4) in vec4 a_InstColor;
layout(location = 5) in vec4 a_InstPosEx;   // xyz = position, w = user data x
layout(location = 6) in vec4 a_InstScaleEx; // xyz = scale,    w = user data y
layout(location = 7) in vec4 a_InstAngleEx; // xyz = angle,    w = user data z

layout(location = 0) out vec4 v_Color;
layout(location = 1) out vec2 v_UV;

// Z (roll) first, then X, then Y, matching Transform::toMatrix() on the CPU. (mat3 constructors take columns.)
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
  vec3 scaled = a_Position * a_InstScaleEx.xyz;
  vec3 worldPos = rotation * scaled + a_InstPosEx.xyz;

  gl_Position = g_ViewProjection * vec4(worldPos, 1.0);
  v_Color = a_Color * a_InstColor * g_Color;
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

  if ((g_Flags & OBJECT_FLAG_HAS_TEXTURE) != 0u) {
    color *= texture(g_MainTex, v_UV);
  }

  // As in the 3D shaders, a fully transparent pixel is not drawn at all: the blend modes that do not look at alpha (multiply, add
  // RGB, shadow, inverse, none) would show the colour stored under it.
  if (color.a < 0.5 / 255.0) discard;

  if ((g_Flags & OBJECT_FLAG_INVERT_RGB) != 0u) {
    color.rgb = 1.0 - color.rgb;
  }

  o_Color = color;
}
#endif
