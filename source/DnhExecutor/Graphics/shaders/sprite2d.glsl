// sprite2d.glsl - built-in shader for 2D primitives (ObjPrim2D, Sprite2D, SpriteList2D, Text).
//
// Shader file contract (every Program, built-in or user-authored, follows it):
//   * One GLSL 4.60 core source. The engine compiles it twice, prepending "#version 460 core"
//     plus "#define VERTEX_SHADER" or "#define FRAGMENT_SHADER" - wrap stage code in #ifdef.
//   * std140 uniform blocks, bound by the engine for every draw:
//       binding 0 CameraData   binding 1 ObjectData
//       binding 2 FogData      binding 3 LightData        (3D shaders only)
//   * Texture unit 0 = the object's main texture (layout(binding = 0) uniform sampler2D).
//   * Vertex inputs: location 0 position (vec3), 1 color (vec4, normalized), 2 uv (vec2),
//     3 normal (vec3, 3D vertex formats only). Instanced shaders add a second stream:
//     4 instance color, 5 posEx (xyz position, w user x), 6 scaleEx (xyz scale, w user y),
//     7 angleEx (xyz euler angles, w user z).
//   * Matrices are column-major (glm): `g_ViewProjection * g_Model * vec4(position, 1.0)`.
//   * UVs: v = 0 is the top edge of the image.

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
