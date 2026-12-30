#include <doctest/doctest.h>

#include "danmakufu/graphics/ShaderTranslator.hpp"

#include <sstream>

using namespace danmakufu;

namespace {
TranslatedShader translate(const Str source) {
  Vec<String> errors;
  Option<TranslatedShader> result = translateShader(source, errors);
  for (const String &error : errors) MESSAGE(error);
  REQUIRE(result.has_value());
  return MOVE(*result);
}

Vec<String> errorsOf(const Str source) {
  Vec<String> errors;
  CHECK_FALSE(translateShader(source, errors).has_value());
  return errors;
}

// The line of the script's own file the compiler would report for the first output line containing `text`: it follows the
// `#line N 0` directives the translator writes, as a GLSL compiler does
size_t reportedLine(const String &glsl, const Str text) {
  std::istringstream lines{glsl};
  String line;
  size_t current = 0;
  bool inScript = false;
  while (std::getline(lines, line)) {
    if (line.starts_with("#line ")) {
      size_t number = 0, sourceString = 0;
      std::istringstream{line.substr(6)} >> number >> sourceString;
      current = number;
      inScript = sourceString == 0;
      continue;
    }
    if (inScript && line.find(text) != String::npos) return current;
    ++current;
  }
  return 0;
}

constexpr Str CANVAS = R"(// a header comment
shader_type canvas_item;
render_mode blend_add;

uniform vec4 tint : source_color = vec4(1.0);
uniform float strength : hint_range(0.0, 1.0, 0.1) = 0.5;
varying vec2 local;

void vertex() {
  local = VERTEX;
}

float helper(float x) { return x * strength; }

void fragment() {
  COLOR.rgb = tint.rgb * helper(1.0);
}
)";
} // namespace

TEST_CASE("shader language: recognised by its shader_type, comments before it allowed") {
  CHECK(isShaderLanguage(CANVAS));
  CHECK(isShaderLanguage("/* x */\n  shader_type spatial;"));
  CHECK_FALSE(isShaderLanguage("void main() {}\n// shader_type canvas_item;"));
  CHECK_FALSE(isShaderLanguage("shader_types canvas_item;"));
}

TEST_CASE("shader language: hints go, defaults and varyings become GLSL") {
  const TranslatedShader shader = translate(CANVAS);
  CHECK(shader.glsl.find("hint_range") == String::npos);
  CHECK(shader.glsl.find("source_color") == String::npos);
  CHECK(shader.glsl.find("= 0.5;") != String::npos);
  CHECK(shader.glsl.find("layout(location = 2) DNH_VARYING vec2 local;") != String::npos);
  CHECK(shader.glsl.find("render_mode") == String::npos);
  CHECK(shader.overrides.blend == BlendMode::ADD_ARGB);
}

TEST_CASE("shader language: errors name the lines of the script's own file") {
  const TranslatedShader shader = translate(CANVAS);
  CHECK(reportedLine(shader.glsl, "void vertex()") == 9);
  CHECK(reportedLine(shader.glsl, "local = VERTEX;") == 10);
  CHECK(reportedLine(shader.glsl, "float helper") == 13);
  CHECK(reportedLine(shader.glsl, "void fragment()") == 15);
  CHECK(reportedLine(shader.glsl, "COLOR.rgb = tint.rgb") == 16);
}

TEST_CASE("shader language: each stage gets its own function, and a missing one is empty") {
  const TranslatedShader shader = translate("shader_type canvas_item;\nvoid fragment() { discard; }\n");
  const size_t fragment = shader.glsl.find("void fragment()");
  REQUIRE(fragment != String::npos);
  CHECK(shader.glsl.rfind("#ifdef FRAGMENT_SHADER", fragment) != String::npos);
  CHECK(shader.glsl.find("void vertex() {}") != String::npos);
}

TEST_CASE("shader language: spatial render modes") {
  const TranslatedShader shader =
    translate("shader_type spatial;\nrender_mode unshaded, fog_disabled, cull_disabled, depth_draw_never, depth_test_disabled;\n");
  CHECK(shader.glsl.find("#define DNH_UNSHADED") != String::npos);
  CHECK(shader.glsl.find("#define DNH_FOG_DISABLED") != String::npos);
  CHECK(shader.overrides.cull == CullMode::NONE);
  CHECK(shader.overrides.depthWrite == false);
  CHECK(shader.overrides.depthTest == false);
  CHECK_FALSE(shader.overrides.blend.has_value());
}

TEST_CASE("shader language: what it does not support is an error with its line") {
  CHECK(errorsOf("shader_type sky;").front().starts_with("line 1: shader_type 'sky'"));
  CHECK(errorsOf("uniform float x;\nshader_type canvas_item;").front().starts_with("line 1:"));
  CHECK(errorsOf("shader_type canvas_item;\nrender_mode cull_back;").front().starts_with("line 2: render_mode 'cull_back'"));
  CHECK(errorsOf("shader_type canvas_item;\n\ninstance uniform float x;").front().starts_with("line 3: instance uniforms"));
  CHECK(errorsOf("shader_type spatial;\nvoid light() {}").front().starts_with("line 2: light()"));
  CHECK(errorsOf("shader_type spatial;\nuniform sampler2D d : hint_depth_texture;").front().starts_with("line 2: hint_depth_texture"));
}

TEST_CASE("shader language: a screen-texture uniform is named for the engine and loses its hints") {
  const TranslatedShader shader = translate(
    "shader_type canvas_item;\nuniform sampler2D screen_tex : hint_screen_texture, filter_linear_mipmap;\nuniform sampler2D mask;\n"
  );
  const Vec<String> expected{"screen_tex"};
  CHECK(shader.screenSamplers == expected);
  CHECK(shader.glsl.find("hint_screen_texture") == String::npos);
  CHECK(shader.glsl.find("#define SCREEN_UV") != String::npos);
}
