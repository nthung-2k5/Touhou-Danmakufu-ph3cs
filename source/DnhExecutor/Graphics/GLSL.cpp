#include "GLSL.hpp"
#include "Graphics.hpp"

namespace danmakufu {
const String ShaderSource::header = R"(
const float PI = 3.14159265358979323846;
const float TAU = 6.28318530717958647692;
const float E = 2.71828182845904523536;
)";

const Pair<String, String> Render2DFragmentShader = {
  R"(
struct FragmentData { vec4 albedo; vec2 texCoord; };

uniform sampler2D samp0_;
in vec4 v_color; in vec2 v_texCoord;
out vec4 FragColor;
)",
  R"(
void main() {
  FragmentData fd = FragmentData(v_color, v_texCoord);

  if (textureMode > 0) {
    vec4 texColor = texture(samp0_, fd.texCoord);
    if (textureMode == 2) texColor.rgb = 1.0 - texColor.rgb;
    fd.albedo *= texColor;
  }

  fragment(fd);
  FragColor = fd.albedo;
}
)",
};

const Pair<String, String> Render3DFragmentShader = {
  R"(
struct FragmentData { vec4 albedo; vec3 normal; vec3 viewDir; vec4 emission; float roughness; float metallic; };

uniform sampler2D samp0_;
in vec4 v_color; in vec2 v_texCoord; in vec3 v_normal; in vec3 v_worldPos; in float v_viewDepth;
out vec4 FragColor;
)",
  R"(
void main() {
  FragmentData fd = FragmentData(v_color, normalize(v_normal), normalize(cameraPos - v_worldPos), vec4(0.0), 0.5, 0.0);

  if (textureMode > 0) {
    vec4 texColor = texture(samp0_, v_texCoord);
    if (textureMode == 2) texColor.rgb = 1.0 - texColor.rgb;
    fd.albedo *= texColor;
  }

  fragment(fd);
  vec4 finalColor = fd.albedo;

  // BLINN-PHONG LIGHTING
  if (useLighting == 1) {
    vec3 ambient = vec3(0.15) * finalColor.rgb;

    // Note: Assuming lightDir points FROM the light. -lightDir points TO the light.
    float diff = max(dot(fd.normal, -lightDir), 0.0);
    vec3 diffuse = diff * lightColor.rgb * finalColor.rgb;

    vec3 halfwayDir = normalize(-lightDir + fd.viewDir);
    float shininess = mix(1.0, 128.0, 1.0 - fd.roughness);
    float spec = pow(max(dot(fd.normal, halfwayDir), 0.0), shininess);
    vec3 specular = lightColor.rgb * spec * (1.0 - fd.roughness);

    finalColor.rgb = ambient + diffuse + specular;
  }

  finalColor += fd.emission;

  // FOG MATH
  if (useFog == 1) {
    float f = 1.0;
    if (fogMode == 0) { // Linear
      f = (fogDist.y - v_viewDepth) / (fogDist.y - fogDist.x);
    } else if (fogMode == 1) { // Exp
      f = exp(-fogDensity * v_viewDepth);
    } else if (fogMode == 2) { // Exp2
      f = exp(-pow(fogDensity * v_viewDepth, 2.0));
    }
    f = clamp(f, 0.0, 1.0);
    finalColor.rgb = mix(fogColor.rgb, finalColor.rgb, f);
  }

  FragColor = finalColor;
}
)",
};

const ShaderTemplate ShaderSource::render2D = {
  .header = R"(
layout(std140) uniform EngineData {
  mat4 matWorld;
  mat4 matViewProj;
  vec4 globalColor;
  float TIME;
  int textureMode; // 0=None, 1=Normal, 2=Invert
  vec2 pad0;       // std140 padding
};
)",
  .vertexShader =
    {
      R"(
struct VertexData { vec3 position; vec4 color; vec2 texCoord; };

layout(location = 0) in vec4 a_position;
layout(location = 1) in vec4 a_color;
layout(location = 2) in vec2 a_texCoord;

out vec4 v_color; out vec2 v_texCoord;
)",
      R"(
void main() {
  VertexData vd = VertexData(a_position, a_color, a_texCoord);
  vertex(vd);

  vec4 worldPos = matWorld * vec4(vd.position, 1.0);
  gl_Position = matViewProj * worldPos;
  gl_Position.z = 1.0;

  v_color = vd.color * globalColor;
  v_texCoord = vd.texCoord;
}
)",
    },
  .fragmentShader = Render2DFragmentShader,
};

const ShaderTemplate ShaderSource::render3D = {
  .header = R"(
layout(std140) uniform EngineData {
  mat4 matTransform[30];
  mat4 matView;
  mat4 matProjection;
  vec4 lightColor;
  vec4 fogColor;

  vec3 lightDir;
  float TIME;

  vec3 cameraPos;
  float fogDensity;

  vec2 fogDist;
  int fogMode; // 0=Linear, 1=Exp, 2=Exp2
  int useFog;

  int countMatrixTransform;
  int textureMode;
  int useLighting;
  int pad0;
};
)",
  .vertexShader =
    {
      R"(
struct VertexData { vec3 position; vec3 normal; vec4 color; vec2 texCoord; };

layout(location = 0) in vec3 a_position;
layout(location = 1) in vec3 a_normal;
layout(location = 2) in vec4 a_color;
layout(location = 3) in vec2 a_texCoord;

out vec4 v_color; out vec2 v_texCoord; out vec3 v_normal; out vec3 v_worldPos; out float v_viewDepth;
)",
      R"(
void main() {
  VertexData vd = VertexData(a_position, a_normal, a_color, a_texCoord);
  vertex(vd);

  vec4 worldPos = vec4(vd.position, 1.0);
  mat3 normalMat = mat3(1.0);

  for (int i = 0; i < countMatrixTransform; i++) {
    worldPos = matTransform[i] * worldPos;
    normalMat = mat3(matTransform[i]) * normalMat;
  }

  vec4 viewPos = matView * worldPos;
  gl_Position = matProjection * viewPos;

  v_viewDepth = abs(viewPos.z);
  v_worldPos = worldPos.xyz;
  v_normal = normalize(normalMat * vd.normal);
  v_color = vd.color;
  v_texCoord = vd.texCoord;
})",
    },
  .fragmentShader = Render3DFragmentShader,
};

const ShaderTemplate ShaderSource::instancingRender2D = {
  .header = R"(
layout(std140) uniform EngineData {
    mat4 matWorldViewProj;
    float TIME;
    int textureMode; // 0=None, 1=Normal, 2=Invert
    vec2 pad0;
};
)",
  .vertexShader =
    {
      R"(
struct VertexData { vec3 position; vec4 color; vec2 texCoord; mat4 instanceMat; };

layout(location = 0) in vec3 a_position; layout(location = 1) in vec4 a_color; layout(location = 2) in vec2 a_texCoord;
layout(location = 4) in vec4 a_i_color; layout(location = 5) in vec4 a_i_pos_ex_x;
layout(location = 6) in vec4 a_i_sc_ex_y; layout(location = 7) in vec4 a_i_ang_ex_z;

out vec4 v_color; out vec2 v_texCoord;
)",
      R"(
void main() {
  vec3 scale = a_i_sc_ex_y.xyz;
  vec2 ax = vec2(sin(a_i_ang_ex_z.x), cos(a_i_ang_ex_z.x));
  vec2 ay = vec2(sin(a_i_ang_ex_z.y), cos(a_i_ang_ex_z.y));
  vec2 az = vec2(sin(a_i_ang_ex_z.z), cos(a_i_ang_ex_z.z));

  mat4 instMat = mat4(
    vec4(scale.x * (ay.y * az.y - ax.x * ay.x * az.x), scale.y * (ay.y * az.x + ax.x * ay.x * az.y), scale.z * (-ax.y * ay.x), 0),
    vec4(scale.x * (-ax.y * az.x), scale.y * (ax.y * az.y), scale.z * ax.x, 0),
    vec4(scale.x * (ay.x * az.y + ax.x * ay.y * az.x), scale.y * (ay.x * az.x - ax.x * ay.y * az.y), scale.z * (ax.y * ay.y), 0),
    vec4(a_i_pos_ex_x.xyz, 1)
  );

  VertexData vd = VertexData(a_position, a_color * a_i_color, a_texCoord, instMat);
  vertex(vd);

  gl_Position = matWorldViewProj * (vd.instanceMat * vec4(vd.position, 1.0));
  gl_Position.z = 1.0;
  v_color = vd.color; v_texCoord = vd.texCoord;
}
)"},
  .fragmentShader = Render2DFragmentShader,
};

const ShaderTemplate ShaderSource::instancingRender3D = {
  .header = R"(
layout(std140) uniform EngineData {
    mat4 matCamera;
    mat4 matView;
    mat4 matProjection;
    vec4 lightColor;
    vec4 fogColor;

    vec3 lightDir;
    float TIME;

    vec3 cameraPos;
    float fogDensity;

    vec2 fogDist;
    int fogMode;
    int useFog;

    int textureMode;
    int useLighting;
    vec2 pad0;
};
)",
  .vertexShader =
    {
      R"(
struct VertexData { vec3 position; vec3 normal; vec4 color; vec2 texCoord; mat4 instanceMat; vec3 translation; };

layout(location = 0) in vec3 a_position; layout(location = 1) in vec3 a_normal; layout(location = 2) in vec4 a_color; layout(location = 3) in vec2 a_texCoord;
layout(location = 4) in vec4 a_i_color; layout(location = 5) in vec4 a_i_pos_ex_x;
layout(location = 6) in vec4 a_i_sc_ex_y; layout(location = 7) in vec4 a_i_ang_ex_z;

out vec4 v_color; out vec2 v_texCoord; out vec3 v_normal; out vec3 v_worldPos; out float v_viewDepth;
)",
      R"(
void main() {
  vec3 scale = a_i_sc_ex_y.xyz;
  vec2 ax = vec2(sin(a_i_ang_ex_z.x), cos(a_i_ang_ex_z.x));
  vec2 ay = vec2(sin(a_i_ang_ex_z.y), cos(a_i_ang_ex_z.y));
  vec2 az = vec2(sin(a_i_ang_ex_z.z), cos(a_i_ang_ex_z.z));

  mat4 instMat = mat4(
    vec4(scale.x * (ay.y * az.y - ax.x * ay.x * az.x), scale.y * (ay.y * az.x + ax.x * ay.x * az.y), scale.z * (-ax.y * ay.x), 0),
    vec4(scale.x * (-ax.y * az.x), scale.y * (ax.y * az.y), scale.z * ax.x, 0),
    vec4(scale.x * (ay.x * az.y + ax.x * ay.y * az.x), scale.y * (ay.x * az.x - ax.x * ay.y * az.y), scale.z * (ax.y * ay.y), 0),
    vec4(0, 0, 0, 1)
  );

  VertexData vd = VertexData(a_position, a_normal, a_color * a_i_color, a_texCoord, instMat, a_i_pos_ex_x.xyz);
  vertex(vd);

  vec4 worldPos = matCamera * (vd.instanceMat * vec4(vd.position, 1.0));
  worldPos.xyz += vd.translation;

  vec4 viewPos = matView * worldPos;
  gl_Position = matProjection * viewPos;

  mat3 normalMat = mat3(matCamera) * mat3(vd.instanceMat);

  v_viewDepth = abs(viewPos.z);
  v_worldPos = worldPos.xyz;
  v_normal = normalize(normalMat * vd.normal);
  v_color = vd.color;
  v_texCoord = vd.texCoord;
}
)",
    },
  .fragmentShader = Render3DFragmentShader,
};

const ShaderTemplate ShaderSource::visualIntersection1 = {
  .header = R"(
layout(std140) uniform EngineData {
  mat4 matWorldViewProj;
  float TIME;
  vec3 pad0;
};
)",
  .vertexShader =
    {
      R"(
struct VertexData { vec3 position; vec4 color; };

layout(location = 0) in vec3 a_position; layout(location = 1) in vec4 a_color;
layout(location = 4) in vec4 a_i_color; layout(location = 5) in vec4 a_i_pos_ex_x;

out vec4 v_color;
)",
      R"(
void main() {
  float t_scale = a_i_pos_ex_x.w;
  mat4 instMat = mat4(vec4(t_scale,0,0,0), vec4(0,t_scale,0,0), vec4(0,0,0,0), vec4(a_i_pos_ex_x.xyz, 1));

  VertexData vd = VertexData(a_position, a_color * a_i_color);
  vertex(vd);

  gl_Position = matWorldViewProj * (instMat * vec4(vd.position, 1.0));
  gl_Position.z = 1.0;
  v_color = vd.color;
}
)",
    },
  .fragmentShader = {
      R"(
struct FragmentData { vec4 albedo; };

in vec4 v_color; out vec4 FragColor;
)",
      R"(
void main() {
  FragmentData fd = FragmentData(v_color);
  fragment(fd);
  FragColor = fd.albedo;
}
)",
    },
};

const ShaderTemplate ShaderSource::visualIntersection2 = {
  .header = R"(
layout(std140) uniform EngineData {
  mat4 matWorld;
  mat4 matViewProj;
  float TIME;
  vec3 pad0;
};
)",
  .vertexShader =
    {
      R"(
struct VertexData { vec3 position; vec4 color; };

layout(location = 0) in vec3 a_position; layout(location = 1) in vec4 a_color;
out vec4 v_color;
)",
      R"(
void main() {
  VertexData vd = VertexData(a_position, a_color);
  vertex(vd);

  gl_Position = matViewProj * (matWorld * vec4(vd.position, 1.0));
  gl_Position.z = 1.0;
  v_color = vd.color;
}
)",
    },
  .fragmentShader = {
    R"(
struct FragmentData { vec4 albedo; };

in vec4 v_color; out vec4 FragColor;
)",
    R"(
void main() {
  FragmentData fd = FragmentData(v_color);
  fragment(fd);
  FragColor = fd.albedo;
}
)",
  },
};

//*******************************************************************
// ShaderLibrary
//*******************************************************************
ShaderLibrary::ShaderLibrary() { Initialize(); }

ShaderLibrary::~ShaderLibrary() { Release(); }

void ShaderLibrary::Initialize() {
  ID3DXBuffer *error = nullptr;

  Graphics *graphics = Graphics::GetBase();
  IDirect3DDevice9 *device = graphics->GetDevice();

  {
    //<source, name>
    Vec<Pair<const String &, const String &>> listCreate = {
      {ShaderSource::render2D, ShaderSource::nameRender2D_},
      {ShaderSource::instancingRender2D, ShaderSource::nameHwInstance2D_},
      {ShaderSource::instancingRender3D, ShaderSource::nameHwInstance3D_},
      {ShaderSource::visualIntersection1, ShaderSource::nameIntersectVisual1_},
      {ShaderSource::visualIntersection2, ShaderSource::nameIntersectVisual2_},
    };

    for (auto &[source, name] : listCreate) {
      ID3DXEffect *effect;

      HRESULT hr = D3DXCreateEffect(
        device, source.c_str(), source.size(), nullptr, nullptr, 0, nullptr, &effect, &error
      );

      if (FAILED(hr)) {
        const char *strCompileError = "unknown error";
        if (error) strCompileError = reinterpret_cast<const char *>(error->GetBufferPointer());

        String err = StringUtility::Format("ShaderLibrary: Shader compile failed. [%s]\r\n\t%s\r\n\t%s",
                                           name.c_str(),
                                           DXGetErrorStringA(hr),
                                           strCompileError);

        throw Exception(err);
      }

      listEffect_.push_back(effect);
    }
  }

  {
    Vec<Pair<const D3DVERTEXELEMENT9 *, String>> listCreate = {
      {ELEMENTS_TLX, "ELEMENTS_TLX"},
      {ELEMENTS_LX, "ELEMENTS_LX"},
      {ELEMENTS_NX, "ELEMENTS_NX"},
      {ELEMENTS_TLX_INSTANCED, "ELEMENTS_TLX_INSTANCED"},
      {ELEMENTS_LX_INSTANCED, "ELEMENTS_LX_INSTANCED"},
    };

    for (auto &[layout, name] : listCreate) {
      IDirect3DVertexDeclaration9 *decl;

      HRESULT hr = device->CreateVertexDeclaration(layout, &decl);
      if (FAILED(hr)) {
        String err = StringUtility::Format("ShaderLibrary: CreateVertexDeclaration failed. [%s]\r\n\t%s",
                                           name.c_str(),
                                           DXGetErrorStringA(hr));
        throw gstd::wexception(err);
      }

      listDeclaration_.push_back(decl);
    }
  }
}

void ShaderLibrary::Release() {
  for (auto &iEffect : listEffect_)
    ptr_release(iEffect);
  for (auto &iDecl : listDeclaration_)
    ptr_release(iDecl);
}

} // namespace danmakufu