// SampleVS02.glsl - a vertex shader: a ring of triangles around the boss that bulges and waves what is drawn under it (the picture of the
// background, drawn into a texture by the script), tinted towards `waveColor_` at the middle. The original sample's SampleVS02_HLSL.txt.
//
// The script gives the ring's mesh as plain points on a circle of radius `waveRadius_.y`; the shader shrinks it to `waveRadius_.x` and
// pushes the points about. `enemyPos_` is the boss in screen pixels, `framePos_` where the playfield starts on the screen (the world layer
// is drawn from there), and the texture is the size of the screen.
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

const vec2 SCREEN_SPACE = vec2(640.0, 480.0);
// the part of the texture that is the playfield (a little inside, so the edge is not sampled)
const vec2 RENDER_MIN = vec2(32.5, 16.5) / SCREEN_SPACE;
const vec2 RENDER_MAX = vec2(415.5, 463.5) / SCREEN_SPACE;

uniform float frame_;
uniform vec2 waveRadius_; // (the radius now, the radius of the mesh)
uniform float waveSine_;
uniform vec2 enemyPos_;
uniform vec2 framePos_;
uniform vec3 waveColor_;

#ifdef VERTEX_SHADER
layout(location = 0) in vec3 a_Position;
layout(location = 1) in vec4 a_Color;
layout(location = 2) in vec2 a_UV;

layout(location = 0) out vec4 v_Color;
layout(location = 1) out vec2 v_UV;
layout(location = 2) out float v_Blend;

void main() {
  float mulScale = waveRadius_.x / waveRadius_.y;
  vec2 posVertex = a_Position.xy * mulScale;

  float dist = max(length(posVertex), 0.0001);
  v_Blend = clamp((waveRadius_.x - dist) / max(waveRadius_.x, 0.0001), 0.0, 1.0);

  vec2 cosSin = posVertex / dist;
  vec2 distortPos = cosSin * waveRadius_.x * min(v_Blend, 0.22) * 0.5 * waveSine_;
  distortPos += cosSin * v_Blend * 16.0;

  v_UV = a_UV * mulScale + enemyPos_ / SCREEN_SPACE;
  vec2 onScreen = posVertex + enemyPos_ + distortPos;
  gl_Position = g_ViewProjection * vec4(onScreen - framePos_, a_Position.z, 1.0);
  v_Color = a_Color * g_Color;
}
#endif

#ifdef FRAGMENT_SHADER
layout(binding = 0) uniform sampler2D g_MainTex;

layout(location = 0) in vec4 v_Color;
layout(location = 1) in vec2 v_UV;
layout(location = 2) in float v_Blend;

layout(location = 0) out vec4 o_Color;

void main() {
  vec2 uv = clamp(v_UV, RENDER_MIN, RENDER_MAX);
  vec3 rgb = texture(g_MainTex, uv).rgb;
  rgb -= (1.0 - waveColor_) * v_Blend;
  o_Color = vec4(rgb, 1.0) * v_Color;
}
#endif
