// SamplePS03.glsl - a pixel shader: a wavering distortion around a point, red towards the middle (the original sample's SamplePS03_HLSL.txt).
// The sprite this is used on shows a texture the size of the screen with the matching source rectangle, so the texture coordinate times the
// size of the screen is the position on the screen in pixels (the original's VPOS).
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

uniform float frame_;      // frames so far
uniform float enemyX_;     // the middle of the effect, in screen pixels
uniform float enemyY_;
uniform float waveRadius_; // its radius

const vec2 SCREEN = vec2(640.0, 480.0);

layout(location = 0) in vec4 v_Color;
layout(location = 1) in vec2 v_UV;

layout(location = 0) out vec4 o_Color;

void main() {
  vec2 vPos = v_UV * SCREEN;
  vec2 fromCenter = vPos - vec2(enemyX_, enemyY_);
  float dist = max(length(fromCenter), 0.0001);
  vec2 direction = fromCenter / dist;

  // the angle the wave is made from
  float angle = radians(fromCenter.x + fromCenter.y + frame_);

  // the radius of the wave at this pixel: up to a sixteenth of the radius smaller
  float radius = waveRadius_ + waveRadius_ / 16.0 * (-1.0 + sin(angle));

  // the further from the middle, the weaker
  float powerRatio = max((radius - dist) / radius, 0.0);

  // where the colour is taken from
  float bias = radius * powerRatio;
  vec2 uv = v_UV - direction * bias / SCREEN;

  vec4 color = texture(g_MainTex, uv) * v_Color;

  // towards the red
  if (powerRatio > 0.0) color.gb *= 1.0 - powerRatio;

  o_Color = color;
}
#endif
