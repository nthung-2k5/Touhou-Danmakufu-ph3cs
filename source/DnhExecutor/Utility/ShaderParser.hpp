#pragma once

struct ShaderStage {
  String headers; // Globals (minus stripped engine uniforms) and In/Outs
  String code;    // The vertex/fragment function with State Struct signatures
};

struct ParsedShader {
  ShaderStage vertex;
  ShaderStage fragment;
};

// Internal representation of a varying variable
struct Varying {
  String type;
  String name;
};

class ShaderParser {
public:
  static Result<ParsedShader, String> parse(String source);
};
