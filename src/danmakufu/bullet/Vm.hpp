#pragma once

#include "danmakufu/bullet/Program.hpp"

#include <array>
#include <bit>
#include <cstdint>
#include <span>
#include <vector>

namespace danmakufu::bullet {
// A bullet fired by a program, for the host to create in the spawn-buffer step
struct EmitRequest {
  uint32_t bullet = 0;      // the emitting bullet's row in the columns
  uint32_t order = 0;       // emit order within the run (the host sorts by bullet, then order)
  int32_t style = 0;        // engine style id
  int32_t program = programNone; // CompiledProgram::children index, programSelf or programNone
  float x = 0, y = 0, speed = 0, angle = 0;
  int32_t count = 1;        // bullets: 1 for emit, n for emit_shape
  float arc = 0;            // emit_shape only
  uint32_t seed = 0;        // seed base: childSeed(seed, i) is the i-th child's SEED
  uint8_t uniformCount = 0;                          // extra arguments: CompiledProgram::applyEmitUniforms writes them
  std::array<uint32_t, maxEmitUniformLanes> uniforms{}; // raw lanes, in the child's declaration order
};

// The angle of child `i` of an emit: emit_shape spreads `count` bullets over `arc` degrees centred on `angle`; an arc of 360 or
// more is a ring with no doubled bullet
float emitAngle(const EmitRequest &request, int i);

// Counters the host shows in the debug overlay
struct RunDiagnostics {
  uint64_t droppedEmits = 0;
};

// Everything one run of a hook reads and writes. Columns are indexed by row; `rows` (when given) lists the rows to run, in
// order, else rows 0..count-1 run.
struct ExecContext {
  size_t count = 0;
  const uint32_t *rows = nullptr;
  std::array<uint32_t *, columnCount> columns{};
  std::span<uint32_t *const> state; // one column per state slot
  const uint32_t *batchUniforms = nullptr; // row BatchIndex, stride CompiledProgram::batchSlots
  const uint32_t *groupUniforms = nullptr; // row GroupIndex, stride CompiledProgram::groupSlots
  std::span<const int32_t> styles;         // resolved ids of CompiledProgram::styleNames
  std::array<uint32_t, globalCount> globals{};
  std::span<const float> enemies; // x, y pairs, in enemy creation order (the snapshot)
  uint16_t *emitted = nullptr;    // per row: bullets emitted this frame so far (the host zeroes it each frame); may be null
  std::vector<EmitRequest> *emits = nullptr;
  RunDiagnostics *diagnostics = nullptr;
};

// Runs hooks. Keeps its scratch registers between runs; not thread-safe, so use one per thread.
class Vm {
public:
  // Runs `hook` of `program` over the context's bullets. Does nothing if the program has no such hook.
  void run(const CompiledProgram &program, Hook hook, ExecContext &context);

  static constexpr size_t blockSize = 256;

private:
  std::vector<uint32_t> m_registers;
  std::vector<uint8_t> m_masks;
  std::vector<EmitRequest> m_blockEmits;
};

// Helpers to fill and read columns
inline uint32_t floatBits(float value) { return std::bit_cast<uint32_t>(value); }

inline float bitsFloat(uint32_t bits) { return std::bit_cast<float>(bits); }
} // namespace danmakufu::bullet
