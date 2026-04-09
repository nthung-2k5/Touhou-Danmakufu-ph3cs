#include "ShaderParser.hpp"

#include <ctre.hpp>

// Helper to find a function by name and extract its body handling nested { } blocks
template <ctll::fixed_string Pattern> static String extractAndRemoveFunction(String &code);

// A fast, allocation-friendly string replacer utilizing CTRE's compile-time search
template <ctll::fixed_string Pattern> static String replacePattern(Str text, Str replacement);

Result<ParsedShader, String> ShaderParser::parse(String source) {
  // 1. Extract and remove varyings
  Vec<Varying> varyings;
  for (auto match : ctre::search_all<R"(varying\s+([a-zA-Z_]\w*)\s+([a-zA-Z_]\w*)\s*;)">(source)) {
    varyings.push_back({.type = match.get<1>().to_string(), .name = match.get<2>().to_string()});
  }

  // Remove varyings from source
  source = replacePattern<R"(varying\s+([a-zA-Z_]\w*)\s+([a-zA-Z_]\w*)\s*;)">(source, "");

  // 2. Strip engine-reserved uniforms (Users declare them for IDE auto-complete, but the ubershader handles them via
  // UBO)
  source = replacePattern<R"(uniform\s+\w+\s+(TIME|PROJECTION_MATRIX|MODEL_MATRIX)\s*;)">(source, "");

  // 3. Extract the function bodies
  String vertexBody = extractAndRemoveFunction<R"(void\s+vertex\s*\(\s*\)\s*\{)">(source);
  String fragmentBody = extractAndRemoveFunction<R"(void\s+fragment\s*\(\s*\)\s*\{)">(source);

  if (vertexBody.empty() && fragmentBody.empty()) {
    return Err("Compilation Failed: No vertex() or fragment() function found.");
  }

  // What remains in source are user-defined helper functions, constants, and custom uniforms
  const String globals = source;
  ParsedShader result;

  // 4. Build Vertex Stage
  result.vertex.headers = globals + "\n// --- Varyings (Out) ---\n";
  for (const auto &[type, name] : varyings) {
    result.vertex.headers += std::format("out {} {};\n", type, name);
  }

  result.vertex.code = std::format("void vertex() {{\n{}\n}}", vertexBody);

  // 5. Build Fragment Stage
  result.fragment.headers = globals + "\n// --- Varyings (In) ---\n";
  for (const auto &[type, name] : varyings) {
    result.fragment.headers += std::format("in {} {};\n", type, name);
  }

  result.fragment.code = std::format("void fragment() {{\n{}\n}}", fragmentBody);

  return result;
}

// Template parameter allows CTRE to compile the regex pattern ahead of time
template <ctll::fixed_string Pattern> static String extractAndRemoveFunction(String &code) {
  auto match = ctre::search<Pattern>(code);
  if (!match) return "";

  // CTRE match provides iterators directly into the original string
  const size_t startPos = std::distance(code.begin(), match.begin());
  const size_t matchLen = std::distance(match.begin(), match.end());
  const size_t braceStart = startPos + matchLen - 1;

  int depth = 0;
  size_t braceEnd = std::string::npos;

  for (size_t i = braceStart; i < code.length(); ++i) {
    if (code.at(i) == '{')
      depth++;
    else if (code.at(i) == '}')
      depth--;

    if (depth == 0) {
      braceEnd = i;
      break;
    }
  }

  if (braceEnd == std::string::npos) return "";

  String body = code.substr(braceStart + 1, braceEnd - braceStart - 1);
  code.erase(startPos, braceEnd - startPos + 1);
  return body;
}

// A fast, allocation-friendly string replacer utilizing CTRE's compile-time search
template <ctll::fixed_string Pattern> static String replacePattern(Str text, const Str replacement) {
  String result;
  // Preallocate to avoid reallocations during append.
  // Heuristic: original size is a safe bet for most substitutions.
  result.reserve(text.size());

  const auto *it = text.begin();
  for (auto match : ctre::search_all<Pattern>(text)) {
    // Append everything between the last match and this match
    result.append(it, match.begin());
    // Append the new replacement string
    result.append(replacement);
    // Move iterator forward past the match
    it = match.end();
  }
  // Append whatever remains at the end of the text
  result.append(it, text.end());

  return result;
}