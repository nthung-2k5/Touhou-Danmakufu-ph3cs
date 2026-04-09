#pragma once

namespace danmakufu {

class ShaderLibrary {
public:
  ShaderLibrary() = delete; // Static-only class

  static constexpr Str UBERSHADER = R"(
#version 330 core
DEFINES

const float PI = 3.14159265358979323846;
const float TAU = 6.28318530717958647692;
const float E = 2.71828182845904523536;

// ============================================================================
// ENGINE UNIFORMS (Shared across all stages)
// ============================================================================
layout(std140) uniform CameraData {
    mat4 g_mViewProj;
    mat4 g_mView;
    mat4 g_mProjection;
    vec3 g_vViewPos;
};

layout(std140) uniform FogData {
    vec4 g_vFogColor;
    float g_fFogStart;
    float g_fFogEnd;
    float g_fFogDensity;
    int g_iFogMode;  // 0: Off, 1: Linear, 2: Exp, 3: Exp2
};

layout(std140) uniform LightData {
    vec3 g_vLightDir;
    int g_iEnableLighting;  // 0: Off, 1: On
    vec4 g_vLightAmbient;
    vec4 g_vLightDiffuse;
    vec4 g_vLightSpecular;
};

layout(std140) uniform MaterialData {
    vec4 g_vMatAmbient;
    vec4 g_vMatDiffuse;
    vec4 g_vMatSpecular;
    float g_fMatShininess;
};

uniform mat4 g_mModel;
uniform vec4 g_vColor;
uniform float TIME;  // Updated by the engine every frame (in seconds)

// ============================================================================
// VERTEX SHADER
// ============================================================================
#ifdef VERTEX

// Standard Inputs
layout(location = 0) in vec3 in_position;
layout(location = 1) in vec4 in_diffuse;
layout(location = 2) in vec2 in_texCoord;

#if defined(IS_3D)
layout(location = 3) in vec3 in_normal;
#endif

// Instancing Inputs (Bullet data)
#ifdef IS_INSTANCED
layout(location = 4) in vec4 in_color;
layout(location = 5) in vec4 in_xyzpos_xsc;
layout(location = 6) in vec4 in_yzsc_xyang;
layout(location = 7) in vec4 in_zang_usdat;
#endif

// Varyings (Sent to Fragment Stage)
out vec4 var_diffuse;
out vec2 var_texCoord;
#ifdef IS_3D
out vec3 var_normal;
out vec3 var_fragPos;
out float var_viewZ;
#endif

// ----------------------------------------------------------------------------
// GODOT-STYLE VERTEX BUILT-INS
// ----------------------------------------------------------------------------
vec3 VERTEX;
vec3 NORMAL;
vec2 UV;
vec4 COLOR;

// User Script Injection Point
#ifdef HAS_USER_VERTEX
// The C++ engine replaces this macro with the user's "void vertex() { ... }"
USER_VERTEX_CODE
#endif

void main() {
    // 1. Initialize built-ins
    VERTEX = in_position;
    UV = in_texCoord;

#ifdef IS_INSTANCED
    COLOR = in_diffuse * in_color;
#else
    COLOR = in_diffuse * g_vColor;
#endif

#ifdef IS_3D
    NORMAL = in_normal;
#endif

// 2. Execute User Custom Shader Code
#ifdef HAS_USER_VERTEX
    vertex();
#endif

    // 3. Engine takes over to apply transformations
    var_texCoord = UV;
    var_diffuse = COLOR;

#ifdef IS_INSTANCED
#ifdef INTERSECT_VISUAL_A
    float t_scale = in_xyzpos_xsc.w;
    mat4 matInstance =
        mat4(vec4(t_scale, 0.0, 0.0, 0.0), vec4(0.0, t_scale, 0.0, 0.0),
             vec4(0.0, 0.0, 0.0, 0.0), vec4(in_xyzpos_xsc.xyz, 1.0));
#else
    vec3 t_scale = vec3(in_xyzpos_xsc.w, in_yzsc_xyang.xy);
    vec2 ax = vec2(sin(in_yzsc_xyang.z), cos(in_yzsc_xyang.z));
    vec2 ay = vec2(sin(in_yzsc_xyang.w), cos(in_yzsc_xyang.w));
    vec2 az = vec2(sin(in_zang_usdat.x), cos(in_zang_usdat.x));

    mat4 matInstance =
        mat4(vec4(t_scale.x * (ay.y * az.y - ax.x * ay.x * az.x),
                  t_scale.x * (-ax.y * az.x),
                  t_scale.x * (ay.x * az.y + ax.x * ay.y * az.x), 0.0),
             vec4(t_scale.y * (ay.y * az.x + ax.x * ay.x * az.y),
                  t_scale.y * (ax.y * az.y),
                  t_scale.y * (ay.x * az.x - ax.x * ay.y * az.y), 0.0),
             vec4(t_scale.z * (-ax.y * ay.x), t_scale.z * (ax.x),
                  t_scale.z * (ax.y * ay.y), 0.0),
#ifdef IS_3D
             vec4(0.0, 0.0, 0.0, 1.0)
#else
             vec4(in_xyzpos_xsc.xyz, 1.0)
#endif
        );
#endif

    vec4 localPos = matInstance * vec4(VERTEX, 1.0);
#if defined(IS_3D) && defined(USE_LIGHTING)
    var_normal = mat3(matInstance) * NORMAL;
#endif
#else
    vec4 localPos = vec4(VERTEX, 1.0);
#if defined(IS_3D) && defined(USE_LIGHTING)
    var_normal = mat3(g_mModel) * NORMAL;
#endif
#endif

// 4. Calculate Final Position (Screen/Clip Space)
#ifdef IS_3D
#ifdef IS_INSTANCED
    vec4 worldPos = g_mModel * localPos;
    worldPos.xyz +=
        in_xyzpos_xsc.xyz;  // Apply bullet translation in world space
#else
    vec4 worldPos = g_mModel * localPos;
#endif

    var_fragPos = worldPos.xyz;
    vec4 viewPos = g_mView * worldPos;
    var_viewZ = length(viewPos.xyz);
    gl_Position = g_mProjection * viewPos;
#else
#if defined(IS_INSTANCED) || defined(INTERSECT_VISUAL_B)
    gl_Position = g_mViewProj * localPos;
#else
    gl_Position = g_mViewProj * g_mModel * localPos;
#endif
#endif
}
#endif  // VERTEX

// ============================================================================
// FRAGMENT SHADER
// ============================================================================
#ifdef FRAGMENT

in vec4 var_diffuse;
in vec2 var_texCoord;
#ifdef IS_3D
in vec3 var_normal;
in vec3 var_fragPos;
in float var_viewZ;
#endif

uniform sampler2D samp0_;
uniform int g_iUseTexture;  // 0: Off, 1: On, 2: Invert

out vec4 FragColor;

// ----------------------------------------------------------------------------
// GODOT-STYLE FRAGMENT BUILT-INS
// ----------------------------------------------------------------------------
vec3 ALBEDO;
float ALPHA;
vec4 COLOR;
vec2 UV;
vec3 NORMAL;
vec3 VIEW;

// User Script Injection Point
#ifdef HAS_USER_FRAGMENT
// The C++ engine replaces this macro with the user's "void fragment() { ... }"
USER_FRAGMENT_CODE
#endif

void main() {
    // 1. Initialize Built-ins
    UV = var_texCoord;
    COLOR = var_diffuse;

#ifdef IS_3D
    NORMAL = normalize(var_normal);
    VIEW = normalize(g_vViewPos - var_fragPos);
#else
    NORMAL = vec3(0.0, 0.0, 1.0);
    VIEW = vec3(0.0, 0.0, 1.0);
#endif

    if (g_iUseTexture == 0) {
        ALBEDO = vec3(1.0);
        ALPHA = 1.0;
    }
    else {
        vec4 texColor = texture(samp0_, UV);
        if (g_iUseTexture == 2) {  // Invert
            texColor.rgb = 1.0 - texColor.rgb;
        }
        ALBEDO = texColor.rgb;
        ALPHA = texColor.a;
    }

    // Pre-multiply vertex diffuse color into ALBEDO/ALPHA
    ALBEDO *= COLOR.rgb;
    ALPHA *= COLOR.a;

// 2. Execute User Custom Shader Code
#ifdef HAS_USER_FRAGMENT
    fragment();
#endif
#ifdef IS_3D
    vec3 finalRGB = ALBEDO;
#else
    vec3 finalRGB = COLOR.rgb;
    ALPHA = COLOR.a;
#endif

#ifdef IS_3D
// 3. Engine Lighting (Blinn-Phong)
    if (g_iEnableLighting == 0) {
        finalRGB *= g_vLightAmbient.rgb * g_vMatAmbient.rgb;
    } else {
        vec3 lDir = normalize(-g_vLightDir);
        vec3 ambient = g_vLightAmbient.rgb * g_vMatAmbient.rgb;

        float diff = max(dot(NORMAL, lDir), 0.0);
        vec3 diffuse = g_vLightDiffuse.rgb * (diff * g_vMatDiffuse.rgb);

        vec3 halfwayDir = normalize(lDir + VIEW);
        float spec =
        pow(max(dot(NORMAL, halfwayDir), 0.0), max(g_fMatShininess, 1.0));
        vec3 specular = g_vLightSpecular.rgb * (spec * g_vMatSpecular.rgb);

        finalRGB = (ambient + diffuse) * ALBEDO + specular;
    }

// 4. Engine Fog
    if (g_iFogMode > 0) {
        float fogFactor = 0.0;
        if (g_iFogMode == 1) {  // Linear
            fogFactor = (g_fFogEnd - var_viewZ) / (g_fFogEnd - g_fFogStart);
        } else if (g_iFogMode == 2) {  // Exponential
            fogFactor = exp(-g_fFogDensity * var_viewZ);
        } else if (g_iFogMode == 3) {  // Exponential Squared
            fogFactor = exp(-pow(g_fFogDensity * var_viewZ, 2.0));
        }

        fogFactor = clamp(fogFactor, 0.0, 1.0);
        finalRGB = mix(g_vFogColor.rgb, finalRGB, fogFactor);
    }
#endif

    FragColor = vec4(finalRGB, ALPHA);
}
#endif  // FRAGMENT
)";

  static constexpr Str DEFINES_PLACEHOLDER = "DEFINES";

  static constexpr Str RENDER_2D_DEFINES;

  static constexpr Str RENDER_3D_DEFINES = "#define IS_3D";

  static constexpr Str INSTANCING_DEFINES = "#define IS_INSTANCED";

  static constexpr Str VISUAL_INTERSECTION_A_DEFINES = R"(
#define IS_INSTANCED
#define INTERSECT_VISUAL_A
)";

  static constexpr Str VISUAL_INTERSECTION_B_DEFINES = "#define INTERSECT_VISUAL_B";

  static constexpr Str USER_VERTEX_DEFINES = "#define HAS_USER_VERTEX";

  static constexpr Str USER_FRAGMENT_DEFINES = "#define HAS_USER_FRAGMENT";

  static constexpr Str VERTEX_SHADER_DEFINES = "#define VERTEX";

  static constexpr Str FRAGMENT_SHADER_DEFINES = "#define FRAGMENT";

  static constexpr Str USER_VERTEX_PLACEHOLDER = "USER_VERTEX_CODE";

  static constexpr Str USER_FRAGMENT_PLACEHOLDER = "USER_FRAGMENT_CODE";
};
} // namespace danmakufu