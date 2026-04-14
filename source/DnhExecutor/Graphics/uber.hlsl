// ============================================================================
// ENGINE SYSTEM HEADER
// ============================================================================
// {INJECT_FEATURE_DEFINES}
// (Engine injects: #define IS_3D, #define USE_LIGHTING, #define FOG_MODE_LINEAR, etc.)

cbuffer BuiltInUniforms : register(b0) {
    float4x4 ViewProjectionMatrix;
    float4x4 ModelMatrix;
    float3   CameraPosition;
    float    Time;

#ifdef IS_3D
    float3   DirectionalLightDir;
    float4   DirectionalLightColor;
    float4   FogColor;
    float    FogStart;
    float    FogEnd;
    float    FogDensity;
#endif
};

// ============================================================================
// USER UNIFORMS INJECTION
// ============================================================================
/* INJECT_USER_UNIFORMS */

// ============================================================================
// PIPELINE STRUCTURES
// ============================================================================
struct AppData {
    float3 vertex : POSITION;
    float2 uv     : TEXCOORD0;
    float4 color  : COLOR0;

#ifdef IS_3D
    float3 normal : NORMAL;
#endif

#ifdef USE_INSTANCING
    float4x4 instance_matrix : INSTANCE_MATRIX;
#endif
};

struct v2f {
    float4 position : SV_POSITION;
    float2 uv       : TEXCOORD0;
    float4 color    : COLOR0;

#ifdef IS_3D
    float3 normal   : NORMAL;
    float3 view_dir : TEXCOORD1;
#endif

#ifdef USE_FOG
    float view_dist : TEXCOORD2;
#endif

    // ========================================================================
    // USER VARYINGS INJECTION
    // ========================================================================
    /* INJECT_USER_VARYINGS */
};

// ============================================================================
// CONTEXT STRUCTURES
// ============================================================================
struct VertexContext {
    float3 VERTEX;
    float2 UV;
    float4 COLOR;
#ifdef IS_3D
    float3 NORMAL;
#endif
};

struct FragmentContext {
    float2 UV;
    float4 COLOR;

#ifdef IS_3D
    float3 ALBEDO;
    float  ALPHA;
    float  METALLIC;
    float  ROUGHNESS;
    float3 EMISSION;
    float3 NORMAL;
#endif
};

// Even if not used, declaring them is fine. The compiler optimizes them out if unused.
Texture2D Engine_MainTex : register(t0);
SamplerState Engine_sampler_MainTex : register(s0);

// ============================================================================
// USER LOGIC (OR DEFAULT FALLBACK)
// ============================================================================

/* USER_CODE_START */

// Default Vertex Implementation
void vertex(inout VertexContext v, inout v2f varyings) {
    /* INJECT_VERTEX_BODY */
    // By default, do nothing. Primitives and meshes render at their local positions.
}

// Default Fragment Implementation
void fragment(inout FragmentContext f, in v2f varyings) {

#ifdef HAS_MAIN_TEXTURE
    // Scenario A: Textured Mesh
    float4 tex_color = Engine_MainTex.Sample(Engine_sampler_MainTex, f.UV);

    #ifdef IS_3D
        f.ALBEDO = tex_color.rgb * Engine_BaseColor.rgb * f.COLOR.rgb;
        f.ALPHA  = tex_color.a * Engine_BaseColor.a * f.COLOR.a;
    #else
        f.COLOR  = tex_color * Engine_BaseColor * f.COLOR;
    #endif

#else
    // Scenario B: Untextured (e.g., Engine drawing raw primitives/lines/polygons)
    #ifdef IS_3D
        f.ALBEDO = Engine_BaseColor.rgb * f.COLOR.rgb; // f.COLOR handles vertex colors
        f.ALPHA  = Engine_BaseColor.a * f.COLOR.a;
    #else
        f.COLOR  = Engine_BaseColor * f.COLOR;
    #endif

#endif

    // Default Material Properties (3D)
#ifdef IS_3D
    f.METALLIC  = 0.0;
    f.ROUGHNESS = 1.0;
    f.EMISSION  = float3(0.0, 0.0, 0.0);
#endif
}

// ============================================================================
// ENGINE ENTRY POINTS
// ============================================================================
v2f VSMain(AppData input) {
    v2f output = (v2f)0;

    VertexContext v;
    v.VERTEX = input.vertex;
    v.UV     = input.uv;
    v.COLOR  = input.color;
#ifdef IS_3D
    v.NORMAL = input.normal;
#endif

    // Call user-injected code
    vertex(v, output);

    float4x4 final_model = ModelMatrix;
#ifdef USE_INSTANCING
    final_model = mul(final_model, input.instance_matrix);
#endif

    float4 world_pos = mul(final_model, float4(v.VERTEX, 1.0));

    output.position = mul(ViewProjectionMatrix, world_pos);
    output.uv       = v.UV;
    output.color    = v.COLOR;

#ifdef IS_3D
    float3x3 normal_matrix = (float3x3)final_model;
    output.normal   = normalize(mul(normal_matrix, v.NORMAL));

    float3 to_camera = CameraPosition - world_pos.xyz;
    output.view_dir = normalize(to_camera);

    #ifdef USE_FOG
        output.view_dist = length(to_camera);
    #endif
#endif

    return output;
}

float4 PSMain(v2f input) : SV_Target {
    FragmentContext f;
    f.UV    = input.uv;
    f.COLOR = input.color;

#ifdef IS_3D
    f.ALBEDO    = float3(1.0, 1.0, 1.0);
    f.ALPHA     = 1.0;
    f.METALLIC  = 0.0;
    f.ROUGHNESS = 1.0;
    f.EMISSION  = float3(0.0, 0.0, 0.0);
    f.NORMAL    = normalize(input.normal);
#endif

    // Call user-injected code
    fragment(f, input);

    float4 final_color = float4(0.0, 0.0, 0.0, 1.0);

#ifdef IS_3D
    final_color.a = f.ALPHA;

    #ifdef USE_LIGHTING
        float3 N = normalize(f.NORMAL);
        float3 L = normalize(DirectionalLightDir);
        float3 V = normalize(input.view_dir);
        float3 H = normalize(L + V);

        float NdotL = max(dot(N, L), 0.0);
        float NdotH = max(dot(N, H), 0.0);

        float shininess = exp2((1.0 - f.ROUGHNESS) * 10.0 + 1.0);
        float spec_intensity = pow(NdotH, shininess) * NdotL;

        float3 dielectric_spec = float3(0.04, 0.04, 0.04);
        float3 specular_color = lerp(dielectric_spec, f.ALBEDO, f.METALLIC);

        float3 diffuse_light = DirectionalLightColor.rgb * NdotL;
        float3 specular_light = DirectionalLightColor.rgb * specular_color * spec_intensity;

        final_color.rgb = (f.ALBEDO * diffuse_light) + specular_light + f.EMISSION;
    #else
        final_color.rgb = f.ALBEDO + f.EMISSION;
    #endif

    #ifdef USE_FOG
        float fog_blend = 0.0;
        #if defined(FOG_MODE_LINEAR)
            fog_blend = saturate((input.view_dist - FogStart) / (FogEnd - FogStart));
        #elif defined(FOG_MODE_EXP)
            fog_blend = 1.0 - exp(-input.view_dist * FogDensity);
        #elif defined(FOG_MODE_EXP2)
            float d_times_density = input.view_dist * FogDensity;
            fog_blend = 1.0 - exp(-(d_times_density * d_times_density));
        #endif
        final_color.rgb = lerp(final_color.rgb, FogColor.rgb, fog_blend);
    #endif

#else
    final_color = f.COLOR;
#endif

    return final_color;
}