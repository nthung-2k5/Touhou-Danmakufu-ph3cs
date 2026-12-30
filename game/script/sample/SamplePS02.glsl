// SamplePS02.glsl - a pixel shader with a second texture: the mask. The picture's alpha becomes the brightness of the mask image at the
// same place on the screen (the original sample's SamplePS02_HLSL.txt). The sprite this is used on shows a texture the size of the screen
// whose source rectangle is the same rectangle of it, so the texture coordinate IS the screen position as a fraction of the screen.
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
uniform sampler2D textureMask_; // set by the script (Shader:setTexture): texture unit 1

layout(location = 0) in vec4 v_Color;
layout(location = 1) in vec2 v_UV;

layout(location = 0) out vec4 o_Color;

void main() {
  vec4 color = v_Color;
  if ((g_Flags & OBJECT_FLAG_HAS_TEXTURE) != 0u) color *= texture(g_MainTex, v_UV);

  if (color.a > 0.0) {
    vec4 mask = texture(textureMask_, v_UV);
    color.a = (mask.r + mask.g + mask.b) * 0.3333 * color.a;
  }

  o_Color = color;
}
#endif
