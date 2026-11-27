// display.glsl - final composite pass: blits the frame accumulator to the window through
// DisplaySettings::mDisplayMatrix (aspect correction/letterboxing is done by the viewport, so this
// is normally identity) and an optional colour tint (g_Color). Procedural fullscreen triangle,
// same technique as composite.glsl. See sprite2d.glsl for the binding contract.
//
// g_Flags carries the ScalingMode (Core/Types.hpp) the frame is scaled up with:
//   0 NEAREST, 1 BILINEAR, 3 INTEGER - one plain sample; the sampler bound by FrameRenderer
//                                      is point (0, 3) or linear (1)
//   2 BICUBIC                        - Catmull-Rom through nine bilinear taps
//   4 SHARP_BILINEAR                 - nearest at the whole multiple below the real scale, then linear
//   5 LANCZOS                        - Lanczos3 (6x6 texels)
//   6 PIXEL_ART                      - texels stay flat, blended only across an output-pixel-wide edge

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

const uint MODE_BICUBIC = 2u;
const uint MODE_SHARP_BILINEAR = 4u;
const uint MODE_LANCZOS = 5u;
const uint MODE_PIXEL_ART = 6u;

// Catmull-Rom filter, the nine-tap form that lets the hardware's bilinear fetch do four taps at a time.
// Exact at a 1:1 scale (every sample lands on a texel centre), so a window the size of the frame is untouched.
vec4 sampleBicubic(vec2 uv) {
  vec2 texSize = vec2(textureSize(g_MainTex, 0));
  vec2 samplePos = uv * texSize;
  vec2 texPos1 = floor(samplePos - 0.5) + 0.5;
  vec2 f = samplePos - texPos1;

  vec2 w0 = f * (-0.5 + f * (1.0 - 0.5 * f));
  vec2 w1 = 1.0 + f * f * (-2.5 + 1.5 * f);
  vec2 w2 = f * (0.5 + f * (2.0 - 1.5 * f));
  vec2 w3 = f * f * (-0.5 + 0.5 * f);

  vec2 w12 = w1 + w2;
  vec2 offset12 = w2 / w12;

  vec2 texPos0 = (texPos1 - 1.0) / texSize;
  vec2 texPos3 = (texPos1 + 2.0) / texSize;
  vec2 texPos12 = (texPos1 + offset12) / texSize;

  vec4 result = vec4(0.0);
  result += texture(g_MainTex, vec2(texPos0.x, texPos0.y)) * w0.x * w0.y;
  result += texture(g_MainTex, vec2(texPos12.x, texPos0.y)) * w12.x * w0.y;
  result += texture(g_MainTex, vec2(texPos3.x, texPos0.y)) * w3.x * w0.y;

  result += texture(g_MainTex, vec2(texPos0.x, texPos12.y)) * w0.x * w12.y;
  result += texture(g_MainTex, vec2(texPos12.x, texPos12.y)) * w12.x * w12.y;
  result += texture(g_MainTex, vec2(texPos3.x, texPos12.y)) * w3.x * w12.y;

  result += texture(g_MainTex, vec2(texPos0.x, texPos3.y)) * w0.x * w3.y;
  result += texture(g_MainTex, vec2(texPos12.x, texPos3.y)) * w12.x * w3.y;
  result += texture(g_MainTex, vec2(texPos3.x, texPos3.y)) * w3.x * w3.y;

  return clamp(result, 0.0, 1.0); // (the filter has negative lobes)
}

// Output pixels per texel on each axis, from the screen-space derivative (so any window size and any viewport work).
vec2 pixelsPerTexel(vec2 p) { return 1.0 / max(fwidth(p), vec2(1e-5)); }

// The classic "sharp bilinear": the picture is (in effect) first scaled to a whole multiple with nearest, then to the real size with
// linear. Each texel keeps a flat middle and the blend happens in a band 1/multiple of a texel wide. At a scale below 2 the multiple
// is 1, which is plain bilinear; the closer the scale is to a whole number from above, the crisper.
vec4 sampleSharpBilinear(vec2 uv) {
  vec2 texSize = vec2(textureSize(g_MainTex, 0));
  vec2 p = uv * texSize;
  vec2 prescale = max(floor(pixelsPerTexel(p)), vec2(1.0));
  vec2 range = 0.5 - 0.5 / prescale;
  vec2 fromCentre = fract(p) - 0.5;
  vec2 f = (fromCentre - clamp(fromCentre, -range, range)) * prescale + 0.5;
  return texture(g_MainTex, (floor(p) + f) / texSize);
}

// Pixel-art smoothing: a texel stays one flat colour and the blend between two texels is exactly one output pixel wide, whatever the
// scale. Edges come out one pixel sharp, with no stair-stepping at non-whole multiples. When the picture is shrunk it turns into
// plain bilinear.
vec4 samplePixelArt(vec2 uv) {
  vec2 texSize = vec2(textureSize(g_MainTex, 0));
  vec2 p = uv * texSize;
  vec2 box = clamp(fwidth(p), vec2(1e-5), vec2(1.0));
  vec2 tx = p - 0.5 * box;
  vec2 offset = smoothstep(1.0 - box, vec2(1.0), fract(tx));
  return texture(g_MainTex, (floor(tx) + 0.5 + offset) / texSize);
}

float lanczos3(float x) {
  x = abs(x);
  if (x < 1e-4) return 1.0;
  if (x >= 3.0) return 0.0;
  float px = 3.14159265 * x;
  return 3.0 * sin(px) * sin(px / 3.0) / (px * px);
}

// Lanczos3 over the 6x6 texels around the sample, fetched exactly (the sampler plays no part). The weights are normalised so the
// picture's overall brightness is exact, and the result is clamped (the filter has negative lobes).
vec4 sampleLanczos(vec2 uv) {
  ivec2 size = textureSize(g_MainTex, 0);
  vec2 p = uv * vec2(size) - 0.5;
  vec2 base = floor(p);
  vec2 f = p - base;

  float wx[6];
  float wy[6];
  float sumX = 0.0;
  float sumY = 0.0;
  for (int i = 0; i < 6; ++i) {
    float d = float(i - 2);
    wx[i] = lanczos3(d - f.x);
    wy[i] = lanczos3(d - f.y);
    sumX += wx[i];
    sumY += wy[i];
  }

  vec4 result = vec4(0.0);
  for (int j = 0; j < 6; ++j) {
    for (int i = 0; i < 6; ++i) {
      ivec2 texel = clamp(ivec2(base) + ivec2(i - 2, j - 2), ivec2(0), size - 1);
      result += texelFetch(g_MainTex, texel, 0) * (wx[i] * wy[j]);
    }
  }
  return clamp(result / (sumX * sumY), 0.0, 1.0);
}

void main() {
  vec4 color;
  if (g_Flags == MODE_BICUBIC) {
    color = sampleBicubic(v_UV);
  } else if (g_Flags == MODE_SHARP_BILINEAR) {
    color = sampleSharpBilinear(v_UV);
  } else if (g_Flags == MODE_LANCZOS) {
    color = sampleLanczos(v_UV);
  } else if (g_Flags == MODE_PIXEL_ART) {
    color = samplePixelArt(v_UV);
  } else {
    color = texture(g_MainTex, v_UV);
  }
  o_Color = color * g_Color;
}
#endif
