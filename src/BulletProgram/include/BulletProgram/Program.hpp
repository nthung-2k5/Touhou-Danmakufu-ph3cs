#pragma once

// Bullet programs: the compiled form of a `.bullet` file (docs: "Bullet program language - specification").
//
// A program is compiled once into flat, three-address bytecode per hook (spawn, update, graze, leave). Every value lives in a
// 32-bit lane register: floats as IEEE-754 binary32 bits, ints as two's complement, bools as 0 or 1; vectors are split into one
// register per component. The interpreter (Vm.hpp) runs each instruction over a block of bullets at once.
//
// This library depends on nothing but the standard library: the engine links it and feeds it columns of bullet state.

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace danmakufu::bullet {

// The kinds of program, from the file's first statement
enum class ProgramKind : uint8_t { Motion, Laser };

// The value types of the language
enum class ValueType : uint8_t { Void, Float, Int, Bool, Vec2, Vec3, Style, Program };

// Number of 32-bit lanes a value of this type takes
constexpr int laneCount(const ValueType type) {
  switch (type) {
  case ValueType::Vec2: return 2;
  case ValueType::Vec3: return 3;
  case ValueType::Void: return 0;
  default: return 1;
  }
}

const char *typeName(ValueType type);

// The per-bullet columns the host provides. Float columns hold float bits, the others int32 (bools as 0 or 1).
enum class Column : uint8_t {
  // Read and write
  PositionX,
  PositionY,
  Speed,
  Angle,
  Accel,
  MaxSpeed,
  Turn,
  VelocityX,
  VelocityY,
  ColorR,
  ColorG,
  ColorB,
  Alpha,
  Scale,
  Spin,
  Grazeable, // int
  Collides,  // int
  Delete,    // int
  Style,     // int: the bullet's style id (set_style writes it)
  MoveMode,  // int: 0 polar, 1 cartesian; written by the program when it writes SPEED/ANGLE or VELOCITY
  // Lasers (version 2)
  Length,
  Width,
  Grow,
  Warning, // int
  // Read-only
  Age,         // int
  Index,       // int
  Count,       // int
  Seed,        // int
  OriginX,
  OriginY,
  BatchIndex,  // int: the row of the batch-uniform table
  GroupIndex,  // int: the row of the group-uniform table
  Count_
};

constexpr size_t columnCount = static_cast<size_t>(Column::Count_);

// Values the same for every bullet of a step
enum class Global : uint8_t {
  Frame,        // int
  PlayerX,
  PlayerY,
  PlayerAlive,  // int
  HasEnemy,     // int
  HasBoss,      // int
  BossX,
  BossY,
  PlayfieldWidth,
  PlayfieldHeight,
  Count_
};

constexpr size_t globalCount = static_cast<size_t>(Global::Count_);

enum class Hook : uint8_t { Spawn, Update, Graze, Leave, Count_ };

constexpr size_t hookCount = static_cast<size_t>(Hook::Count_);

// The instruction set. Operands a..d are register numbers unless noted; `imm` is a constant, a column, a slot or a jump target.
enum class Op : uint8_t {
  // Moves and constants
  Const,      // a = imm (raw bits)
  Mov,        // a = b (all lanes: temporaries)
  Store,      // a = b where the mask is set (named storage: locals)
  // Float arithmetic
  FAdd, FSub, FMul, FDiv, FNeg, FAbs, FSign, FFloor, FCeil, FRound, FFract, FMod, FMin, FMax, FSqrt,
  FSin, FCos, FTan, FAsin, FAcos, FAtan, FAtan2, FPow, FExp, FLog,
  // Int arithmetic
  IAdd, ISub, IMul, IDiv, IMod, INeg, IAbs, IMin, IMax,
  // Compares (result: int 0 or 1)
  FEq, FNe, FLt, FLe, IEq, INe, ILt, ILe,
  // Logic on bools
  And, Or, Not,
  Select, // a = (b != 0) ? c : d
  // Conversions
  IToF, FToI, FToB,
  // Columns, state, uniforms, globals, styles
  LoadCol,    // a = column[imm]
  StoreCol,   // column[imm] = b where the mask is set
  LoadState,  // a = state[imm]
  StoreState, // state[imm] = b where the mask is set
  LoadUniform,      // a = batch uniform slot imm
  LoadGroupUniform, // a = group uniform slot imm
  LoadGlobal, // a = global[imm]
  LoadStyle,  // a = resolved style id of style name imm
  // Engine queries
  Rand,         // a = random float in [0, 1) from SEED and key b
  NearestEnemy, // a, b = the nearest enemy to (c, d)
  SyncPolar,     // velocity from SPEED/ANGLE, MOVE_MODE = 0, where the mask is set
  SyncCartesian, // SPEED/ANGLE from VELOCITY, MOVE_MODE = 1, where the mask is set
  // Masks: a = condition register; imm = the instruction to jump to when the new mask is empty
  MaskPush,
  MaskElse,
  MaskPop,
  // Spawning: imm = an emit descriptor
  Emit,
};

struct Instr {
  Op op{};
  uint16_t a = 0, b = 0, c = 0, d = 0;
  uint32_t imm = 0;
};

// What an emit hands to the host
inline constexpr int32_t programSelf = -2;
inline constexpr int32_t programNone = -1;

// The most 32-bit lanes the extra arguments of one emit carry (u0 to u3, each up to a vec3)
inline constexpr int maxEmitUniformLanes = 12;

struct EmitDesc {
  // Operand registers (style: a register holding a style id)
  uint16_t style = 0, x = 0, y = 0, speed = 0, angle = 0;
  uint16_t count = 0, arc = 0; // emit_shape only
  bool shape = false;
  int32_t program = programNone; // index into CompiledProgram::children, programSelf or programNone
  uint8_t uniformCount = 0;      // extra arguments u0 to u3
  uint8_t uniformLanes = 0;      // their lanes, in order
  std::array<ValueType, 4> uniformTypes{};
  std::array<uint16_t, maxEmitUniformLanes> uniformRegs{};
  // Lanes holding an int the child declares as float: ProgramLibrary sets these when it links the child, and the VM converts
  uint16_t intToFloatLanes = 0;
  int line = 0;
};

struct UniformInfo {
  std::string name;
  ValueType type = ValueType::Float;
  bool group = false;
  int slot = 0;                       // first 32-bit slot in the batch or group table
  std::array<uint32_t, 3> defaults{}; // raw bits per lane
  int defaultStyle = -1;              // for a style uniform: index into styleNames, -1 = the style the bullet was fired with
};

struct StateInfo {
  std::string name;
  ValueType type = ValueType::Float;
  int slot = 0;
};

struct ChildProgram {
  std::string name;
  std::string path; // as written
};

struct HookCode {
  std::vector<Instr> code;
  int registers = 0;
  int maskDepth = 0;
  bool present = false;
};

struct CompiledProgram {
  ProgramKind kind = ProgramKind::Motion;
  std::string path;     // the file, or "<inline>"
  uint64_t hash = 0;    // of the compiled code: what replays record
  std::array<HookCode, hookCount> hooks;
  std::vector<UniformInfo> uniforms;
  int batchSlots = 0;
  int groupSlots = 0;
  std::vector<StateInfo> state;
  int stateSlots = 0;
  std::vector<std::string> styleNames;
  std::vector<ChildProgram> children;
  std::vector<EmitDesc> emits;
  int emitLimit = 32;
  std::array<bool, columnCount> reads{};  // columns the program reads (the host gathers them)
  std::array<bool, columnCount> writes{}; // columns the program may write (the host scatters them)
  bool usesEnemies = false;

  const HookCode &hook(Hook h) const { return hooks[static_cast<size_t>(h)]; }

  // The index of a uniform by name, or -1
  int findUniform(const std::string &name) const;

  // Fills one row of the batch table (or the group table, `group` true) with the defaults; `styleIds` are the resolved ids of
  // styleNames, `firedStyle` the style a defaultless style uniform takes
  void fillDefaults(uint32_t *row, bool group, const std::vector<int32_t> &styleIds, int32_t firedStyle) const;

  // Writes the extra arguments of an emit (in raw lanes, as EmitRequest carries them) over a batch row filled by fillDefaults:
  // the first `count` batch uniforms, in declaration order
  void applyEmitUniforms(uint32_t *row, int count, const uint32_t *lanes) const;
};

struct Diagnostic {
  std::string path;
  int line = 0;
  int column = 0;
  std::string message;

  // "path:line:column: message"
  std::string format() const;
};

// Limits from the specification
inline constexpr int maxInstructionsPerHook = 2048;
inline constexpr int maxRegisters = 64;
inline constexpr int maxStateSlots = 16;
inline constexpr int maxUniformSlots = 16;
inline constexpr int maxStyleUniforms = 8;
inline constexpr int maxChildPrograms = 8;
inline constexpr int maxLoopTurns = 64;
inline constexpr int defaultEmitLimit = 32;
inline constexpr int maxEmitLimit = 256;
} // namespace danmakufu::bullet
