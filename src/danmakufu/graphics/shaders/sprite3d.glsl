// sprite3d.glsl - built-in shader for 3D primitives (ObjPrim3D, Sprite3D, Mesh, Trajectory3D).
// See sprite2d.glsl for the binding/location contract this and every other shader follows.
// Blinn-Phong lighting and linear/exp/exp2 fog.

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

layout(std140, binding = 2) uniform FogData {
  vec4 g_FogColor;
  float g_FogStart;
  float g_FogEnd;
  float g_FogDensity;
  int g_FogMode; // 0: none, 1: linear, 2: exponential, 3: exponential squared
};

layout(std140, binding = 3) uniform LightData {
  vec3 g_LightDirection;
  int g_LightEnable;
  vec4 g_LightAmbient;
  vec4 g_LightDiffuse;
  vec4 g_LightSpecular;
};

#define OBJECT_FLAG_HAS_TEXTURE 1u
#define OBJECT_FLAG_INVERT_RGB 2u

#ifdef VERTEX_SHADER
layout(location = 0) in vec3 a_Position;
layout(location = 1) in vec4 a_Color;
layout(location = 2) in vec2 a_UV;
layout(location = 3) in vec3 a_Normal;

layout(location = 0) out vec4 v_Color;
layout(location = 1) out vec2 v_UV;
layout(location = 2) out vec3 v_Normal;
layout(location = 3) out vec3 v_WorldPos;
layout(location = 4) out float v_ViewDist;

void main() {
  vec4 worldPos = g_Model * vec4(a_Position, 1.0);
  vec4 viewPos = g_View * worldPos;

  gl_Position = g_Projection * viewPos;
  v_Color = a_Color * g_Color;
  v_UV = a_UV;
  v_Normal = normalize(mat3(g_Model) * a_Normal);
  v_WorldPos = worldPos.xyz;
  v_ViewDist = abs(viewPos.z); // depth along the view axis, as Direct3D fog measures it (not the distance to the eye)
}
#endif

#ifdef FRAGMENT_SHADER
layout(binding = 0) uniform sampler2D g_MainTex;

layout(location = 0) in vec4 v_Color;
layout(location = 1) in vec2 v_UV;
layout(location = 2) in vec3 v_Normal;
layout(location = 3) in vec3 v_WorldPos;
layout(location = 4) in float v_ViewDist;

layout(location = 0) out vec4 o_Color;

void main() {
  vec4 albedo = v_Color;

  if ((g_Flags & OBJECT_FLAG_HAS_TEXTURE) != 0u) {
    albedo *= texture(g_MainTex, v_UV);
  }

  if ((g_Flags & OBJECT_FLAG_INVERT_RGB) != 0u) {
    albedo.rgb = 1.0 - albedo.rgb;
  }

  // Danmakufu's alpha test (D3DCMP_GREATER against 0): a fully transparent pixel is not drawn at all, so it cannot write depth
  // and hide what lies behind it (the model of a ridge whose picture is mostly transparent, say).
  if (albedo.a < 0.5 / 255.0) discard;

  vec3 normal = normalize(v_Normal);
  vec3 viewDir = normalize(g_ViewPosition - v_WorldPos);

  vec3 lit;
  if (g_LightEnable == 0) {
    lit = albedo.rgb; // lighting off: the colour as it is (Direct3D), not dimmed by the ambient light
  } else {
    vec3 lightDir = normalize(-g_LightDirection);
    vec3 ambient = g_LightAmbient.rgb;

    float diffuseTerm = max(dot(normal, lightDir), 0.0);
    vec3 diffuse = g_LightDiffuse.rgb * diffuseTerm;

    vec3 halfway = normalize(lightDir + viewDir);
    float specTerm = pow(max(dot(normal, halfway), 0.0), 32.0);
    vec3 specular = g_LightSpecular.rgb * specTerm;

    lit = (ambient + diffuse) * albedo.rgb + specular;
  }

  if (g_FogMode > 0) {
    float fogFactor = 1.0;
    if (g_FogMode == 1) { // Linear
      fogFactor = (g_FogEnd - v_ViewDist) / max(g_FogEnd - g_FogStart, 0.0001);
    } else if (g_FogMode == 2) { // Exponential
      fogFactor = exp(-g_FogDensity * v_ViewDist);
    } else if (g_FogMode == 3) { // Exponential squared
      fogFactor = exp(-pow(g_FogDensity * v_ViewDist, 2.0));
    }
    fogFactor = clamp(fogFactor, 0.0, 1.0);
    lit = mix(g_FogColor.rgb, lit, fogFactor);
  }

  o_Color = vec4(lit, albedo.a);
}
#endif
