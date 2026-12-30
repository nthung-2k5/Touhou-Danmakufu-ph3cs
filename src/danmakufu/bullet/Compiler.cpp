// The compiler of bullet programs: checks the syntax tree and lowers it straight to bytecode. Helpers are inlined, for loops
// unrolled, timeline blocks turned into AGE tests, branches into masks, vectors split into one register per component, and
// constant expressions folded with the interpreter's own arithmetic (Eval.hpp). Virtual registers are then packed into the
// hook's register file by a linear scan over the straight-line code.

#include "danmakufu/bullet/Compiler.hpp"

#include "danmakufu/bullet/Ast.hpp"
#include "danmakufu/bullet/Eval.hpp"

#include <algorithm>
#include <set>
#include <unordered_map>
#include <unordered_set>

namespace danmakufu::bullet {
namespace {
using namespace ast;

struct CompileError {
  Pos pos;
  std::string message;
};

// One 32-bit lane of a value: a register, or a constant
struct L {
  int reg = -1;
  bool k = false;
  uint32_t bits = 0;
};

L K(const uint32_t bits) { return {-1, true, bits}; }
L Kf(const float value) { return K(std::bit_cast<uint32_t>(value)); }
L Ki(const int32_t value) { return K(static_cast<uint32_t>(value)); }
L R(const int reg) { return {reg, false, 0}; }

struct Val {
  ValueType type = ValueType::Void;
  std::array<L, 3> l{};
  bool named = false;     // the lanes are a variable's own registers
  bool styleName = false; // a style constant: l[0].bits indexes styleNames

  int lanes() const { return laneCount(type); }

  bool isConst() const {
    if (type == ValueType::Void) return false;
    for (int i = 0; i < lanes(); ++i)
      if (!l[i].k) return false;
    return true;
  }
};

Val scalarVal(const ValueType type, const L lane) {
  Val v;
  v.type = type;
  v.l[0] = lane;
  return v;
}

ValueType floatVector(const int lanes) {
  switch (lanes) {
  case 1: return ValueType::Float;
  case 2: return ValueType::Vec2;
  default: return ValueType::Vec3;
  }
}

bool isNumeric(const ValueType type) {
  return type == ValueType::Float || type == ValueType::Int || type == ValueType::Vec2 || type == ValueType::Vec3;
}

constexpr int noColumn = -1;

constexpr int col(const Column c) { return static_cast<int>(c); }

constexpr int glob(const Global g) { return static_cast<int>(g); }

struct BuiltinVar {
  const char *name;
  ValueType type;
  std::array<int, 3> cols;
  int global; // first of the value's globals, or -1
  bool writable;
  bool laser;
  int sync; // 1: polar (SPEED, ANGLE), 2: cartesian (VELOCITY)
};

const BuiltinVar builtinVars[] = {
  {"POSITION", ValueType::Vec2, {col(Column::PositionX), col(Column::PositionY), noColumn}, -1, true, false, 0},
  {"SPEED", ValueType::Float, {col(Column::Speed), noColumn, noColumn}, -1, true, false, 1},
  {"ANGLE", ValueType::Float, {col(Column::Angle), noColumn, noColumn}, -1, true, false, 1},
  {"ACCEL", ValueType::Float, {col(Column::Accel), noColumn, noColumn}, -1, true, false, 0},
  {"MAX_SPEED", ValueType::Float, {col(Column::MaxSpeed), noColumn, noColumn}, -1, true, false, 0},
  {"TURN", ValueType::Float, {col(Column::Turn), noColumn, noColumn}, -1, true, false, 0},
  {"VELOCITY", ValueType::Vec2, {col(Column::VelocityX), col(Column::VelocityY), noColumn}, -1, true, false, 2},
  {"COLOR", ValueType::Vec3, {col(Column::ColorR), col(Column::ColorG), col(Column::ColorB)}, -1, true, false, 0},
  {"ALPHA", ValueType::Float, {col(Column::Alpha), noColumn, noColumn}, -1, true, false, 0},
  {"SCALE", ValueType::Float, {col(Column::Scale), noColumn, noColumn}, -1, true, false, 0},
  {"SPIN", ValueType::Float, {col(Column::Spin), noColumn, noColumn}, -1, true, false, 0},
  {"GRAZEABLE", ValueType::Bool, {col(Column::Grazeable), noColumn, noColumn}, -1, true, false, 0},
  {"COLLIDES", ValueType::Bool, {col(Column::Collides), noColumn, noColumn}, -1, true, false, 0},
  {"DELETE", ValueType::Bool, {col(Column::Delete), noColumn, noColumn}, -1, true, false, 0},
  {"LENGTH", ValueType::Float, {col(Column::Length), noColumn, noColumn}, -1, true, true, 0},
  {"WIDTH", ValueType::Float, {col(Column::Width), noColumn, noColumn}, -1, true, true, 0},
  {"GROW", ValueType::Float, {col(Column::Grow), noColumn, noColumn}, -1, true, true, 0},
  {"WARNING", ValueType::Bool, {col(Column::Warning), noColumn, noColumn}, -1, true, true, 0},
  {"AGE", ValueType::Int, {col(Column::Age), noColumn, noColumn}, -1, false, false, 0},
  {"INDEX", ValueType::Int, {col(Column::Index), noColumn, noColumn}, -1, false, false, 0},
  {"COUNT", ValueType::Int, {col(Column::Count), noColumn, noColumn}, -1, false, false, 0},
  {"SEED", ValueType::Int, {col(Column::Seed), noColumn, noColumn}, -1, false, false, 0},
  {"ORIGIN", ValueType::Vec2, {col(Column::OriginX), col(Column::OriginY), noColumn}, -1, false, false, 0},
  {"STYLE", ValueType::Style, {col(Column::Style), noColumn, noColumn}, -1, false, false, 0},
  {"FRAME", ValueType::Int, {noColumn, noColumn, noColumn}, glob(Global::Frame), false, false, 0},
  {"PLAYER_POSITION", ValueType::Vec2, {noColumn, noColumn, noColumn}, glob(Global::PlayerX), false, false, 0},
  {"PLAYER_ALIVE", ValueType::Bool, {noColumn, noColumn, noColumn}, glob(Global::PlayerAlive), false, false, 0},
  {"HAS_ENEMY", ValueType::Bool, {noColumn, noColumn, noColumn}, glob(Global::HasEnemy), false, false, 0},
  {"HAS_BOSS", ValueType::Bool, {noColumn, noColumn, noColumn}, glob(Global::HasBoss), false, false, 0},
  {"BOSS_POSITION", ValueType::Vec2, {noColumn, noColumn, noColumn}, glob(Global::BossX), false, false, 0},
  {"PLAYFIELD", ValueType::Vec2, {noColumn, noColumn, noColumn}, glob(Global::PlayfieldWidth), false, false, 0},
};

const BuiltinVar *findBuiltinVar(const std::string_view name) {
  for (const BuiltinVar &var : builtinVars)
    if (name == var.name) return &var;
  return nullptr;
}

bool isSpecialBuiltin(const std::string_view name) { return name == "NEAREST_ENEMY" || name == "PI" || name == "TAU"; }

const std::unordered_set<std::string_view> &builtinFunctions() {
  static const std::unordered_set<std::string_view> names{
    "float",  "int",        "bool",      "vec2",       "vec3",       "abs",       "sign",       "floor",    "ceil",
    "round",  "fract",      "min",       "max",        "clamp",      "mix",       "step",       "smoothstep", "mod",
    "sqrt",   "pow",        "exp",       "log",        "sin",        "cos",       "tan",        "asin",     "acos",
    "atan",   "atan2",      "length",    "distance",   "dot",        "normalize", "dir",        "angle_of", "angle_to",
    "angle_diff", "rotate", "approach",  "rand",       "rand_range", "rand_int",  "rand_sign",  "emit",     "emit_shape",
    "set_style"};
  return names;
}

const std::unordered_set<std::string_view> &keywords() {
  static const std::unordered_set<std::string_view> words{
    "bullet_type", "uniform", "state", "const", "void",  "float", "int",   "bool",  "vec2",  "vec3",
    "style",       "program", "if",    "else",  "for",   "return", "break", "continue", "at", "every",
    "after",       "between", "true",  "false", "group", "self",  "none",  "emit_limit"};
  return words;
}

bool isHookName(const std::string_view name) {
  return name == "spawn" || name == "update" || name == "graze" || name == "leave";
}

int editDistance(const std::string_view a, const std::string_view b) {
  std::vector<int> row(b.size() + 1);
  for (size_t j = 0; j <= b.size(); ++j) row[j] = static_cast<int>(j);
  for (size_t i = 1; i <= a.size(); ++i) {
    int previous = row[0];
    row[0] = static_cast<int>(i);
    for (size_t j = 1; j <= b.size(); ++j) {
      const int saved = row[j];
      row[j] = std::min({row[j] + 1, row[j - 1] + 1, previous + (a[i - 1] == b[j - 1] ? 0 : 1)});
      previous = saved;
    }
  }
  return row[b.size()];
}

enum class SymKind : uint8_t { Const, Uniform, State, Program, Local, Counter };

struct Symbol {
  SymKind kind{};
  ValueType type{};
  Val value; // Const and Counter: the constant; Local: the registers
  int slot = 0;
  bool group = false;
};

struct ExitInfo {
  bool ret = false;
  bool brk = false;
  bool cont = false;
  bool always = false; // every lane that ran the statement left the block

  bool any() const { return ret || brk || cont; }
};

struct LoopCtx {
  int broken = -1;
  int continued = -1;
};

struct Frame {
  const Function *function = nullptr;
  bool isHook = false;
  std::vector<std::unordered_map<std::string, Symbol>> scopes;
  int returned = -1; // flag register when the function returns from inside a block
  std::array<int, 3> retRegs{-1, -1, -1};
  ValueType retType = ValueType::Void;
  std::optional<Val> result; // the final top-level return's value, when there is no flag
  std::vector<LoopCtx> loops;
};

// Does a statement list contain return, break or continue (break and continue: only those of this loop level)?
bool containsReturn(const std::vector<StmtPtr> &body);
bool containsLoopExit(const std::vector<StmtPtr> &body, StmtKind kind);

bool containsReturn(const Stmt &stmt) {
  switch (stmt.kind) {
  case StmtKind::Return: return true;
  case StmtKind::If: return containsReturn(stmt.body) || (stmt.elseBranch && containsReturn(*stmt.elseBranch));
  case StmtKind::For:
  case StmtKind::Timeline:
  case StmtKind::Block: return containsReturn(stmt.body);
  default: return false;
  }
}

bool containsReturn(const std::vector<StmtPtr> &body) {
  return std::ranges::any_of(body, [](const StmtPtr &stmt) { return containsReturn(*stmt); });
}

bool containsLoopExit(const Stmt &stmt, const StmtKind kind) {
  if (stmt.kind == kind) return true;
  switch (stmt.kind) {
  case StmtKind::If: return containsLoopExit(stmt.body, kind) || (stmt.elseBranch && containsLoopExit(*stmt.elseBranch, kind));
  case StmtKind::Timeline:
  case StmtKind::Block: return containsLoopExit(stmt.body, kind);
  default: return false; // a nested for owns its own break and continue
  }
}

bool containsLoopExit(const std::vector<StmtPtr> &body, const StmtKind kind) {
  return std::ranges::any_of(body, [kind](const StmtPtr &stmt) { return containsLoopExit(*stmt, kind); });
}

// Only a final top-level return: the function's value needs no flag
bool needsReturnFlag(const std::vector<StmtPtr> &body) {
  for (size_t i = 0; i < body.size(); ++i) {
    const bool last = i + 1 == body.size();
    if (last && body[i]->kind == StmtKind::Return) continue;
    if (containsReturn(*body[i])) return true;
  }
  return false;
}

class Compiler {
public:
  Compiler(const ast::Program &tree, const std::string &path) : m_tree(tree) {
    m_program.kind = tree.kind;
    m_program.path = path;
  }

  CompiledProgram &program() { return m_program; }

  std::vector<CompileError> &errors() { return m_errors; }

  void run() {
    declare();
    collectFunctions();
    for (size_t h = 0; h < hookCount; ++h) {
      static constexpr const char *names[] = {"spawn", "update", "graze", "leave"};
      const auto found = m_functions.find(names[h]);
      if (found == m_functions.end()) continue;
      compileHook(*found->second, static_cast<Hook>(h));
    }
    // Check helpers no hook calls, so every mistake is reported
    for (const Function &function : m_tree.functions) {
      if (isHookName(function.name) || m_inlined.contains(function.name)) continue;
      const auto found = m_functions.find(function.name);
      if (found == m_functions.end() || found->second != &function) continue;
      checkHelper(function);
    }
    finish();
  }

private:
  // ----------------------------------------------------------------------------------------------------------- diagnostics

  [[noreturn]] void fail(const Pos pos, std::string message) { throw CompileError{pos, std::move(message)}; }

  void report(const CompileError &error) { m_errors.push_back(error); }

  void checkName(const std::string &name, const Pos pos) {
    if (name.starts_with("__")) fail(pos, "names starting with __ are reserved");
    if (keywords().contains(name)) fail(pos, "'" + name + "' is a keyword");
    if (findBuiltinVar(name) || isSpecialBuiltin(name)) fail(pos, "'" + name + "' is a built-in");
    if (builtinFunctions().contains(name)) fail(pos, "'" + name + "' is a built-in function");
  }

  // -------------------------------------------------------------------------------------------------------- declarations

  void declare() {
    // Declarations are evaluated into a scratch buffer: a constant expression leaves no code
    bool sawEmitLimit = false;
    int floatLanes = 0;
    int styles = 0;
    for (const Decl &decl : m_tree.decls) {
      try {
        if (decl.kind != DeclKind::EmitLimit) {
          checkName(decl.name, decl.pos);
          if (m_globals.contains(decl.name)) fail(decl.pos, "'" + decl.name + "' is already declared");
        }
        switch (decl.kind) {
        case DeclKind::Const: {
          Val value = constantOf(*decl.value, decl.type, "a constant's value");
          Symbol symbol{SymKind::Const, decl.type, value};
          m_globals.emplace(decl.name, symbol);
          break;
        }
        case DeclKind::Uniform: {
          UniformInfo info;
          info.name = decl.name;
          info.type = decl.type;
          info.group = decl.group;
          int &slots = decl.group ? m_program.groupSlots : m_program.batchSlots;
          info.slot = slots;
          slots += laneCount(decl.type);
          if (decl.type == ValueType::Style) {
            ++styles;
            if (decl.value) {
              const Val value = constantOf(*decl.value, ValueType::Style, "a uniform's default");
              info.defaultStyle = static_cast<int>(value.l[0].bits);
            }
          } else {
            floatLanes += laneCount(decl.type);
            if (decl.value) {
              const Val value = constantOf(*decl.value, decl.type, "a uniform's default");
              for (int i = 0; i < value.lanes(); ++i) info.defaults[i] = value.l[i].bits;
            }
          }
          if (floatLanes > maxUniformSlots)
            fail(decl.pos, "uniforms take more than " + std::to_string(maxUniformSlots) + " floats");
          if (styles > maxStyleUniforms) fail(decl.pos, "more than " + std::to_string(maxStyleUniforms) + " style uniforms");
          Symbol symbol{SymKind::Uniform, decl.type, {}, info.slot, decl.group};
          m_globals.emplace(decl.name, symbol);
          m_program.uniforms.push_back(std::move(info));
          break;
        }
        case DeclKind::State: {
          StateInfo info{decl.name, decl.type, m_program.stateSlots};
          m_program.stateSlots += laneCount(decl.type);
          if (m_program.stateSlots > maxStateSlots)
            fail(decl.pos, "state takes more than " + std::to_string(maxStateSlots) + " floats");
          Symbol symbol{SymKind::State, decl.type, {}, info.slot};
          m_globals.emplace(decl.name, symbol);
          m_program.state.push_back(std::move(info));
          break;
        }
        case DeclKind::ProgramRef: {
          if (static_cast<int>(m_program.children.size()) >= maxChildPrograms)
            fail(decl.pos, "more than " + std::to_string(maxChildPrograms) + " program declarations");
          const int index = static_cast<int>(m_program.children.size());
          m_program.children.push_back({decl.name, decl.value->text});
          m_childLines.push_back(decl.pos);
          Symbol symbol{SymKind::Program, ValueType::Program, scalarVal(ValueType::Program, Ki(index))};
          m_globals.emplace(decl.name, symbol);
          break;
        }
        case DeclKind::EmitLimit: {
          if (sawEmitLimit) fail(decl.pos, "emit_limit is declared more than once");
          sawEmitLimit = true;
          const Val value = constantOf(*decl.value, ValueType::Int, "emit_limit");
          const int32_t limit = static_cast<int32_t>(value.l[0].bits);
          if (limit < 1 || limit > maxEmitLimit)
            fail(decl.pos, "emit_limit is from 1 to " + std::to_string(maxEmitLimit));
          m_program.emitLimit = limit;
          break;
        }
        }
      } catch (const CompileError &error) {
        report(error);
      }
    }
  }

  // Evaluates a constant expression of type `type` (an int converts to float)
  Val constantOf(const Expr &expr, const ValueType type, const char *what) {
    std::vector<Instr> scratch;
    std::swap(scratch, m_code);
    const int savedRegs = m_nextReg;
    Val value;
    try {
      value = convert(evaluate(expr, type), type, expr.pos, what);
    } catch (...) {
      std::swap(scratch, m_code);
      m_nextReg = savedRegs;
      throw;
    }
    std::swap(scratch, m_code);
    m_nextReg = savedRegs;
    if (!value.isConst()) fail(expr.pos, std::string(what) + " must be constant");
    return value;
  }

  void collectFunctions() {
    for (const Function &function : m_tree.functions) {
      try {
        if (isHookName(function.name)) {
          if (function.returnType != ValueType::Void || !function.params.empty())
            fail(function.pos, "the hook " + function.name + " is void " + function.name + "()");
        } else {
          checkName(function.name, function.pos);
          if (m_globals.contains(function.name)) fail(function.pos, "'" + function.name + "' is already declared");
        }
        if (m_functions.contains(function.name)) fail(function.pos, "'" + function.name + "' is already defined");
        m_functions[function.name] = &function;
      } catch (const CompileError &error) {
        report(error);
      }
    }
  }

  // ------------------------------------------------------------------------------------------------------- code buffer

  int newReg() { return m_nextReg++; }

  void emit(const Instr &instr) {
    if (m_code.size() > static_cast<size_t>(maxInstructionsPerHook) * 4)
      fail(m_currentPos, "the hook needs more than " + std::to_string(maxInstructionsPerHook) + " instructions");
    m_code.push_back(instr);
  }

  static uint16_t r16(const int reg) { return static_cast<uint16_t>(reg); }

  int reg(const L lane) {
    if (!lane.k) return lane.reg;
    const int r = newReg();
    emit({Op::Const, r16(r), 0, 0, 0, lane.bits});
    return r;
  }

  // A pure op on lanes, folded when every operand is constant
  L op(const Op o, const L x, const L y = {}, const L z = {}) {
    const int arity = eval::pureArity(o);
    if (o == Op::Select && x.k) return x.bits != 0 ? y : z;
    const bool allConst = x.k && (arity < 2 || y.k) && (arity < 3 || z.k);
    if (allConst) return K(eval::scalar(o, x.bits, y.bits, z.bits));
    const int bx = reg(x);
    const int by = arity >= 2 ? reg(y) : 0;
    const int bz = arity >= 3 ? reg(z) : 0;
    const int a = newReg();
    emit({o, r16(a), r16(bx), r16(by), r16(bz), 0});
    return R(a);
  }

  size_t pushMask(const int cond) {
    if (++m_depth > 64) fail(m_currentPos, "conditions are nested too deeply");
    m_maxDepth = std::max(m_maxDepth, m_depth);
    emit({Op::MaskPush, r16(cond), 0, 0, 0, 0});
    return m_code.size() - 1;
  }

  size_t elseMask(const size_t push, const int cond) {
    m_code[push].imm = static_cast<uint32_t>(m_code.size());
    emit({Op::MaskElse, r16(cond), 0, 0, 0, 0});
    return m_code.size() - 1;
  }

  void popMask(const size_t last) {
    m_code[last].imm = static_cast<uint32_t>(m_code.size());
    emit({Op::MaskPop, 0, 0, 0, 0, 0});
    --m_depth;
  }

  // A register the code after it cannot change: a variable's register is copied
  int stableReg(const Val &value) {
    if (value.l[0].k) return reg(value.l[0]);
    if (!value.named) return value.l[0].reg;
    const int r = newReg();
    emit({Op::Mov, r16(r), r16(value.l[0].reg), 0, 0, 0});
    return r;
  }

  // ------------------------------------------------------------------------------------------------------------- values

  Val convert(Val value, const ValueType type, const Pos pos, const std::string &what) {
    if (value.type == type) return value;
    if (value.type == ValueType::Int && type == ValueType::Float) return scalarVal(ValueType::Float, op(Op::IToF, value.l[0]));
    fail(pos, what + " is " + typeName(type) + ", not " + typeName(value.type));
  }

  Val toFloat(const Val &value) {
    if (value.type != ValueType::Int) return value;
    return scalarVal(ValueType::Float, op(Op::IToF, value.l[0]));
  }

  Val needNumeric(Val value, const Pos pos, const std::string &what) {
    if (!isNumeric(value.type)) fail(pos, what + " is a number or a vector, not " + typeName(value.type));
    return value;
  }

  Val floatScalar(const Val &value, const Pos pos, const std::string &what) {
    if (value.type == ValueType::Int) return toFloat(value);
    if (value.type != ValueType::Float) fail(pos, what + " is float, not " + typeName(value.type));
    return value;
  }

  Val intScalar(const Val &value, const Pos pos, const std::string &what) {
    if (value.type != ValueType::Int) fail(pos, what + " is int, not " + typeName(value.type));
    return value;
  }

  Val boolScalar(const Val &value, const Pos pos, const std::string &what) {
    if (value.type != ValueType::Bool) fail(pos, what + " is bool, not " + typeName(value.type));
    return value;
  }

  // Applies a float op per component, a scalar operand combining with every component of a vector
  Val floatMap(const Op o, Val a, Val b, const Pos pos) {
    a = toFloat(a);
    b = toFloat(b);
    const int na = a.lanes();
    const int nb = b.lanes();
    if (na != nb && na > 1 && nb > 1)
      fail(pos, std::string("cannot combine ") + typeName(a.type) + " and " + typeName(b.type));
    const int n = std::max(na, nb);
    Val result;
    result.type = floatVector(n);
    for (int i = 0; i < n; ++i) result.l[i] = op(o, a.l[na == 1 ? 0 : i], b.l[nb == 1 ? 0 : i]);
    return result;
  }

  Val floatMap1(const Op o, Val a) {
    a = toFloat(a);
    Val result;
    result.type = a.type;
    for (int i = 0; i < a.lanes(); ++i) result.l[i] = op(o, a.l[i]);
    return result;
  }

  Val genF(const Val &value, const Pos pos, const std::string &what) {
    if (value.type == ValueType::Int) return toFloat(value);
    if (value.type != ValueType::Float && value.type != ValueType::Vec2 && value.type != ValueType::Vec3)
      fail(pos, what + " is float or a vector, not " + typeName(value.type));
    return value;
  }

  // Per-component select between two values of the same type
  Val select(const L cond, const Val &a, const Val &b) {
    Val result;
    result.type = a.type;
    result.styleName = false;
    for (int i = 0; i < a.lanes(); ++i) result.l[i] = op(Op::Select, cond, a.l[i], b.l[i]);
    return result;
  }

  // Two branch values brought to one type
  std::pair<Val, Val> unify(Val a, Val b, const Pos pos) {
    if (a.type == ValueType::Int && b.type == ValueType::Float) a = toFloat(a);
    if (b.type == ValueType::Int && a.type == ValueType::Float) b = toFloat(b);
    if (a.type != b.type) fail(pos, std::string("the branches are ") + typeName(a.type) + " and " + typeName(b.type));
    if (a.type == ValueType::Style) {
      a = styleValue(a);
      b = styleValue(b);
    }
    if (a.type == ValueType::Program) fail(pos, "a program is only an emit argument");
    return {a, b};
  }

  // A style value in a register (a style name constant is resolved by LoadStyle)
  Val styleValue(const Val &value) {
    if (!value.styleName) return value;
    const int r = newReg();
    emit({Op::LoadStyle, r16(r), 0, 0, 0, value.l[0].bits});
    return scalarVal(ValueType::Style, R(r));
  }

  int styleIndex(const std::string &name) {
    const auto found = std::ranges::find(m_program.styleNames, name);
    if (found != m_program.styleNames.end()) return static_cast<int>(found - m_program.styleNames.begin());
    m_program.styleNames.push_back(name);
    return static_cast<int>(m_program.styleNames.size()) - 1;
  }

  // --------------------------------------------------------------------------------------------------------- name lookup

  Frame *frame() { return m_frames.empty() ? nullptr : &m_frames.back(); }

  const Symbol *lookup(const std::string &name) {
    if (Frame *f = frame()) {
      for (auto scope = f->scopes.rbegin(); scope != f->scopes.rend(); ++scope) {
        const auto found = scope->find(name);
        if (found != scope->end()) return &found->second;
      }
    }
    const auto found = m_globals.find(name);
    return found == m_globals.end() ? nullptr : &found->second;
  }

  void declareLocal(const std::string &name, const Symbol &symbol, const Pos pos) {
    checkName(name, pos);
    if (const Symbol *existing = lookup(name)) {
      switch (existing->kind) {
      case SymKind::Uniform: fail(pos, "'" + name + "' shadows a uniform");
      case SymKind::State: fail(pos, "'" + name + "' shadows a state variable");
      default: fail(pos, "'" + name + "' is already declared");
      }
    }
    if (m_functions.contains(name)) fail(pos, "'" + name + "' is a function");
    frame()->scopes.back()[name] = symbol;
  }

  [[noreturn]] void unknownName(const std::string &name, const Pos pos) {
    std::string message = "unknown name '" + name + "'";
    std::string best;
    int bestDistance = 3;
    auto consider = [&](const std::string_view candidate) {
      const int distance = editDistance(name, candidate);
      if (distance < bestDistance) {
        bestDistance = distance;
        best = std::string(candidate);
      }
    };
    for (const BuiltinVar &var : builtinVars) consider(var.name);
    for (const char *special : {"NEAREST_ENEMY", "PI", "TAU"}) consider(special);
    for (const Decl &decl : m_tree.decls) consider(decl.name);
    if (!best.empty()) message += "; did you mean " + best + "?";
    fail(pos, message);
  }

  // ---------------------------------------------------------------------------------------------------- reading values

  Val loadBuiltin(const BuiltinVar &var, const Pos pos) {
    if (var.laser && m_program.kind != ProgramKind::Laser) fail(pos, std::string(var.name) + " is a laser built-in");
    Val value;
    value.type = var.type;
    for (int i = 0; i < laneCount(var.type); ++i) {
      const int r = newReg();
      if (var.global >= 0) {
        emit({Op::LoadGlobal, r16(r), 0, 0, 0, static_cast<uint32_t>(var.global + i)});
      } else {
        emit({Op::LoadCol, r16(r), 0, 0, 0, static_cast<uint32_t>(var.cols[i])});
        m_program.reads[var.cols[i]] = true;
      }
      value.l[i] = R(r);
    }
    return value;
  }

  Val position() { return loadBuiltin(*findBuiltinVar("POSITION"), {}); }

  Val readSymbol(const Symbol &symbol, const std::string &name, const Pos pos, const ValueType hint) {
    switch (symbol.kind) {
    case SymKind::Const:
    case SymKind::Counter: return symbol.value;
    case SymKind::Local: {
      Val value = symbol.value;
      value.named = true;
      return value;
    }
    case SymKind::Uniform: {
      Val value;
      value.type = symbol.type;
      for (int i = 0; i < laneCount(symbol.type); ++i) {
        const int r = newReg();
        emit({symbol.group ? Op::LoadGroupUniform : Op::LoadUniform, r16(r), 0, 0, 0, static_cast<uint32_t>(symbol.slot + i)});
        value.l[i] = R(r);
      }
      m_program.reads[col(symbol.group ? Column::GroupIndex : Column::BatchIndex)] = true;
      return value;
    }
    case SymKind::State: {
      Val value;
      value.type = symbol.type;
      for (int i = 0; i < laneCount(symbol.type); ++i) {
        const int r = newReg();
        emit({Op::LoadState, r16(r), 0, 0, 0, static_cast<uint32_t>(symbol.slot + i)});
        value.l[i] = R(r);
      }
      return value;
    }
    case SymKind::Program:
      if (hint != ValueType::Program) fail(pos, "the program '" + name + "' is only an emit argument");
      return symbol.value;
    }
    fail(pos, "unknown name '" + name + "'");
  }

  Val identifier(const Expr &expr, const ValueType hint) {
    const std::string &name = expr.text;
    if (name == "self" || name == "none") {
      if (hint != ValueType::Program) fail(expr.pos, name + " is only the program argument of emit");
      return scalarVal(ValueType::Program, Ki(name == "self" ? programSelf : programNone));
    }
    if (const Symbol *symbol = lookup(name)) return readSymbol(*symbol, name, expr.pos, hint);
    if (const BuiltinVar *var = findBuiltinVar(name)) return loadBuiltin(*var, expr.pos);
    if (name == "PI") return scalarVal(ValueType::Float, Kf(3.14159265358979f));
    if (name == "TAU") return scalarVal(ValueType::Float, Kf(6.28318530717959f));
    if (name == "NEAREST_ENEMY") {
      const Val pos = position();
      const int x = newReg();
      const int y = newReg();
      emit({Op::NearestEnemy, r16(x), r16(y), r16(pos.l[0].reg), r16(pos.l[1].reg), 0});
      m_program.usesEnemies = true;
      Val value;
      value.type = ValueType::Vec2;
      value.l[0] = R(x);
      value.l[1] = R(y);
      return value;
    }
    if (m_functions.contains(name)) fail(expr.pos, "'" + name + "' is a function; call it with ()");
    unknownName(name, expr.pos);
  }

  // Swizzle components: indices, or nothing if `text` is not a swizzle of `lanes` components
  std::optional<std::vector<int>> swizzle(const std::string &text, const int lanes, const Pos pos) {
    if (text.empty() || text.size() > 3) fail(pos, "'" + text + "' is not a swizzle (1 to 3 of x y z, or of r g b)");
    const std::string_view sets[] = {"xyz", "rgb"};
    for (const std::string_view set : sets) {
      if (set.find(text[0]) == std::string_view::npos) continue;
      std::vector<int> indices;
      for (const char c : text) {
        const size_t at = set.find(c);
        if (at == std::string_view::npos) fail(pos, "a swizzle uses x y z or r g b, not both");
        if (static_cast<int>(at) >= lanes) fail(pos, "'" + std::string(1, c) + "' is past the end of the vector");
        indices.push_back(static_cast<int>(at));
      }
      return indices;
    }
    fail(pos, "'" + text + "' is not a swizzle (1 to 3 of x y z, or of r g b)");
  }

  // ---------------------------------------------------------------------------------------------------------- expressions

  bool hasHelperCall(const Expr &expr) const {
    if (expr.kind == ExprKind::Call && m_functions.contains(expr.text)) return true;
    return std::ranges::any_of(expr.args, [this](const ExprPtr &arg) { return hasHelperCall(*arg); });
  }

  Val evaluate(const Expr &expr, const ValueType hint = ValueType::Void) {
    m_currentPos = expr.pos;
    switch (expr.kind) {
    case ExprKind::Int: return scalarVal(ValueType::Int, Ki(static_cast<int32_t>(static_cast<uint32_t>(expr.intValue))));
    case ExprKind::Float: return scalarVal(ValueType::Float, Kf(expr.floatValue));
    case ExprKind::Bool: return scalarVal(ValueType::Bool, K(expr.boolValue ? 1u : 0u));
    case ExprKind::String: {
      if (hint != ValueType::Style) fail(expr.pos, "a string is only a style name, where a style is expected");
      Val value = scalarVal(ValueType::Style, Ki(styleIndex(expr.text)));
      value.styleName = true;
      return value;
    }
    case ExprKind::Ident: return identifier(expr, hint);
    case ExprKind::Member: {
      const Val base = evaluate(*expr.args[0]);
      if (base.type != ValueType::Vec2 && base.type != ValueType::Vec3)
        fail(expr.pos, std::string("a ") + typeName(base.type) + " has no components");
      const std::vector<int> indices = *swizzle(expr.text, base.lanes(), expr.pos);
      Val value;
      value.type = floatVector(static_cast<int>(indices.size()));
      value.named = base.named;
      for (size_t i = 0; i < indices.size(); ++i) value.l[i] = base.l[indices[i]];
      return value;
    }
    case ExprKind::Unary: {
      const Val operand = evaluate(*expr.args[0]);
      if (expr.text == "!") return scalarVal(ValueType::Bool, op(Op::Not, boolScalar(operand, expr.pos, "the operand of !").l[0]));
      needNumeric(operand, expr.pos, "the operand of -");
      if (operand.type == ValueType::Int) return scalarVal(ValueType::Int, op(Op::INeg, operand.l[0]));
      return floatMap1(Op::FNeg, operand);
    }
    case ExprKind::Binary: return binary(expr);
    case ExprKind::Ternary: return ternary(expr);
    case ExprKind::Call: return call(expr, false);
    }
    fail(expr.pos, "unexpected expression");
  }

  Val arithmetic(const std::string &o, const Val &a, const Val &b, const Pos pos) {
    needNumeric(a, pos, "the left operand of " + o);
    needNumeric(b, pos, "the right operand of " + o);
    if (o == "%") {
      if (a.type != ValueType::Int || b.type != ValueType::Int) fail(pos, "% is for ints; use mod() for floats");
      return scalarVal(ValueType::Int, op(Op::IMod, a.l[0], b.l[0]));
    }
    if (a.type == ValueType::Int && b.type == ValueType::Int) {
      const Op io = o == "+" ? Op::IAdd : o == "-" ? Op::ISub : o == "*" ? Op::IMul : Op::IDiv;
      return scalarVal(ValueType::Int, op(io, a.l[0], b.l[0]));
    }
    const Op fo = o == "+" ? Op::FAdd : o == "-" ? Op::FSub : o == "*" ? Op::FMul : Op::FDiv;
    return floatMap(fo, a, b, pos);
  }

  Val binary(const Expr &expr) {
    const std::string &o = expr.text;
    if (o == "&&" || o == "||") return logical(expr);
    const Val a = evaluate(*expr.args[0]);
    const Val b = evaluate(*expr.args[1]);
    if (o == "+" || o == "-" || o == "*" || o == "/" || o == "%") return arithmetic(o, a, b, expr.pos);
    if (o == "<" || o == ">" || o == "<=" || o == ">=") {
      if ((a.type != ValueType::Int && a.type != ValueType::Float) || (b.type != ValueType::Int && b.type != ValueType::Float))
        fail(expr.pos, o + " compares ints or floats");
      const bool swap = o == ">" || o == ">=";
      const bool orEqual = o == "<=" || o == ">=";
      const Val &x = swap ? b : a;
      const Val &y = swap ? a : b;
      if (x.type == ValueType::Int && y.type == ValueType::Int)
        return scalarVal(ValueType::Bool, op(orEqual ? Op::ILe : Op::ILt, x.l[0], y.l[0]));
      return scalarVal(ValueType::Bool, op(orEqual ? Op::FLe : Op::FLt, toFloat(x).l[0], toFloat(y).l[0]));
    }
    // == and !=
    const bool equal = o == "==";
    auto [x, y] = unify(a, b, expr.pos);
    if (x.type == ValueType::Float || x.type == ValueType::Vec2 || x.type == ValueType::Vec3) {
      L result = op(equal ? Op::FEq : Op::FNe, x.l[0], y.l[0]);
      for (int i = 1; i < x.lanes(); ++i) result = op(equal ? Op::And : Op::Or, result, op(equal ? Op::FEq : Op::FNe, x.l[i], y.l[i]));
      return scalarVal(ValueType::Bool, result);
    }
    return scalarVal(ValueType::Bool, op(equal ? Op::IEq : Op::INe, x.l[0], y.l[0]));
  }

  // && and ||: the right side runs only for the bullets that need it, which matters only when it calls a helper (a helper
  // may write state)
  Val logical(const Expr &expr) {
    const bool isAnd = expr.text == "&&";
    const Val a = boolScalar(evaluate(*expr.args[0]), expr.pos, "the left operand of " + expr.text);
    if (a.l[0].k) {
      if ((a.l[0].bits != 0) != isAnd) return a; // false && x, true || x
      return boolScalar(evaluate(*expr.args[1]), expr.pos, "the right operand of " + expr.text);
    }
    if (!hasHelperCall(*expr.args[1])) {
      const Val b = boolScalar(evaluate(*expr.args[1]), expr.pos, "the right operand of " + expr.text);
      return scalarVal(ValueType::Bool, op(isAnd ? Op::And : Op::Or, a.l[0], b.l[0]));
    }
    const int result = newReg();
    emit({Op::Mov, r16(result), r16(a.l[0].reg), 0, 0, 0});
    const int cond = isAnd ? result : reg(op(Op::Not, R(result)));
    const size_t push = pushMask(cond);
    const Val b = boolScalar(evaluate(*expr.args[1]), expr.pos, "the right operand of " + expr.text);
    emit({Op::Store, r16(result), r16(reg(b.l[0])), 0, 0, 0});
    popMask(push);
    return scalarVal(ValueType::Bool, R(result));
  }

  Val ternary(const Expr &expr) {
    const Val cond = boolScalar(evaluate(*expr.args[0]), expr.pos, "the condition of ?:");
    if (cond.l[0].k) {
      const Expr &taken = cond.l[0].bits != 0 ? *expr.args[1] : *expr.args[2];
      return evaluate(taken);
    }
    if (!hasHelperCall(*expr.args[1]) && !hasHelperCall(*expr.args[2])) {
      auto [a, b] = unify(evaluate(*expr.args[1]), evaluate(*expr.args[2]), expr.pos);
      return select(cond.l[0], a, b);
    }
    // A side that calls a helper runs only for its own bullets. Each side stores into its own registers (zero for the
    // bullets of the other side), and a select after the branch picks per bullet, once both types are known.
    const int c = stableReg(cond);
    std::array<int, 3> whenTrue{};
    std::array<int, 3> whenFalse{};
    for (int i = 0; i < 3; ++i) {
      whenTrue[i] = newReg();
      emit({Op::Const, r16(whenTrue[i]), 0, 0, 0, 0});
      whenFalse[i] = newReg();
      emit({Op::Const, r16(whenFalse[i]), 0, 0, 0, 0});
    }
    auto side = [&](const Expr &e, const std::array<int, 3> &regs) {
      Val v = evaluate(e);
      if (v.type == ValueType::Program || v.type == ValueType::Void) fail(e.pos, "?: needs values");
      if (v.type == ValueType::Style) v = styleValue(v);
      for (int i = 0; i < v.lanes(); ++i) emit({Op::Store, r16(regs[i]), r16(reg(v.l[i])), 0, 0, 0});
      Val stored;
      stored.type = v.type;
      for (int i = 0; i < v.lanes(); ++i) stored.l[i] = R(regs[i]);
      return stored;
    };
    const size_t push = pushMask(c);
    const Val a = side(*expr.args[1], whenTrue);
    const size_t elseAt = elseMask(push, c);
    const Val b = side(*expr.args[2], whenFalse);
    popMask(elseAt);
    auto [x, y] = unify(a, b, expr.pos);
    return select(R(c), x, y);
  }

  // ----------------------------------------------------------------------------------------------------------------- calls

  std::vector<Val> args(const Expr &expr, const std::vector<ValueType> &hints = {}) {
    std::vector<Val> values;
    for (size_t i = 0; i < expr.args.size(); ++i)
      values.push_back(evaluate(*expr.args[i], i < hints.size() ? hints[i] : ValueType::Void));
    return values;
  }

  void arity(const Expr &expr, const size_t lo, const size_t hi) {
    if (expr.args.size() < lo || expr.args.size() > hi) {
      std::string count = lo == hi ? std::to_string(lo) : std::to_string(lo) + " to " + std::to_string(hi);
      fail(expr.pos, expr.text + " takes " + count + " argument" + (hi == 1 ? "" : "s"));
    }
  }

  Val vec(const int lanes, const L x, const L y, const L z = {}) {
    Val v;
    v.type = floatVector(lanes);
    v.l = {x, y, z};
    return v;
  }

  L dot(const Val &a, const Val &b) {
    L sum = op(Op::FMul, a.l[0], b.l[0]);
    for (int i = 1; i < a.lanes(); ++i) sum = op(Op::FAdd, sum, op(Op::FMul, a.l[i], b.l[i]));
    return sum;
  }

  Val vec2Arg(const Val &value, const Pos pos, const std::string &what) {
    if (value.type != ValueType::Vec2) fail(pos, what + " is vec2, not " + typeName(value.type));
    return value;
  }

  Val call(const Expr &expr, const bool statement) {
    const std::string &name = expr.text;
    const Pos pos = expr.pos;
    if (const auto found = m_functions.find(name); found != m_functions.end()) {
      if (isHookName(name)) fail(pos, "a hook cannot be called");
      return inlineHelper(*found->second, expr);
    }
    if (name == "emit" || name == "emit_shape" || name == "set_style") {
      if (!statement) fail(pos, name + " is a statement, not a value");
      if (name == "set_style") {
        arity(expr, 1, 1);
        const Val style = styleArg(*expr.args[0]);
        const int c = col(Column::Style);
        emit({Op::StoreCol, 0, r16(style.l[0].reg), 0, 0, static_cast<uint32_t>(c)});
        m_program.writes[c] = true;
        return {};
      }
      emitCall(expr, name == "emit_shape");
      return {};
    }
    if (!builtinFunctions().contains(name)) {
      if (lookup(name) || findBuiltinVar(name)) fail(pos, "'" + name + "' is not a function");
      fail(pos, "unknown function '" + name + "'");
    }
    // Conversions and constructors
    if (name == "float" || name == "int" || name == "bool") {
      arity(expr, 1, 1);
      const Val v = evaluate(*expr.args[0]);
      if (v.type != ValueType::Float && v.type != ValueType::Int && v.type != ValueType::Bool)
        fail(pos, name + "() converts a float, an int or a bool, not " + std::string(typeName(v.type)));
      const L x = v.l[0];
      if (name == "float") {
        if (v.type == ValueType::Int) return scalarVal(ValueType::Float, op(Op::IToF, x));
        if (v.type == ValueType::Bool) return scalarVal(ValueType::Float, op(Op::Select, x, Kf(1.0f), Kf(0.0f)));
        return v;
      }
      if (name == "int") {
        if (v.type == ValueType::Float) return scalarVal(ValueType::Int, op(Op::FToI, x));
        return scalarVal(ValueType::Int, x); // a bool is already 0 or 1
      }
      if (v.type == ValueType::Float) return scalarVal(ValueType::Bool, op(Op::FToB, x));
      if (v.type == ValueType::Int) return scalarVal(ValueType::Bool, op(Op::INe, x, Ki(0)));
      return v;
    }
    if (name == "vec2" || name == "vec3") {
      const int n = name == "vec2" ? 2 : 3;
      arity(expr, 1, static_cast<size_t>(n));
      std::vector<Val> values = args(expr);
      std::vector<L> lanes;
      for (Val &v : values) {
        if (!isNumeric(v.type)) fail(pos, name + "() takes floats and vectors, not " + std::string(typeName(v.type)));
        v = toFloat(v);
        for (int i = 0; i < v.lanes(); ++i) lanes.push_back(v.l[i]);
      }
      if (values.size() == 1 && values[0].type == ValueType::Float) {
        const auto lane = lanes[0]; // a copy: assign() may not be given a value that lives in the vector it refills
        lanes.assign(static_cast<size_t>(n), lane);
      }
      if (static_cast<int>(lanes.size()) != n)
        fail(pos, name + "() needs " + std::to_string(n) + " components, not " + std::to_string(lanes.size()));
      Val v;
      v.type = floatVector(n);
      for (int i = 0; i < n; ++i) v.l[i] = lanes[i];
      return v;
    }
    // Per-component math
    static const std::unordered_map<std::string_view, Op> unaryMath{
      {"sign", Op::FSign}, {"floor", Op::FFloor}, {"ceil", Op::FCeil}, {"round", Op::FRound}, {"fract", Op::FFract},
      {"sqrt", Op::FSqrt}, {"exp", Op::FExp},     {"log", Op::FLog},     {"sin", Op::FSin},     {"cos", Op::FCos},
      {"tan", Op::FTan},   {"asin", Op::FAsin},   {"acos", Op::FAcos}};
    if (const auto found = unaryMath.find(name); found != unaryMath.end()) {
      arity(expr, 1, 1);
      return floatMap1(found->second, genF(evaluate(*expr.args[0]), pos, "the argument of " + name));
    }
    if (name == "abs") {
      arity(expr, 1, 1);
      const Val v = evaluate(*expr.args[0]);
      if (v.type == ValueType::Int) return scalarVal(ValueType::Int, op(Op::IAbs, v.l[0]));
      return floatMap1(Op::FAbs, genF(v, pos, "the argument of abs"));
    }
    if (name == "atan") {
      arity(expr, 1, 2);
      if (expr.args.size() == 2) {
        const std::vector<Val> v = args(expr);
        return floatMap(Op::FAtan2, genF(v[0], pos, "y"), genF(v[1], pos, "x"), pos);
      }
      return floatMap1(Op::FAtan, genF(evaluate(*expr.args[0]), pos, "the argument of atan"));
    }
    if (name == "atan2" || name == "pow" || name == "mod") {
      arity(expr, 2, 2);
      const std::vector<Val> v = args(expr);
      const Op o = name == "atan2" ? Op::FAtan2 : name == "pow" ? Op::FPow : Op::FMod;
      return floatMap(o, genF(v[0], pos, "the first argument of " + name), genF(v[1], pos, "the second argument of " + name), pos);
    }
    if (name == "min" || name == "max") {
      arity(expr, 2, 2);
      const std::vector<Val> v = args(expr);
      if (v[0].type == ValueType::Int && v[1].type == ValueType::Int)
        return scalarVal(ValueType::Int, op(name == "min" ? Op::IMin : Op::IMax, v[0].l[0], v[1].l[0]));
      return floatMap(name == "min" ? Op::FMin : Op::FMax, genF(v[0], pos, "the first argument of " + name),
                      genF(v[1], pos, "the second argument of " + name), pos);
    }
    if (name == "clamp") {
      arity(expr, 3, 3);
      const std::vector<Val> v = args(expr);
      if (v[0].type == ValueType::Int && v[1].type == ValueType::Int && v[2].type == ValueType::Int)
        return scalarVal(ValueType::Int, op(Op::IMin, op(Op::IMax, v[0].l[0], v[1].l[0]), v[2].l[0]));
      const Val x = genF(v[0], pos, "the value of clamp");
      const Val lower = floatMap(Op::FMax, x, genF(v[1], pos, "the low bound of clamp"), pos);
      return floatMap(Op::FMin, lower, genF(v[2], pos, "the high bound of clamp"), pos);
    }
    if (name == "mix") {
      arity(expr, 3, 3);
      const std::vector<Val> v = args(expr);
      const Val a = genF(v[0], pos, "the first argument of mix");
      const Val b = genF(v[1], pos, "the second argument of mix");
      const Val t = genF(v[2], pos, "the weight of mix");
      return floatMap(Op::FAdd, a, floatMap(Op::FMul, floatMap(Op::FSub, b, a, pos), t, pos), pos);
    }
    if (name == "step") {
      arity(expr, 2, 2);
      const std::vector<Val> v = args(expr);
      const Val edge = genF(v[0], pos, "the edge of step");
      const Val x = genF(v[1], pos, "the value of step");
      const Val below = floatMap(Op::FLt, x, edge, pos);
      Val result;
      result.type = below.type;
      for (int i = 0; i < below.lanes(); ++i) result.l[i] = op(Op::Select, below.l[i], Kf(0.0f), Kf(1.0f));
      return result;
    }
    if (name == "smoothstep") {
      arity(expr, 3, 3);
      const std::vector<Val> v = args(expr);
      const Val e0 = genF(v[0], pos, "the first edge of smoothstep");
      const Val e1 = genF(v[1], pos, "the second edge of smoothstep");
      const Val x = genF(v[2], pos, "the value of smoothstep");
      const Val ratio = floatMap(Op::FDiv, floatMap(Op::FSub, x, e0, pos), floatMap(Op::FSub, e1, e0, pos), pos);
      const Val t = floatMap(Op::FMin, floatMap(Op::FMax, ratio, scalarVal(ValueType::Float, Kf(0.0f)), pos),
                             scalarVal(ValueType::Float, Kf(1.0f)), pos);
      const Val shape = floatMap(Op::FSub, scalarVal(ValueType::Float, Kf(3.0f)),
                                 floatMap(Op::FMul, scalarVal(ValueType::Float, Kf(2.0f)), t, pos), pos);
      return floatMap(Op::FMul, floatMap(Op::FMul, t, t, pos), shape, pos);
    }
    if (name == "length" || name == "normalize") {
      arity(expr, 1, 1);
      const Val v = genF(evaluate(*expr.args[0]), pos, "the argument of " + name);
      const L length = v.lanes() == 1 ? op(Op::FAbs, v.l[0]) : op(Op::FSqrt, dot(v, v));
      if (name == "length") return scalarVal(ValueType::Float, length);
      return floatMap(Op::FDiv, v, scalarVal(ValueType::Float, length), pos);
    }
    if (name == "distance" || name == "dot") {
      arity(expr, 2, 2);
      const std::vector<Val> v = args(expr);
      const Val a = genF(v[0], pos, "the first argument of " + name);
      const Val b = genF(v[1], pos, "the second argument of " + name);
      if (a.type != b.type) fail(pos, name + " takes two values of one type");
      if (name == "dot") return scalarVal(ValueType::Float, dot(a, b));
      const Val d = floatMap(Op::FSub, a, b, pos);
      return scalarVal(ValueType::Float, d.lanes() == 1 ? op(Op::FAbs, d.l[0]) : op(Op::FSqrt, dot(d, d)));
    }
    if (name == "dir") {
      arity(expr, 1, 1);
      const L degrees = floatScalar(evaluate(*expr.args[0]), pos, "the angle of dir").l[0];
      return vec(2, op(Op::FCos, degrees), op(Op::FSin, degrees));
    }
    if (name == "angle_of") {
      arity(expr, 1, 1);
      const Val v = vec2Arg(evaluate(*expr.args[0]), pos, "the argument of angle_of");
      return scalarVal(ValueType::Float, op(Op::FAtan2, v.l[1], v.l[0]));
    }
    if (name == "angle_to") {
      arity(expr, 2, 2);
      const std::vector<Val> v = args(expr);
      const Val from = vec2Arg(v[0], pos, "the first argument of angle_to");
      const Val to = vec2Arg(v[1], pos, "the second argument of angle_to");
      return scalarVal(ValueType::Float, op(Op::FAtan2, op(Op::FSub, to.l[1], from.l[1]), op(Op::FSub, to.l[0], from.l[0])));
    }
    if (name == "angle_diff") {
      arity(expr, 2, 2);
      const std::vector<Val> v = args(expr);
      const L a = floatScalar(v[0], pos, "the first argument of angle_diff").l[0];
      const L b = floatScalar(v[1], pos, "the second argument of angle_diff").l[0];
      // b - a wrapped to (-180, 180]
      const L d = op(Op::FMod, op(Op::FSub, b, a), Kf(360.0f));
      return scalarVal(ValueType::Float, op(Op::Select, op(Op::FLt, Kf(180.0f), d), op(Op::FSub, d, Kf(360.0f)), d));
    }
    if (name == "rotate") {
      arity(expr, 2, 2);
      const std::vector<Val> v = args(expr);
      const Val p = vec2Arg(v[0], pos, "the vector of rotate");
      const L degrees = floatScalar(v[1], pos, "the angle of rotate").l[0];
      const L c = op(Op::FCos, degrees);
      const L s = op(Op::FSin, degrees);
      return vec(2, op(Op::FSub, op(Op::FMul, p.l[0], c), op(Op::FMul, p.l[1], s)),
                 op(Op::FAdd, op(Op::FMul, p.l[0], s), op(Op::FMul, p.l[1], c)));
    }
    if (name == "approach") {
      arity(expr, 3, 3);
      const std::vector<Val> v = args(expr);
      const L x = floatScalar(v[0], pos, "the value of approach").l[0];
      const L target = floatScalar(v[1], pos, "the target of approach").l[0];
      const L step = floatScalar(v[2], pos, "the step of approach").l[0];
      const L up = op(Op::FMin, op(Op::FAdd, x, step), target);
      const L down = op(Op::FMax, op(Op::FSub, x, step), target);
      return scalarVal(ValueType::Float, op(Op::Select, op(Op::FLt, x, target), up, down));
    }
    if (name == "rand" || name == "rand_range" || name == "rand_int" || name == "rand_sign") {
      const size_t n = name == "rand" || name == "rand_sign" ? 1 : 3;
      arity(expr, n, n);
      const std::vector<Val> v = args(expr);
      const L key = intScalar(v[n - 1], pos, "the key of " + name).l[0];
      const int r = newReg();
      emit({Op::Rand, r16(r), r16(reg(key)), 0, 0, 0});
      m_program.reads[col(Column::Seed)] = true;
      const L unit = R(r);
      if (name == "rand") return scalarVal(ValueType::Float, unit);
      if (name == "rand_sign") return scalarVal(ValueType::Float, op(Op::Select, op(Op::FLt, unit, Kf(0.5f)), Kf(-1.0f), Kf(1.0f)));
      if (name == "rand_range") {
        const L lo = floatScalar(v[0], pos, "the low bound of rand_range").l[0];
        const L hi = floatScalar(v[1], pos, "the high bound of rand_range").l[0];
        return scalarVal(ValueType::Float, op(Op::FAdd, lo, op(Op::FMul, op(Op::FSub, hi, lo), unit)));
      }
      const L lo = intScalar(v[0], pos, "the low bound of rand_int").l[0];
      const L hi = intScalar(v[1], pos, "the high bound of rand_int").l[0];
      const L span = op(Op::IToF, op(Op::IAdd, op(Op::ISub, hi, lo), Ki(1)));
      const L offset = op(Op::FToI, op(Op::FFloor, op(Op::FMul, unit, span)));
      const L value = op(Op::IAdd, lo, offset);
      return scalarVal(ValueType::Int, op(Op::IMax, op(Op::IMin, value, op(Op::IMax, hi, lo)), lo));
    }
    fail(pos, "unknown function '" + name + "'");
  }

  Val styleArg(const Expr &expr) {
    Val style = evaluate(expr, ValueType::Style);
    if (style.type != ValueType::Style) fail(expr.pos, std::string("a style is expected, not ") + typeName(style.type));
    style = styleValue(style);
    if (style.l[0].k) style.l[0] = R(reg(style.l[0]));
    return style;
  }

  void emitCall(const Expr &expr, const bool shape) {
    const Pos pos = expr.pos;
    const size_t fixed = shape ? 7 : 5;
    if (expr.args.size() < fixed || (shape && expr.args.size() > fixed) || expr.args.size() > fixed + 4) {
      fail(pos, shape ? "emit_shape(style, position, program, speed, angle, n, arc)"
                      : "emit(style, position, program, speed, angle[, u0 .. u3])");
    }
    EmitDesc desc;
    desc.shape = shape;
    desc.line = pos.line;
    desc.style = r16(styleArg(*expr.args[0]).l[0].reg);
    const Val position = vec2Arg(evaluate(*expr.args[1]), pos, "the position of " + expr.text);
    desc.x = r16(reg(position.l[0]));
    desc.y = r16(reg(position.l[1]));
    const Val program = evaluate(*expr.args[2], ValueType::Program);
    if (program.type != ValueType::Program) fail(expr.args[2]->pos, "the program argument is a program name, self or none");
    desc.program = static_cast<int32_t>(program.l[0].bits);
    desc.speed = r16(reg(floatScalar(evaluate(*expr.args[3]), pos, "the speed of " + expr.text).l[0]));
    desc.angle = r16(reg(floatScalar(evaluate(*expr.args[4]), pos, "the angle of " + expr.text).l[0]));
    if (shape) {
      desc.count = r16(reg(intScalar(evaluate(*expr.args[5]), pos, "the count of emit_shape").l[0]));
      desc.arc = r16(reg(floatScalar(evaluate(*expr.args[6]), pos, "the arc of emit_shape").l[0]));
    } else {
      desc.count = r16(reg(Ki(1)));
    }
    if (!shape && expr.args.size() > fixed) {
      if (desc.program == programNone) fail(pos, "a bullet with no program has no uniforms to set");
      for (size_t i = fixed; i < expr.args.size(); ++i) {
        Val value = evaluate(*expr.args[i], ValueType::Style);
        if (value.type == ValueType::Program || value.type == ValueType::Void)
          fail(expr.args[i]->pos, "a uniform value is a value, not a program");
        if (value.type == ValueType::Style) value = styleValue(value);
        desc.uniformTypes[desc.uniformCount++] = value.type;
        for (int lane = 0; lane < value.lanes(); ++lane) desc.uniformRegs[desc.uniformLanes++] = r16(reg(value.l[lane]));
      }
      if (desc.program == programSelf) m_selfEmits.push_back({m_program.emits.size(), pos});
    }
    m_program.reads[col(Column::Seed)] = true;
    m_program.reads[col(Column::Age)] = true;
    if (desc.program >= 0) m_usedChildren.insert(desc.program);
    const uint32_t index = static_cast<uint32_t>(m_program.emits.size());
    m_program.emits.push_back(desc);
    emit({Op::Emit, 0, 0, 0, 0, index});
  }

  Val inlineHelper(const Function &function, const Expr &expr) {
    const Pos pos = expr.pos;
    if (std::ranges::find(m_callStack, &function) != m_callStack.end()) fail(pos, "'" + function.name + "' calls itself (recursion)");
    if (expr.args.size() != function.params.size())
      fail(pos, function.name + " takes " + std::to_string(function.params.size()) + " argument" +
                  (function.params.size() == 1 ? "" : "s"));
    std::vector<Val> values;
    for (size_t i = 0; i < expr.args.size(); ++i) {
      const Param &param = function.params[i];
      values.push_back(convert(evaluate(*expr.args[i]), param.type, expr.args[i]->pos, "the argument " + param.name));
    }
    m_inlined.insert(function.name);
    return inlineBody(function, values);
  }

  Val inlineBody(const Function &function, const std::vector<Val> &values) {
    m_callStack.push_back(&function);
    m_frames.emplace_back();
    Frame &f = m_frames.back();
    f.function = &function;
    f.retType = function.returnType;
    f.scopes.emplace_back();
    Val result;
    try {
      for (size_t i = 0; i < values.size(); ++i) {
        const Param &param = function.params[i];
        Symbol symbol{SymKind::Local, param.type, {}};
        symbol.value.type = param.type;
        for (int lane = 0; lane < laneCount(param.type); ++lane) {
          const int r = newReg();
          const L source = values[i].l[lane];
          if (source.k) {
            emit({Op::Const, r16(r), 0, 0, 0, source.bits});
          } else {
            emit({Op::Mov, r16(r), r16(source.reg), 0, 0, 0});
          }
          symbol.value.l[lane] = R(r);
        }
        declareLocal(param.name, symbol, param.pos);
      }
      if (needsReturnFlag(function.body)) {
        Frame &top = m_frames.back();
        top.returned = newReg();
        emit({Op::Const, r16(top.returned), 0, 0, 0, 0});
        for (int lane = 0; lane < laneCount(function.returnType); ++lane) {
          top.retRegs[lane] = newReg();
          emit({Op::Const, r16(top.retRegs[lane]), 0, 0, 0, 0});
        }
      }
      block(function.body, false);
      Frame &top = m_frames.back();
      if (function.returnType != ValueType::Void) {
        if (top.returned >= 0) {
          result.type = function.returnType;
          for (int lane = 0; lane < laneCount(function.returnType); ++lane) result.l[lane] = R(top.retRegs[lane]);
        } else if (top.result) {
          result = *top.result;
        } else {
          fail(function.pos, function.name + " returns no value");
        }
      }
    } catch (...) {
      m_frames.pop_back();
      m_callStack.pop_back();
      throw;
    }
    m_frames.pop_back();
    m_callStack.pop_back();
    return result;
  }

  // ------------------------------------------------------------------------------------------------------------ statements

  // Emits a block; `scoped` is false for a function body, whose scope the caller opened
  ExitInfo block(const std::vector<StmtPtr> &body, const bool scoped = true) {
    if (scoped) frame()->scopes.emplace_back();
    ExitInfo total;
    std::vector<size_t> guards;
    for (size_t i = 0; i < body.size(); ++i) {
      ExitInfo e;
      try {
        e = statement(*body[i]);
      } catch (const CompileError &error) {
        report(error);
      }
      total.ret |= e.ret;
      total.brk |= e.brk;
      total.cont |= e.cont;
      if (e.always) {
        if (guards.empty()) total.always = true;
        break; // what follows never runs
      }
      if (e.any() && i + 1 < body.size()) {
        const int cond = alive(e);
        if (cond >= 0) guards.push_back(pushMask(cond));
      }
    }
    for (auto guard = guards.rbegin(); guard != guards.rend(); ++guard) popMask(*guard);
    if (scoped) frame()->scopes.pop_back();
    return total;
  }

  // A register true for the lanes that have not left through any of `e`'s exits, or -1 if there is nothing to test
  int alive(const ExitInfo &e) {
    Frame &f = *frame();
    L left;
    bool any = false;
    auto add = [&](const int flag) {
      if (flag < 0) return;
      left = any ? op(Op::Or, left, R(flag)) : R(flag);
      any = true;
    };
    if (e.ret) add(f.returned);
    if (!f.loops.empty()) {
      if (e.brk) add(f.loops.back().broken);
      if (e.cont) add(f.loops.back().continued);
    }
    if (!any) return -1;
    return reg(op(Op::Not, left));
  }

  ExitInfo statement(const Stmt &stmt) {
    m_currentPos = stmt.pos;
    switch (stmt.kind) {
    case StmtKind::Block: return block(stmt.body);
    case StmtKind::Local: local(stmt); return {};
    case StmtKind::Assign:
    case StmtKind::Step: assign(stmt); return {};
    case StmtKind::If: return ifStatement(stmt);
    case StmtKind::For: return forStatement(stmt);
    case StmtKind::Timeline: return timeline(stmt);
    case StmtKind::Break:
    case StmtKind::Continue: {
      Frame &f = *frame();
      const bool isBreak = stmt.kind == StmtKind::Break;
      if (f.loops.empty()) fail(stmt.pos, std::string(isBreak ? "break" : "continue") + " is only allowed inside a for");
      const int flag = isBreak ? f.loops.back().broken : f.loops.back().continued;
      emit({Op::Store, r16(flag), r16(reg(K(1))), 0, 0, 0});
      ExitInfo e;
      (isBreak ? e.brk : e.cont) = true;
      e.always = true;
      return e;
    }
    case StmtKind::Return: return returnStatement(stmt);
    case StmtKind::ExprStmt:
      if (stmt.expr->kind != ExprKind::Call) fail(stmt.pos, "a statement is an assignment or a call");
      call(*stmt.expr, true);
      return {};
    }
    return {};
  }

  void local(const Stmt &stmt) {
    Symbol symbol{SymKind::Local, stmt.type, {}};
    symbol.value.type = stmt.type;
    for (int lane = 0; lane < laneCount(stmt.type); ++lane) symbol.value.l[lane] = R(newReg());
    // The variable exists even if its value has an error, so later statements do not report it unknown
    std::optional<CompileError> error;
    Val value;
    if (stmt.expr) {
      try {
        value = convert(evaluate(*stmt.expr), stmt.type, stmt.expr->pos, "the value of " + stmt.name);
      } catch (const CompileError &caught) {
        error = caught;
        value = {};
      }
    }
    for (int lane = 0; lane < laneCount(stmt.type); ++lane) {
      const int r = symbol.value.l[lane].reg;
      if (value.type == ValueType::Void || value.l[lane].k) {
        emit({Op::Const, r16(r), 0, 0, 0, value.type == ValueType::Void ? 0u : value.l[lane].bits});
      } else {
        emit({Op::Mov, r16(r), r16(value.l[lane].reg), 0, 0, 0});
      }
    }
    declareLocal(stmt.name, symbol, stmt.pos);
    if (error) throw *error;
  }

  struct Target {
    enum class Kind : uint8_t { Local, State, Builtin } kind{};
    ValueType type{}; // of the whole variable
    std::vector<int> lanes; // the components written
    Val variable;            // Local: the registers
    int slot = 0;            // State
    const BuiltinVar *builtin = nullptr;
  };

  Target target(const Stmt &stmt) {
    Target t;
    const std::string &name = stmt.name;
    if (const Symbol *symbol = lookup(name)) {
      switch (symbol->kind) {
      case SymKind::Local:
        t.kind = Target::Kind::Local;
        t.variable = symbol->value;
        break;
      case SymKind::State:
        t.kind = Target::Kind::State;
        t.slot = symbol->slot;
        break;
      case SymKind::Counter: fail(stmt.pos, "the loop counter " + name + " is read-only");
      case SymKind::Const: fail(stmt.pos, "cannot assign to the constant " + name);
      case SymKind::Uniform: fail(stmt.pos, "cannot assign to the uniform " + name);
      case SymKind::Program: fail(stmt.pos, "cannot assign to the program " + name);
      }
      t.type = symbol->type;
    } else if (const BuiltinVar *var = findBuiltinVar(name)) {
      if (var->laser && m_program.kind != ProgramKind::Laser) fail(stmt.pos, name + " is a laser built-in");
      if (!var->writable) fail(stmt.pos, name + " is read-only");
      t.kind = Target::Kind::Builtin;
      t.builtin = var;
      t.type = var->type;
    } else if (isSpecialBuiltin(name)) {
      fail(stmt.pos, name + " is read-only");
    } else {
      unknownName(name, stmt.pos);
    }
    if (stmt.swizzle.empty()) {
      for (int i = 0; i < laneCount(t.type); ++i) t.lanes.push_back(i);
    } else {
      if (t.type != ValueType::Vec2 && t.type != ValueType::Vec3)
        fail(stmt.pos, std::string("a ") + typeName(t.type) + " has no components");
      t.lanes = *swizzle(stmt.swizzle, laneCount(t.type), stmt.pos);
      for (size_t i = 0; i < t.lanes.size(); ++i)
        for (size_t j = i + 1; j < t.lanes.size(); ++j)
          if (t.lanes[i] == t.lanes[j]) fail(stmt.pos, "a written swizzle repeats a component");
    }
    return t;
  }

  ValueType viewType(const Target &t) const {
    if (t.lanes.size() == static_cast<size_t>(laneCount(t.type))) return t.type;
    return floatVector(static_cast<int>(t.lanes.size()));
  }

  Val readTarget(const Target &t) {
    Val value;
    value.type = viewType(t);
    for (size_t i = 0; i < t.lanes.size(); ++i) {
      const int lane = t.lanes[i];
      switch (t.kind) {
      case Target::Kind::Local: value.l[i] = t.variable.l[lane]; break;
      case Target::Kind::State: {
        const int r = newReg();
        emit({Op::LoadState, r16(r), 0, 0, 0, static_cast<uint32_t>(t.slot + lane)});
        value.l[i] = R(r);
        break;
      }
      case Target::Kind::Builtin: {
        const int r = newReg();
        const int c = t.builtin->cols[lane];
        emit({Op::LoadCol, r16(r), 0, 0, 0, static_cast<uint32_t>(c)});
        m_program.reads[c] = true;
        value.l[i] = R(r);
        break;
      }
      }
    }
    return value;
  }

  void writeTarget(const Target &t, const Val &value) {
    // Every lane is computed before the first store, so `v = v.yx;` swaps
    std::vector<int> regs;
    for (size_t i = 0; i < t.lanes.size(); ++i) regs.push_back(reg(value.l[i]));
    for (size_t i = 0; i < t.lanes.size(); ++i) {
      const int lane = t.lanes[i];
      switch (t.kind) {
      case Target::Kind::Local: emit({Op::Store, r16(t.variable.l[lane].reg), r16(regs[i]), 0, 0, 0}); break;
      case Target::Kind::State:
        emit({Op::StoreState, 0, r16(regs[i]), 0, 0, static_cast<uint32_t>(t.slot + lane)});
        break;
      case Target::Kind::Builtin: {
        const int c = t.builtin->cols[lane];
        emit({Op::StoreCol, 0, r16(regs[i]), 0, 0, static_cast<uint32_t>(c)});
        m_program.writes[c] = true;
        break;
      }
      }
    }
    if (t.kind == Target::Kind::Builtin && t.builtin->sync != 0) {
      emit({t.builtin->sync == 1 ? Op::SyncPolar : Op::SyncCartesian, 0, 0, 0, 0, 0});
      for (const Column c : {Column::Speed, Column::Angle, Column::VelocityX, Column::VelocityY, Column::MoveMode}) {
        m_program.reads[col(c)] = true;
        m_program.writes[col(c)] = true;
      }
    }
  }

  void assign(const Stmt &stmt) {
    const Target t = target(stmt);
    const ValueType type = viewType(t);
    Val value;
    if (stmt.kind == StmtKind::Step) {
      if (type != ValueType::Int && type != ValueType::Float) fail(stmt.pos, stmt.op + " works on an int or a float");
      const Val current = readTarget(t);
      const Val one = type == ValueType::Int ? scalarVal(ValueType::Int, Ki(1)) : scalarVal(ValueType::Float, Kf(1.0f));
      value = arithmetic(stmt.op == "++" ? "+" : "-", current, one, stmt.pos);
    } else if (stmt.op == "=") {
      value = evaluate(*stmt.expr, type);
    } else {
      const Val right = evaluate(*stmt.expr);
      value = arithmetic(stmt.op.substr(0, 1), readTarget(t), right, stmt.pos);
    }
    if (type == ValueType::Style) fail(stmt.pos, "cannot assign a style; use set_style");
    writeTarget(t, convert(value, type, stmt.pos, "the value of " + stmt.name));
  }

  ExitInfo ifStatement(const Stmt &stmt) {
    const Val cond = boolScalar(evaluate(*stmt.expr), stmt.expr->pos, "a condition");
    if (cond.l[0].k) {
      if (cond.l[0].bits != 0) return block(stmt.body);
      if (stmt.elseBranch) return statement(*stmt.elseBranch);
      return {};
    }
    const int c = stableReg(cond);
    const size_t push = pushMask(c);
    const ExitInfo whenTrue = block(stmt.body);
    ExitInfo whenFalse;
    size_t last = push;
    if (stmt.elseBranch) {
      last = elseMask(push, c);
      whenFalse = statement(*stmt.elseBranch);
    }
    popMask(last);
    ExitInfo e;
    e.ret = whenTrue.ret || whenFalse.ret;
    e.brk = whenTrue.brk || whenFalse.brk;
    e.cont = whenTrue.cont || whenFalse.cont;
    e.always = stmt.elseBranch && whenTrue.always && whenFalse.always;
    return e;
  }

  // Timeline counts are ints made of constants and uniforms only
  void checkStaticCount(const Expr &expr) {
    switch (expr.kind) {
    case ExprKind::Ident: {
      const Symbol *symbol = lookup(expr.text);
      if (!symbol || (symbol->kind != SymKind::Const && symbol->kind != SymKind::Uniform && symbol->kind != SymKind::Counter))
        fail(expr.pos, "a timeline count is made of constants and uniforms only");
      return;
    }
    case ExprKind::Call:
      if (m_functions.contains(expr.text) || expr.text.starts_with("rand") || expr.text.starts_with("emit") ||
          expr.text == "set_style")
        fail(expr.pos, "a timeline count is made of constants and uniforms only");
      break;
    default: break;
    }
    for (const ExprPtr &arg : expr.args) checkStaticCount(*arg);
  }

  ExitInfo timeline(const Stmt &stmt) {
    if (!frame()->isHook) fail(stmt.pos, stmt.name + " is only allowed in hooks, not in helpers");
    const bool isEvery = stmt.name == "every";
    const size_t most = stmt.name == "between" || isEvery ? 2 : 1;
    const size_t least = stmt.name == "between" ? 2 : 1;
    if (stmt.args.size() < least || stmt.args.size() > most)
      fail(stmt.pos, stmt.name + (least == 2 ? " takes two counts" : most == 2 ? " takes one or two counts" : " takes one count"));
    std::vector<L> counts;
    for (const ExprPtr &arg : stmt.args) {
      checkStaticCount(*arg);
      counts.push_back(intScalar(evaluate(*arg), arg->pos, "a timeline count").l[0]);
    }
    if (isEvery && counts[0].k && static_cast<int32_t>(counts[0].bits) <= 0) fail(stmt.args[0]->pos, "every needs a count above 0");
    const int age = newReg();
    emit({Op::LoadCol, r16(age), 0, 0, 0, static_cast<uint32_t>(col(Column::Age))});
    m_program.reads[col(Column::Age)] = true;
    const L a = R(age);
    L cond;
    if (stmt.name == "at") {
      cond = op(Op::IEq, a, counts[0]);
    } else if (stmt.name == "after") {
      cond = op(Op::ILe, counts[0], a);
    } else if (stmt.name == "between") {
      cond = op(Op::And, op(Op::ILe, counts[0], a), op(Op::ILt, a, counts[1]));
    } else {
      const L start = counts.size() > 1 ? counts[1] : Ki(0);
      const L since = op(Op::ISub, a, start);
      cond = op(Op::And, op(Op::ILt, Ki(0), counts[0]),
                op(Op::And, op(Op::ILe, start, a), op(Op::IEq, op(Op::IMod, since, counts[0]), Ki(0))));
    }
    const size_t push = pushMask(reg(cond));
    ExitInfo e = block(stmt.body);
    popMask(push);
    e.always = false;
    return e;
  }

  ExitInfo forStatement(const Stmt &stmt) {
    const auto constInt = [&](const Expr &expr, const char *what) {
      const Val v = evaluate(expr);
      if (v.type != ValueType::Int) fail(expr.pos, std::string(what) + " is an int");
      if (!v.isConst()) fail(expr.pos, std::string(what) + " must be constant");
      return static_cast<int32_t>(v.l[0].bits);
    };
    const int32_t start = constInt(*stmt.expr, "the loop start");
    const int32_t bound = constInt(*stmt.expr2, "the loop bound");
    int32_t step = 1;
    if (stmt.swizzle == "--") step = -1;
    if (stmt.expr3) {
      step = constInt(*stmt.expr3, "the loop step");
      if (stmt.swizzle == "-=") step = -step;
    }
    std::vector<int32_t> values;
    for (int64_t i = start;; i += step) {
      const bool inside = stmt.op == "<" ? i < bound : stmt.op == "<=" ? i <= bound : stmt.op == ">" ? i > bound : i >= bound;
      if (!inside) break;
      if (values.size() >= static_cast<size_t>(maxLoopTurns) || step == 0)
        fail(stmt.pos, "a for runs at most " + std::to_string(maxLoopTurns) + " turns");
      values.push_back(static_cast<int32_t>(i));
    }
    Frame &f = *frame();
    LoopCtx loop;
    if (containsLoopExit(stmt.body, StmtKind::Break)) {
      loop.broken = newReg();
      emit({Op::Const, r16(loop.broken), 0, 0, 0, 0});
    }
    if (containsLoopExit(stmt.body, StmtKind::Continue)) loop.continued = newReg();
    f.loops.push_back(loop);
    ExitInfo result;
    std::vector<size_t> guards;
    try {
      for (size_t turn = 0; turn < values.size(); ++turn) {
        if (loop.continued >= 0) emit({Op::Const, r16(loop.continued), 0, 0, 0, 0});
        frame()->scopes.emplace_back();
        Symbol counter{SymKind::Counter, ValueType::Int, scalarVal(ValueType::Int, Ki(values[turn]))};
        declareLocal(stmt.name, counter, stmt.pos);
        ExitInfo e;
        try {
          e = block(stmt.body);
        } catch (...) {
          frame()->scopes.pop_back();
          throw;
        }
        frame()->scopes.pop_back();
        result.ret |= e.ret;
        if (e.always && !e.cont) {
          // Every lane broke out or returned
          result.always = e.ret && !e.brk;
          break;
        }
        if ((e.brk || e.ret) && turn + 1 < values.size()) {
          ExitInfo stop;
          stop.brk = e.brk;
          stop.ret = e.ret;
          const int cond = alive(stop);
          if (cond >= 0) guards.push_back(pushMask(cond));
        }
      }
    } catch (...) {
      for (auto guard = guards.rbegin(); guard != guards.rend(); ++guard) popMask(*guard);
      frame()->loops.pop_back();
      throw;
    }
    for (auto guard = guards.rbegin(); guard != guards.rend(); ++guard) popMask(*guard);
    frame()->loops.pop_back();
    if (result.always) result.ret = true;
    return result;
  }

  ExitInfo returnStatement(const Stmt &stmt) {
    Frame &f = *frame();
    if (f.retType == ValueType::Void) {
      if (stmt.expr) fail(stmt.pos, f.isHook ? "a hook returns no value" : f.function->name + " returns no value");
    } else if (!stmt.expr) {
      fail(stmt.pos, f.function->name + " returns a " + typeName(f.retType));
    }
    Val value;
    if (stmt.expr) {
      try {
        value = convert(evaluate(*stmt.expr), f.retType, stmt.expr->pos, "the returned value");
      } catch (const CompileError &) {
        // The call still has a value, so its caller reports nothing more
        Frame &top = *frame();
        Val zero;
        zero.type = top.retType;
        for (int lane = 0; lane < zero.lanes(); ++lane) zero.l[lane] = K(0);
        top.result = zero;
        throw;
      }
    }
    Frame &top = *frame();
    if (top.returned >= 0) {
      for (int lane = 0; lane < value.lanes(); ++lane)
        emit({Op::Store, r16(top.retRegs[lane]), r16(reg(value.l[lane])), 0, 0, 0});
      emit({Op::Store, r16(top.returned), r16(reg(K(1))), 0, 0, 0});
    } else if (stmt.expr) {
      // The final return: its value is the call's value; a variable is copied so it stays fixed
      Val result;
      result.type = value.type;
      for (int lane = 0; lane < value.lanes(); ++lane) {
        if (value.named && !value.l[lane].k) {
          const int r = newReg();
          emit({Op::Mov, r16(r), r16(value.l[lane].reg), 0, 0, 0});
          result.l[lane] = R(r);
        } else {
          result.l[lane] = value.l[lane];
        }
      }
      top.result = result;
    }
    ExitInfo e;
    e.ret = top.returned >= 0;
    e.always = true;
    return e;
  }

  // ----------------------------------------------------------------------------------------------------------------- hooks

  void resetCode() {
    m_code.clear();
    m_nextReg = 0;
    m_depth = 0;
    m_maxDepth = 0;
  }

  void compileHook(const Function &function, const Hook hook) {
    resetCode();
    m_frames.emplace_back();
    Frame &f = m_frames.back();
    f.function = &function;
    f.isHook = true;
    f.scopes.emplace_back();
    try {
      if (needsReturnFlag(function.body)) {
        f.returned = newReg();
        emit({Op::Const, r16(f.returned), 0, 0, 0, 0});
      }
      block(function.body, false);
    } catch (const CompileError &error) {
      report(error);
    }
    m_frames.clear();
    HookCode &code = m_program.hooks[static_cast<size_t>(hook)];
    code.present = true;
    if (!allocate(code, function)) return;
  }

  void checkHelper(const Function &function) {
    // Nothing a check compiles is kept: its emits, style names and self-emit checks are dropped afterwards
    const size_t emits = m_program.emits.size();
    const size_t styles = m_program.styleNames.size();
    const size_t selfEmits = m_selfEmits.size();
    resetCode();
    // A frame for the parameters' scope; the helper runs as if called
    m_frames.emplace_back();
    m_frames.back().isHook = true; // a dummy outer frame: only holds no names
    std::vector<Val> values;
    for (const Param &param : function.params) {
      Val v;
      v.type = param.type;
      for (int lane = 0; lane < laneCount(param.type); ++lane) {
        const int r = newReg();
        emit({Op::Const, r16(r), 0, 0, 0, 0});
        v.l[lane] = R(r);
      }
      values.push_back(v);
    }
    try {
      inlineBody(function, values);
    } catch (const CompileError &error) {
      report(error);
    }
    m_frames.clear();
    resetCode();
    m_program.emits.resize(emits);
    m_program.styleNames.resize(styles);
    m_selfEmits.resize(selfEmits);
  }

  // Register allocation: a linear scan over the straight-line code. Masked regions only skip forward, so a register's live
  // range is from its first to its last mention.
  template <typename Fn> static void forEachReg(Instr &in, std::vector<EmitDesc> &emits, Fn &&fn) {
    switch (in.op) {
    case Op::Const:
    case Op::LoadCol:
    case Op::LoadState:
    case Op::LoadUniform:
    case Op::LoadGroupUniform:
    case Op::LoadGlobal:
    case Op::LoadStyle: fn(in.a); break;
    case Op::Mov:
    case Op::Store:
    case Op::Rand:
      fn(in.a);
      fn(in.b);
      break;
    case Op::StoreCol:
    case Op::StoreState: fn(in.b); break;
    case Op::NearestEnemy:
      fn(in.a);
      fn(in.b);
      fn(in.c);
      fn(in.d);
      break;
    case Op::MaskPush:
    case Op::MaskElse: fn(in.a); break;
    case Op::MaskPop:
    case Op::SyncPolar:
    case Op::SyncCartesian: break;
    case Op::Emit: {
      EmitDesc &desc = emits[in.imm];
      fn(desc.style);
      fn(desc.x);
      fn(desc.y);
      fn(desc.speed);
      fn(desc.angle);
      fn(desc.count);
      if (desc.shape) fn(desc.arc);
      for (int i = 0; i < desc.uniformLanes; ++i) fn(desc.uniformRegs[i]);
      break;
    }
    default: {
      fn(in.a);
      const int arity = eval::pureArity(in.op);
      fn(in.b);
      if (arity >= 2) fn(in.c);
      if (arity >= 3) fn(in.d);
      break;
    }
    }
  }

  bool allocate(HookCode &code, const Function &function) {
    if (m_code.size() > static_cast<size_t>(maxInstructionsPerHook)) {
      report({function.pos, "the hook " + function.name + " needs " + std::to_string(m_code.size()) + " instructions; the limit is " +
                              std::to_string(maxInstructionsPerHook)});
      return false;
    }
    std::vector<int> first(static_cast<size_t>(m_nextReg), -1);
    std::vector<int> last(static_cast<size_t>(m_nextReg), -1);
    for (size_t i = 0; i < m_code.size(); ++i) {
      forEachReg(m_code[i], m_program.emits, [&](const uint16_t r) {
        if (first[r] < 0) first[r] = static_cast<int>(i);
        last[r] = static_cast<int>(i);
      });
    }
    std::vector<int> order;
    for (int r = 0; r < m_nextReg; ++r)
      if (first[r] >= 0) order.push_back(r);
    std::ranges::stable_sort(order, [&](const int x, const int y) { return first[x] < first[y]; });
    std::vector<int> physical(static_cast<size_t>(m_nextReg), 0);
    std::vector<int> freeUntil; // per physical register: the last instruction of its current occupant
    int used = 0;
    for (const int r : order) {
      int chosen = -1;
      for (int p = 0; p < static_cast<int>(freeUntil.size()); ++p) {
        if (freeUntil[p] < first[r]) {
          chosen = p;
          break;
        }
      }
      if (chosen < 0) {
        chosen = static_cast<int>(freeUntil.size());
        freeUntil.push_back(0);
      }
      freeUntil[chosen] = last[r];
      physical[r] = chosen;
      used = std::max(used, chosen + 1);
    }
    if (used > maxRegisters) {
      report({function.pos, "the hook " + function.name + " needs " + std::to_string(used) + " registers; the limit is " +
                              std::to_string(maxRegisters)});
      return false;
    }
    std::set<uint32_t> remapped;
    for (Instr &in : m_code) {
      if (in.op == Op::Emit) {
        if (!remapped.insert(in.imm).second) continue;
      }
      forEachReg(in, m_program.emits, [&](uint16_t &r) { r = static_cast<uint16_t>(physical[r]); });
    }
    code.code = m_code;
    code.registers = used;
    code.maskDepth = m_maxDepth;
    return true;
  }

  void finish() {
    // Emits of `self` with uniforms are checked here, where every uniform is known
    for (const auto &[index, pos] : m_selfEmits) {
      EmitDesc &desc = m_program.emits[index];
      try {
        std::vector<const UniformInfo *> batch;
        for (const UniformInfo &u : m_program.uniforms)
          if (!u.group) batch.push_back(&u);
        if (desc.uniformCount > batch.size())
          fail(pos, "the emit sets " + std::to_string(desc.uniformCount) + " uniforms; the program has " +
                      std::to_string(batch.size()) + " batch uniforms");
        int lane = 0;
        for (int i = 0; i < desc.uniformCount; ++i) {
          const ValueType given = desc.uniformTypes[i];
          const ValueType wanted = batch[i]->type;
          if (given == ValueType::Int && wanted == ValueType::Float) {
            desc.intToFloatLanes |= static_cast<uint16_t>(1u << lane);
          } else if (given != wanted) {
            fail(pos, "the uniform " + batch[i]->name + " is " + typeName(wanted) + ", not " + typeName(given));
          }
          lane += laneCount(given);
        }
      } catch (const CompileError &error) {
        report(error);
      }
    }
  }

  const ast::Program &m_tree;
  CompiledProgram m_program;
  std::vector<CompileError> m_errors;
  std::unordered_map<std::string, Symbol> m_globals;
  std::unordered_map<std::string, const Function *> m_functions;
  std::unordered_set<std::string> m_inlined;
  std::vector<const Function *> m_callStack;
  std::vector<Frame> m_frames;
  std::vector<Pos> m_childLines;
  std::set<int32_t> m_usedChildren;
  std::vector<std::pair<size_t, Pos>> m_selfEmits;
  std::vector<Instr> m_code;
  int m_nextReg = 0;
  int m_depth = 0;
  int m_maxDepth = 0;
  Pos m_currentPos;
};

uint64_t fnv(uint64_t hash, const void *data, const size_t size) {
  const auto *bytes = static_cast<const unsigned char *>(data);
  for (size_t i = 0; i < size; ++i) {
    hash ^= bytes[i];
    hash *= 0x100000001B3ull;
  }
  return hash;
}

template <typename T> uint64_t fnvValue(const uint64_t hash, const T &value) { return fnv(hash, &value, sizeof value); }

uint64_t fnvString(uint64_t hash, const std::string &text) {
  hash = fnvValue(hash, static_cast<uint32_t>(text.size()));
  return fnv(hash, text.data(), text.size());
}

uint64_t hashProgram(const CompiledProgram &program) {
  uint64_t h = 0xCBF29CE484222325ull;
  h = fnvValue(h, static_cast<uint8_t>(program.kind));
  for (const HookCode &hook : program.hooks) {
    h = fnvValue(h, static_cast<uint8_t>(hook.present));
    h = fnvValue(h, static_cast<uint32_t>(hook.code.size()));
    for (const Instr &in : hook.code) {
      h = fnvValue(h, static_cast<uint8_t>(in.op));
      for (const uint16_t r : {in.a, in.b, in.c, in.d}) h = fnvValue(h, r);
      h = fnvValue(h, in.imm);
    }
  }
  for (const UniformInfo &u : program.uniforms) {
    h = fnvString(h, u.name);
    h = fnvValue(h, static_cast<uint8_t>(u.type));
    h = fnvValue(h, static_cast<uint8_t>(u.group));
    for (const uint32_t bits : u.defaults) h = fnvValue(h, bits);
    h = fnvValue(h, u.defaultStyle);
  }
  h = fnvValue(h, program.stateSlots);
  for (const std::string &style : program.styleNames) h = fnvString(h, style);
  for (const ChildProgram &child : program.children) h = fnvString(h, child.path);
  for (const EmitDesc &e : program.emits) {
    for (const uint16_t r : {e.style, e.x, e.y, e.speed, e.angle, e.count, e.arc}) h = fnvValue(h, r);
    h = fnvValue(h, static_cast<uint8_t>(e.shape));
    h = fnvValue(h, e.program);
    h = fnvValue(h, e.uniformLanes);
    for (int i = 0; i < e.uniformLanes; ++i) h = fnvValue(h, e.uniformRegs[i]);
  }
  h = fnvValue(h, program.emitLimit);
  return h;
}
} // namespace

std::optional<CompiledProgram> compileProgram(const std::string_view source, const std::string &path,
                                              std::vector<Diagnostic> &errors) {
  std::vector<ParseError> syntax;
  const ast::Program tree = ast::parse(source, syntax);
  std::vector<CompileError> found;
  for (const ParseError &error : syntax) found.push_back({error.pos, error.message});
  std::optional<CompiledProgram> result;
  if (syntax.empty()) {
    Compiler compiler(tree, path);
    compiler.run();
    found = std::move(compiler.errors());
    if (found.empty()) {
      result = std::move(compiler.program());
      result->hash = hashProgram(*result);
    }
  }
  // Inlining reports a helper's mistake once per call: keep the first of each
  std::set<std::tuple<int, int, std::string>> seen;
  std::ranges::stable_sort(found, [](const CompileError &x, const CompileError &y) {
    return std::tie(x.pos.line, x.pos.column) < std::tie(y.pos.line, y.pos.column);
  });
  for (const CompileError &error : found) {
    if (!seen.insert({error.pos.line, error.pos.column, error.message}).second) continue;
    errors.push_back({path, error.pos.line, error.pos.column, error.message});
  }
  if (!errors.empty() && result) result.reset();
  return result;
}
} // namespace danmakufu::bullet
