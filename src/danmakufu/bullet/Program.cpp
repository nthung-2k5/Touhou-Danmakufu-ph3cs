#include "danmakufu/bullet/Program.hpp"

namespace danmakufu::bullet {
const char *typeName(const ValueType type) {
  switch (type) {
  case ValueType::Void: return "void";
  case ValueType::Float: return "float";
  case ValueType::Int: return "int";
  case ValueType::Bool: return "bool";
  case ValueType::Vec2: return "vec2";
  case ValueType::Vec3: return "vec3";
  case ValueType::Style: return "style";
  case ValueType::Program: return "program";
  }
  return "?";
}

int CompiledProgram::findUniform(const std::string &name) const {
  for (size_t i = 0; i < uniforms.size(); ++i)
    if (uniforms[i].name == name) return static_cast<int>(i);
  return -1;
}

void CompiledProgram::fillDefaults(uint32_t *row, const bool group, const std::vector<int32_t> &styleIds,
                                   const int32_t firedStyle) const {
  for (const UniformInfo &u : uniforms) {
    if (u.group != group) continue;
    if (u.type == ValueType::Style) {
      const bool named = u.defaultStyle >= 0 && static_cast<size_t>(u.defaultStyle) < styleIds.size();
      row[u.slot] = static_cast<uint32_t>(named ? styleIds[static_cast<size_t>(u.defaultStyle)] : firedStyle);
      continue;
    }
    for (int lane = 0; lane < laneCount(u.type); ++lane) row[u.slot + lane] = u.defaults[static_cast<size_t>(lane)];
  }
}

void CompiledProgram::applyEmitUniforms(uint32_t *row, const int count, const uint32_t *lanes) const {
  int set = 0;
  int lane = 0;
  for (const UniformInfo &u : uniforms) {
    if (u.group) continue;
    if (set == count) return;
    for (int i = 0; i < laneCount(u.type); ++i) row[u.slot + i] = lanes[lane++];
    ++set;
  }
}

std::string Diagnostic::format() const {
  return path + ":" + std::to_string(line) + ":" + std::to_string(column) + ": " + message;
}
} // namespace danmakufu::bullet
