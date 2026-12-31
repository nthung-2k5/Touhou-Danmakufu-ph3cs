#include "danmakufu/graphics/ShaderTranslator.hpp"

#include <algorithm>
#include <format>

using namespace danmakufu;

namespace {
bool isIdentStart(const char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_'; }
bool isIdentChar(const char c) { return isIdentStart(c) || (c >= '0' && c <= '9'); }
bool isSpace(const char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == '\f' || c == '\v'; }

// `source` with every comment turned into spaces, newlines kept, so offsets and line numbers stay those of the file
String maskComments(const Str source) {
  String code{source};
  for (size_t i = 0; i < code.size(); ++i) {
    if (code[i] != '/' || i + 1 >= code.size()) continue;
    if (code[i + 1] == '/') {
      while (i < code.size() && code[i] != '\n') code[i++] = ' ';
    } else if (code[i + 1] == '*') {
      code[i] = code[i + 1] = ' ';
      i += 2;
      while (i < code.size() && !(code[i] == '*' && i + 1 < code.size() && code[i + 1] == '/')) {
        if (code[i] != '\n') code[i] = ' ';
        ++i;
      }
      if (i < code.size()) code[i] = ' ';
      if (i + 1 < code.size()) code[i + 1] = ' ';
      ++i;
    }
  }
  return code;
}

size_t lineOf(const String &code, const size_t offset) {
  return 1 + static_cast<size_t>(std::count(code.begin(), code.begin() + static_cast<std::ptrdiff_t>(offset), '\n'));
}

struct Token {
  String text; // an identifier, a number, or one character of punctuation
  size_t offset;
};

Vec<Token> tokenize(const String &code, const size_t begin, const size_t end) {
  Vec<Token> tokens;
  for (size_t i = begin; i < end;) {
    if (isSpace(code[i])) {
      ++i;
    } else if (isIdentChar(code[i]) || code[i] == '.') {
      const size_t start = i;
      while (i < end && (isIdentChar(code[i]) || code[i] == '.')) ++i;
      tokens.push_back({code.substr(start, i - start), start});
    } else {
      tokens.push_back({String(1, code[i]), i});
      ++i;
    }
  }
  return tokens;
}

// A top-level statement: a declaration ending in ';', a function or struct with its body, or a preprocessor line
struct Statement {
  size_t begin;
  size_t end;
  bool hasBody;
};

Vec<Statement> statementsOf(const String &code) {
  Vec<Statement> statements;
  size_t i = 0;
  while (i < code.size()) {
    while (i < code.size() && isSpace(code[i])) ++i;
    if (i >= code.size()) break;

    const size_t begin = i;
    if (code[i] == '#') { // a preprocessor line is the script's own business
      while (i < code.size() && code[i] != '\n') ++i;
      statements.push_back({begin, i, false});
      continue;
    }

    int nesting = 0;
    bool hasBody = false;
    while (i < code.size()) {
      const char c = code[i];
      if (c == '(' || c == '[') ++nesting;
      if (c == ')' || c == ']') --nesting;
      if (c == '{' && nesting == 0) {
        int braces = 0;
        for (; i < code.size(); ++i) {
          if (code[i] == '{') ++braces;
          if (code[i] == '}' && --braces == 0) break;
        }
        if (i < code.size()) ++i; // (a brace that is never closed takes the rest of the file)
        hasBody = true;
        // `struct S { ... };` ends with the semicolon; a function ends with its brace
        size_t next = i;
        while (next < code.size() && isSpace(code[next])) ++next;
        if (next < code.size() && code[next] == ';') i = next + 1;
        break;
      }
      ++i;
      if (c == ';' && nesting == 0) break;
    }
    statements.push_back({begin, i, hasBody});
  }
  return statements;
}

struct Edit {
  size_t offset;
  size_t length;
  String text;
};

void blank(String &code, const size_t begin, const size_t end) {
  for (size_t i = begin; i < end; ++i) {
    if (code[i] != '\n') code[i] = ' ';
  }
}

// The varying locations a type takes (a matrix takes one a column)
u32 locationsOf(const Str type) {
  if (type == "mat2") return 2;
  if (type == "mat3") return 3;
  if (type == "mat4") return 4;
  return 1;
}

constexpr Str COMMON_PREAMBLE = R"(#line 1 1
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
  uint g_Flags;
  vec2 g_TargetSize;
};
layout(std140, binding = 2) uniform FogData {
  vec4 g_FogColor;
  float g_FogStart;
  float g_FogEnd;
  float g_FogDensity;
  int g_FogMode;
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
#define PI 3.1415926535897932384626433833
#define TAU 6.2831853071795864769252867666
#define E 2.7182818284590452353602874714
#ifdef VERTEX_SHADER
#define DNH_VARYING out
#else
#define DNH_VARYING in
#define FRAGCOORD gl_FragCoord
#define SCREEN_UV (gl_FragCoord.xy / g_TargetSize)
#endif
#define SCREEN_PIXEL_SIZE (1.0 / g_TargetSize)
uniform sampler2D g_ScreenTexture;
#define SCREEN_TEXTURE g_ScreenTexture
layout(binding = 0) uniform sampler2D g_MainTex;
#define TEXTURE g_MainTex
#define TIME g_Time
#define MODEL_MATRIX g_Model
#define VIEW_MATRIX g_View
#define PROJECTION_MATRIX g_Projection
#define INV_VIEW_MATRIX inverse(g_View)
#define CAMERA_POSITION_WORLD g_ViewPosition
)";

constexpr Str CANVAS_GLOBALS = R"(vec2 VERTEX;
vec2 UV;
vec4 COLOR;
vec2 TEXTURE_PIXEL_SIZE;
)";

constexpr Str SPATIAL_GLOBALS = R"(vec3 VERTEX;
vec3 NORMAL;
vec2 UV;
vec4 COLOR;
vec3 ALBEDO;
float ALPHA;
vec3 EMISSION;
)";

constexpr Str CANVAS_MAIN = R"(
#ifdef VERTEX_SHADER
layout(location = 0) in vec3 a_Position;
layout(location = 1) in vec4 a_Color;
layout(location = 2) in vec2 a_UV;
layout(location = 0) out vec4 v_Color;
layout(location = 1) out vec2 v_UV;

void main() {
  VERTEX = a_Position.xy;
  UV = a_UV;
  COLOR = a_Color * g_Color;
  vertex();
  gl_Position = g_ViewProjection * (g_Model * vec4(VERTEX, a_Position.z, 1.0));
  v_Color = COLOR;
  v_UV = UV;
}
#endif

#ifdef FRAGMENT_SHADER
layout(location = 0) in vec4 v_Color;
layout(location = 1) in vec2 v_UV;
layout(location = 0) out vec4 o_Color;

void main() {
  UV = v_UV;
  COLOR = v_Color;
  if ((g_Flags & OBJECT_FLAG_HAS_TEXTURE) != 0u) {
    TEXTURE_PIXEL_SIZE = 1.0 / vec2(textureSize(g_MainTex, 0));
    COLOR *= texture(g_MainTex, UV);
  } else {
    TEXTURE_PIXEL_SIZE = vec2(0.0);
  }
  fragment();
  if ((g_Flags & OBJECT_FLAG_INVERT_RGB) != 0u) COLOR.rgb = 1.0 - COLOR.rgb;
  o_Color = COLOR;
}
#endif
)";

constexpr Str SPATIAL_MAIN = R"(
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
  VERTEX = a_Position;
  NORMAL = a_Normal;
  UV = a_UV;
  COLOR = a_Color * g_Color;
  vertex();
  vec4 worldPos = g_Model * vec4(VERTEX, 1.0);
  vec4 viewPos = g_View * worldPos;
  gl_Position = g_Projection * viewPos;
  v_Color = COLOR;
  v_UV = UV;
  v_Normal = normalize(mat3(g_Model) * NORMAL);
  v_WorldPos = worldPos.xyz;
  v_ViewDist = abs(viewPos.z);
}
#endif

#ifdef FRAGMENT_SHADER
layout(location = 0) in vec4 v_Color;
layout(location = 1) in vec2 v_UV;
layout(location = 2) in vec3 v_Normal;
layout(location = 3) in vec3 v_WorldPos;
layout(location = 4) in float v_ViewDist;
layout(location = 0) out vec4 o_Color;

void main() {
  UV = v_UV;
  COLOR = v_Color;
  NORMAL = normalize(v_Normal);
  VERTEX = v_WorldPos;
  vec4 base = COLOR;
  if ((g_Flags & OBJECT_FLAG_HAS_TEXTURE) != 0u) base *= texture(g_MainTex, UV);
  if ((g_Flags & OBJECT_FLAG_INVERT_RGB) != 0u) base.rgb = 1.0 - base.rgb;
  ALBEDO = base.rgb;
  ALPHA = base.a;
  EMISSION = vec3(0.0);
  fragment();

  if (ALPHA < 0.5 / 255.0) discard; // Danmakufu's alpha test, as the engine's own 3D shader does it

  vec3 lit = ALBEDO;
#ifndef DNH_UNSHADED
  if (g_LightEnable != 0) {
    vec3 normal = normalize(NORMAL);
    vec3 lightDir = normalize(-g_LightDirection);
    vec3 viewDir = normalize(g_ViewPosition - v_WorldPos);
    float diffuseTerm = max(dot(normal, lightDir), 0.0);
    vec3 halfway = normalize(lightDir + viewDir);
    float specTerm = pow(max(dot(normal, halfway), 0.0), 32.0);
    lit = (g_LightAmbient.rgb + g_LightDiffuse.rgb * diffuseTerm) * ALBEDO + g_LightSpecular.rgb * specTerm;
  }
#endif
  lit += EMISSION;
#ifndef DNH_FOG_DISABLED
  if (g_FogMode > 0) {
    float fogFactor = 1.0;
    if (g_FogMode == 1) {
      fogFactor = (g_FogEnd - v_ViewDist) / max(g_FogEnd - g_FogStart, 0.0001);
    } else if (g_FogMode == 2) {
      fogFactor = exp(-g_FogDensity * v_ViewDist);
    } else if (g_FogMode == 3) {
      fogFactor = exp(-pow(g_FogDensity * v_ViewDist, 2.0));
    }
    lit = mix(g_FogColor.rgb, lit, clamp(fogFactor, 0.0, 1.0));
  }
#endif
  o_Color = vec4(lit, ALPHA);
}
#endif
)";
} // namespace

bool danmakufu::isShaderLanguage(const Str source) {
  const String code = maskComments(source);
  size_t i = 0;
  while (i < code.size() && isSpace(code[i])) ++i;
  constexpr Str keyword = "shader_type";
  return code.compare(i, keyword.size(), keyword) == 0 &&
         (i + keyword.size() >= code.size() || !isIdentChar(code[i + keyword.size()]));
}

Option<TranslatedShader> danmakufu::translateShader(const Str source, Vec<String> &errors) {
  String code = maskComments(source);
  const auto fail = [&](const size_t offset, String message) {
    errors.push_back(std::format("line {}: {}", lineOf(code, offset), MOVE(message)));
  };

  enum class Type : u8 { None, Canvas, Spatial };
  Type type = Type::None;
  TranslatedShader result;
  Vec<String> defines;
  Vec<Edit> edits;
  bool hasVertex = false, hasFragment = false;
  u32 nextLocation = 0;

  for (const Statement &statement : statementsOf(code)) {
    if (code[statement.begin] == '#') continue;
    const Vec<Token> tokens = tokenize(code, statement.begin, statement.end);
    if (tokens.empty()) continue;
    const String &first = tokens[0].text;

    if (first == "shader_type") {
      if (type != Type::None) {
        fail(statement.begin, "shader_type is given twice");
        continue;
      }
      const String kind = tokens.size() > 1 ? tokens[1].text : "";
      if (kind == "canvas_item") {
        type = Type::Canvas;
        nextLocation = 2;
      } else if (kind == "spatial") {
        type = Type::Spatial;
        nextLocation = 5;
      } else {
        fail(statement.begin, std::format("shader_type '{}' is not one this engine has (canvas_item or spatial)", kind));
        return None;
      }
      blank(code, statement.begin, statement.end);
      continue;
    }

    if (type == Type::None) {
      fail(statement.begin, "the file has to start with shader_type canvas_item; or shader_type spatial;");
      break;
    }
    const bool spatial = type == Type::Spatial;

    if (first == "render_mode") {
      for (size_t t = 1; t < tokens.size(); ++t) {
        const String &mode = tokens[t].text;
        if (mode == "," || mode == ";") continue;
        auto &o = result.overrides;
        if (mode == "blend_mix") o.blend = BlendMode::ALPHA;
        else if (mode == "blend_add") o.blend = BlendMode::ADD_ARGB;
        else if (mode == "blend_sub") o.blend = BlendMode::SUBTRACT;
        else if (mode == "blend_mul") o.blend = BlendMode::MULTIPLY;
        else if (mode == "blend_disabled") o.blend = BlendMode::NONE;
        else if (mode == "unshaded") defines.emplace_back("DNH_UNSHADED");
        else if (spatial && mode == "fog_disabled") defines.emplace_back("DNH_FOG_DISABLED");
        else if (spatial && mode == "cull_back") o.cull = CullMode::COUNTER_CLOCKWISE; // Direct3D's default: back faces wind CCW
        else if (spatial && mode == "cull_front") o.cull = CullMode::CLOCKWISE;
        else if (spatial && mode == "cull_disabled") o.cull = CullMode::NONE;
        else if (spatial && mode == "depth_draw_opaque") {}
        else if (spatial && mode == "depth_draw_always") o.depthWrite = true;
        else if (spatial && mode == "depth_draw_never") o.depthWrite = false;
        else if (spatial && mode == "depth_test_disabled") o.depthTest = false;
        else fail(tokens[t].offset, std::format("render_mode '{}' is not supported here", mode));
      }
      blank(code, statement.begin, statement.end);
      continue;
    }

    if (first == "group_uniforms") {
      blank(code, statement.begin, statement.end);
      continue;
    }

    if (first == "instance" || first == "global") {
      fail(statement.begin, std::format("{} uniforms are not supported yet; use a material for values of one object's own", first));
      continue;
    }

    if (first == "uniform") {
      // Hints go (`: hint_range(0, 1), source_color`): GLSL has none, and the defaults (`= 0.5`) stay, which GLSL keeps for uniforms
      int nesting = 0;
      size_t colon = 0, hintsEnd = statement.end;
      for (size_t i = statement.begin; i < statement.end; ++i) {
        const char c = code[i];
        if (c == '(' || c == '[') ++nesting;
        if (c == ')' || c == ']') --nesting;
        if (nesting != 0) continue;
        if (c == ':' && colon == 0) colon = i;
        if (colon != 0 && (c == '=' || c == ';')) {
          hintsEnd = i;
          break;
        }
      }
      if (colon != 0) {
        const String hints = code.substr(colon, hintsEnd - colon);
        for (const Str unsupported : {"hint_depth_texture", "hint_normal_roughness_texture"}) {
          if (hints.find(unsupported) != String::npos) fail(colon, std::format("{} is not supported", unsupported));
        }
        if (hints.find("hint_screen_texture") != String::npos) {
          // uniform sampler2D name : hint_screen_texture  - the name is the identifier just before the colon
          size_t nameEnd = colon;
          while (nameEnd > statement.begin && isSpace(code[nameEnd - 1])) --nameEnd;
          size_t nameBegin = nameEnd;
          while (nameBegin > statement.begin && isIdentChar(code[nameBegin - 1])) --nameBegin;
          result.screenSamplers.push_back(code.substr(nameBegin, nameEnd - nameBegin));
        }
        blank(code, colon, hintsEnd);
      }
      continue;
    }

    if (first == "varying") {
      // varying [flat|smooth|noperspective] [precision] type name[N];  ->  layout(location = K) in/out ...
      size_t t = 1;
      while (t < tokens.size() && (tokens[t].text == "flat" || tokens[t].text == "smooth" || tokens[t].text == "noperspective" ||
                                   tokens[t].text == "lowp" || tokens[t].text == "mediump" || tokens[t].text == "highp")) {
        ++t;
      }
      if (t + 1 >= tokens.size()) {
        fail(statement.begin, "a varying needs a type and a name");
        continue;
      }
      u32 count = locationsOf(tokens[t].text);
      if (t + 4 < tokens.size() && tokens[t + 2].text == "[") count *= static_cast<u32>(std::max(1, std::atoi(tokens[t + 3].text.c_str())));
      edits.push_back({tokens[0].offset, 7, std::format("layout(location = {}) DNH_VARYING", nextLocation)});
      nextLocation += count;
      continue;
    }

    if (statement.hasBody && first != "struct" && tokens.size() > 2 && tokens[2].text == "(") {
      const String &name = tokens[1].text;
      Str stage;
      if (name == "vertex") {
        hasVertex = true;
        stage = "VERTEX_SHADER";
      } else if (name == "fragment") {
        hasFragment = true;
        stage = "FRAGMENT_SHADER";
      } else if (name == "light") {
        fail(statement.begin, "light() is not supported: the engine lights with its one directional light. Use render_mode unshaded "
                              "and light the colour in fragment()");
        continue;
      }
      if (!stage.empty()) {
        // Each stage compiles only its own function: fragment() may discard or read FRAGCOORD, which a vertex shader cannot
        edits.push_back({statement.begin, 0, std::format("\n#ifdef {}\n#line {} 0\n", stage, lineOf(code, statement.begin))});
        edits.push_back({statement.end, 0, std::format("\n#endif\n#line {} 0\n", lineOf(code, statement.end))});
      }
    }
  }

  if (type == Type::None && errors.empty()) errors.emplace_back("line 1: the file has to start with shader_type");
  if (!errors.empty()) return None;

  std::ranges::sort(edits, [](const Edit &a, const Edit &b) { return a.offset > b.offset; });
  for (const Edit &edit : edits) code.replace(edit.offset, edit.length, edit.text);

  const bool spatial = type == Type::Spatial;
  String &glsl = result.glsl;
  glsl.reserve(code.size() + 8192);
  glsl += COMMON_PREAMBLE;
  for (const String &define : defines) glsl += std::format("#define {}\n", define);
  glsl += spatial ? SPATIAL_GLOBALS : CANVAS_GLOBALS;
  glsl += "#line 1 0\n";
  glsl += code;
  glsl += "\n#line 1 1\n";
  if (!hasVertex) glsl += "#ifdef VERTEX_SHADER\nvoid vertex() {}\n#endif\n";
  if (!hasFragment) glsl += "#ifdef FRAGMENT_SHADER\nvoid fragment() {}\n#endif\n";
  glsl += spatial ? SPATIAL_MAIN : CANVAS_MAIN;
  return result;
}
