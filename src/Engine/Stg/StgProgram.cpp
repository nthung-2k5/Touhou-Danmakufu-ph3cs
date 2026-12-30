#include "Stg/StgProgram.hpp"

#include "Core/Log.hpp"
#include "Engine.hpp"
#include "DebugUi/ScriptErrorOverlay.hpp"
#include "Stg/StgFire.hpp"
#include "Stg/StgShot.hpp"
#include "Stg/StgStageController.hpp"

#include "BulletProgram/Compiler.hpp"
#include "BulletProgram/Random.hpp"

#include <bit>
#include <cmath>
#include <format>
#include <numbers>

#include "File/FileManager.hpp"
#include "Scripting/ScriptWorld.hpp"

using namespace danmakufu;
using namespace danmakufu::stg;
using bullet::Column;

namespace {
constexpr double radToDeg = 180.0 / std::numbers::pi;
constexpr double degToRad = std::numbers::pi / 180.0;

uint32_t fbits(const float value) { return std::bit_cast<uint32_t>(value); }
float bitsf(const uint32_t bits) { return std::bit_cast<float>(bits); }
uint32_t ibits(const int32_t value) { return static_cast<uint32_t>(value); }
int32_t bitsi(const uint32_t bits) { return static_cast<int32_t>(bits); }

constexpr size_t col(const Column c) { return static_cast<size_t>(c); }

// A uniform value from a script (doubles) in the lanes of its type
void toLanes(const bullet::ValueType type, const double *values, const int count, uint32_t *out) {
  for (int lane = 0; lane < bullet::laneCount(type); ++lane) {
    const double v = lane < count ? values[lane] : 0.0;
    switch (type) {
    case bullet::ValueType::Int:
    case bullet::ValueType::Style: out[lane] = ibits(static_cast<int32_t>(v)); break;
    case bullet::ValueType::Bool: out[lane] = v != 0 ? 1u : 0u; break;
    default: out[lane] = fbits(static_cast<float>(v)); break;
    }
  }
}

uint64_t nextSerial() {
  static uint64_t serial = 0;
  return ++serial;
}
} // namespace

// ------------------------------------------------------------------------------------------------------------- catalog

ProgramCatalog &danmakufu::stg::programCatalog() { return engine().scriptWorld().programs(); }


Option<int32_t> ProgramCatalog::style(const String &name) const {
  if (const auto found = mStyles.find(name); found != mStyles.end()) return found->second;
  // A number is an id as it is
  if (!name.empty() && std::ranges::all_of(name, [](const char c) { return c >= '0' && c <= '9'; })) return std::stoi(name);
  return std::nullopt;
}

int32_t ProgramCatalog::finish(const Option<int> id, const Vec<bullet::Diagnostic> &errors, const String &what) {
  if (id) {
    mLastErrors.clear();
    return *id;
  }
  mLastErrors.clear();
  for (const bullet::Diagnostic &error : errors) {
    if (!mLastErrors.empty()) mLastErrors += '\n';
    mLastErrors += error.format();
  }
  if (mLastErrors.empty()) mLastErrors = what + ": does not compile";
  DNH_LOG_ERROR("bullet program {}:\n{}", what, mLastErrors);
  return -1;
}

int32_t ProgramCatalog::load(const String &path) {
  Vec<bullet::Diagnostic> errors;
  const Option<int> id = mLibrary.load(path, errors);
  return finish(id, errors, path);
}

namespace {
bool gIgnoreReplayHash = false;

std::optional<std::string> readProgramFile(const std::string &path) {
  const Rc<Stream> stream = engine().files().getFileStream(path);
  if (!stream) return std::nullopt;
  Vec<byte> buffer(stream->length());
  stream->read(buffer);
  return std::string(reinterpret_cast<const char *>(buffer.data()), buffer.size());
}
} // namespace

ProgramCatalog::ProgramCatalog() : mLibrary([](const std::string &path) { return readProgramFile(path); }, "") {}

void ProgramCatalog::parseOptions(const Vec<String> &args) {
  for (const String &arg : args) {
    if (arg == "--replay-ignore-program-hash") gIgnoreReplayHash = true;
  }
}

bool ProgramCatalog::ignoreReplayHash() { return gIgnoreReplayHash; }

String ProgramCatalog::recordLine(const int32_t id) const {
  const bullet::CompiledProgram &code = mLibrary.program(id);
  return std::format("{:016x} {}", code.hash, code.path);
}

void ProgramCatalog::replayStart(const int32_t mode) {
  mReplayMode = mode;
  mDriftReported.clear();
  if (mode == 1) mUsed.clear();
  if (mode != 2) mExpect.reset();
}

String ProgramCatalog::replayRecord() const {
  String record;
  for (const String &line : mUsed) record += line + '\n';
  return record;
}

void ProgramCatalog::noteBound(const int32_t id) {
  if (id == mMotionPreset) return; // the preset is the engine's own movement, exact whatever the compiler does
  if (mReplayMode == 1) {
    mUsed.insert(recordLine(id));
  } else if (mReplayMode == 2 && mExpect) {
    String line = recordLine(id);
    if (mExpect->contains(line) || mDriftReported.contains(line)) return;
    const String text = std::format(
      "This replay may drift: its bullets run the program {}, which is not the one it was recorded with",
      mLibrary.program(id).path
    );
    DNH_LOG_WARNING("{}", text);
    engine().errorOverlay().report(text);
    mDriftReported.insert(MOVE(line));
  }
}

void ProgramCatalog::warnDroppedChanges(const int32_t id) {
  if (id < 0 || static_cast<size_t>(id) >= mLibrary.size() || !mWarnedChanges.insert(id).second) return;
  DNH_LOG_WARNING(
    "bullet program {}: bullets fired with it take only the start of their motion; its later changes (:after) are ignored, "
    "since the program moves them",
    mLibrary.program(id).path
  );
}

String ProgramCatalog::checkReplay(const Option<String> &record, const String &stage, const bool expect) {
  if (expect) mExpect.reset();
  if (!record) return {};

  std::set<String> lines;
  String problem;
  size_t start = 0;
  while (start < record->size()) {
    size_t end = record->find('\n', start);
    if (end == String::npos) end = record->size();
    const String line = record->substr(start, end - start);
    start = end + 1;
    if (line.empty()) continue;
    lines.insert(line);

    const size_t space = line.find(' ');
    if (space == String::npos) continue;
    const String path = line.substr(space + 1);
    if (!problem.empty() || path.starts_with('<')) continue; // inline programs are checked as they are bound

    const std::optional<std::string> source = readProgramFile(path);
    if (!source) {
      problem = std::format("the bullet program {} it was recorded with is missing", path);
      continue;
    }
    Vec<bullet::Diagnostic> errors;
    const std::optional<bullet::CompiledProgram> now = bullet::compileProgram(*source, path, errors);
    if (!now) {
      problem = std::format("the bullet program {} it was recorded with no longer compiles", path);
    } else if (std::format("{:016x} {}", now->hash, path) != line) {
      problem = std::format("the bullet program {} has changed since it was recorded", path);
    }
  }
  if (expect) mExpect = MOVE(lines);
  if (problem.empty()) return {};

  if (gIgnoreReplayHash) {
    const String text = std::format("This replay of {} may drift: {} (playing anyway: --replay-ignore-program-hash)", stage, problem);
    DNH_LOG_WARNING("{}", text);
    engine().errorOverlay().report(text);
    return {};
  }
  String text = std::format("The replay of {} cannot be played: {}. (--replay-ignore-program-hash plays it anyway)", stage, problem);
  DNH_LOG_ERROR("{}", text);
  engine().errorOverlay().report(text);
  return text;
}

int32_t ProgramCatalog::motionPreset() {
  if (mMotionPreset < 0) mMotionPreset = source(motionPresetSource);
  return mMotionPreset;
}

int32_t ProgramCatalog::source(const String &text) {
  Vec<bullet::Diagnostic> errors;
  const Option<int> id = mLibrary.loadSource(text, errors);
  return finish(id, errors, "<inline>");
}

// -------------------------------------------------------------------------------------------------------------- runner

struct ProgramRunner::Program {
  int32_t id = -1;
  const bullet::CompiledProgram *code = nullptr;
  Vec<int32_t> styles;
  bool stepHooks = false;    // spawn() or update(): runs in the programs step
  bool collideHooks = false; // graze() or leave(): runs after collision
  bool preset = false;       // the Motion preset

  // The shots, in the order they were bound: (object id, the binding's serial)
  struct Entry {
    int32_t object;
    uint64_t serial;
    int32_t batch;
  };
  Vec<Entry> shots;

  // Batch uniforms: one row per batch, freed when its last bullet goes
  Vec<uint32_t> batchTable;
  Vec<int32_t> batchRefs;
  Vec<int32_t> freeBatches;

  // Group uniforms: one row per group its bullets are in, rebuilt when the group's values change
  Vec<uint32_t> groupTable;
  struct GroupRow {
    int32_t row;
    uint64_t version;
  };
  std::map<int32_t, GroupRow> groupRows;

  // Scratch columns
  Array<Vec<uint32_t>, bullet::columnCount> columns;
  Array<Vec<uint32_t>, bullet::columnCount> before;
  Vec<Vec<uint32_t>> state;
  Vec<uint32_t *> statePointers;
  Vec<uint16_t> emitted;

  int32_t newBatch() {
    const size_t slots = static_cast<size_t>(std::max(code->batchSlots, 1));
    int32_t row;
    if (!freeBatches.empty()) {
      row = freeBatches.back();
      freeBatches.pop_back();
    } else {
      row = static_cast<int32_t>(batchRefs.size());
      batchRefs.push_back(0);
      batchTable.resize(batchTable.size() + slots, 0);
    }
    std::fill_n(batchTable.begin() + static_cast<ptrdiff_t>(static_cast<size_t>(row) * slots), slots, 0u);
    return row;
  }

  uint32_t *batchRow(const int32_t row) {
    return batchTable.data() + static_cast<size_t>(row) * static_cast<size_t>(std::max(code->batchSlots, 1));
  }

  void release(const int32_t row) {
    if (row < 0 || static_cast<size_t>(row) >= batchRefs.size()) return;
    if (--batchRefs[static_cast<size_t>(row)] == 0) freeBatches.push_back(row);
  }
};

ProgramRunner::ProgramRunner() = default;
ProgramRunner::~ProgramRunner() = default;

ProgramRunner::Program &ProgramRunner::programSlot(const int32_t id) {
  if (const auto found = mProgramIndex.find(id); found != mProgramIndex.end()) return *mPrograms[found->second];
  auto program = std::make_unique<Program>();
  program->id = id;
  program->code = &programCatalog().library().program(id);
  const auto has = [&](const bullet::Hook hook) { return program->code->hook(hook).present; };
  program->stepHooks = has(bullet::Hook::Spawn) || has(bullet::Hook::Update);
  program->collideHooks = has(bullet::Hook::Graze) || has(bullet::Hook::Leave);
  program->preset = id == programCatalog().motionPreset();
  mProgramIndex[id] = mPrograms.size();
  mPrograms.push_back(MOVE(program));
  return *mPrograms.back();
}

int32_t ProgramRunner::newGroup() {
  const int32_t id = mNextGroup++;
  mGroups[id] = {};
  return id;
}

int32_t ProgramRunner::createGroup() { return newGroup(); }

void ProgramRunner::setGroupValue(const int32_t group, const String &name, const Vec<double> &values) {
  const auto found = mGroups.find(group);
  if (found == mGroups.end()) return;
  found->second.values[name] = values;
  ++found->second.version;
}

int32_t ProgramRunner::getGroupValue(const int32_t group, const String &name, double *out) const {
  const auto found = mGroups.find(group);
  if (found == mGroups.end()) return 0;
  const auto value = found->second.values.find(name);
  if (value == found->second.values.end()) return 0;
  const int32_t lanes = static_cast<int32_t>(std::min<size_t>(value->second.size(), 3));
  for (int32_t i = 0; i < lanes; ++i) out[i] = value->second[static_cast<size_t>(i)];
  return lanes;
}

namespace {
StgShotObject *liveShot(StgStageController &stage, const int32_t object, const uint64_t serial) {
  auto *shot = dynamic_cast<StgShotObject *>(stage.GetMainObjectManager()->GetObjectPointer(object));
  if (!shot || shot->IsDeleted()) return nullptr;
  ProgramBinding *binding = shot->GetProgram();
  return binding && binding->serial == serial ? shot : nullptr;
}
} // namespace

int32_t ProgramRunner::deleteGroup(StgStageController &stage, const int32_t group, const bool effect) {
  int32_t deleted = 0;
  for (const Box<Program> &program : mPrograms) {
    for (const Program::Entry &entry : program->shots) {
      StgShotObject *shot = liveShot(stage, entry.object, entry.serial);
      if (!shot || shot->GetProgram()->group != group) continue;
      if (effect) {
        shot->SetFadeDelete();
      } else {
        shot->DeleteImmediate();
      }
      ++deleted;
    }
  }
  return deleted;
}

int32_t ProgramRunner::groupCount(StgStageController &stage, const int32_t group) {
  int32_t count = 0;
  for (const Box<Program> &program : mPrograms) {
    for (const Program::Entry &entry : program->shots) {
      StgShotObject *shot = liveShot(stage, entry.object, entry.serial);
      if (shot && shot->GetProgram()->group == group) ++count;
    }
  }
  return count;
}

bool ProgramRunner::bind(StgStageController &stage, const int32_t programId, const int32_t group,
                         const Vec<FireUniform> &uniforms, const Vec<StgShotObject *> &shots, const float x, const float y) {
  return bindShots(stage, programId, group, uniforms, nullptr, shots, x, y);
}

bool ProgramRunner::bindShots(StgStageController &stage, const int32_t programId, int32_t group,
                              const Vec<FireUniform> &uniforms, const bullet::EmitRequest *emit,
                              const Vec<StgShotObject *> &shots, const float x, const float y) {
  bullet::ProgramLibrary &library = programCatalog().library();
  if (programId < 0 || static_cast<size_t>(programId) >= library.size()) {
    DNH_LOG_ERROR("fire: {} is not a loaded bullet program", programId);
    return false;
  }
  const bullet::CompiledProgram &code = library.program(programId);
  // A laser program drives straight and loose lasers, a motion program the other shots
  const bool laserProgram = code.kind == bullet::ProgramKind::Laser;
  for (StgShotObject *shot : shots) {
    if (dynamic_cast<StgCurveLaserObject *>(shot)) {
      DNH_LOG_ERROR("{}: curvy lasers do not run programs", code.path);
      return false;
    }
    if (laserProgram != (dynamic_cast<StgLaserObject *>(shot) != nullptr)) {
      DNH_LOG_ERROR("{}: a {} program drives {}", code.path, laserProgram ? "laser" : "motion",
                    laserProgram ? "straight and loose lasers" : "bullets, not lasers");
      return false;
    }
  }
  Program &program = programSlot(programId);
  if (program.styles.size() != code.styleNames.size()) {
    Vec<bullet::Diagnostic> errors;
    const auto resolver = [](const std::string &name) { return programCatalog().style(name); };
    const Option<Vec<int32_t>> styles = library.resolveStyles(programId, resolver, errors);
    if (!styles) {
      for (const bullet::Diagnostic &error : errors) DNH_LOG_ERROR("fire: {}", error.format());
      return false;
    }
    program.styles = *styles;
  }
  // A group of its own only where there are group uniforms to set
  if (group <= 0 || !mGroups.contains(group)) group = code.groupSlots > 0 ? newGroup() : 0;

  const int32_t row = program.newBatch();
  uint32_t *batch = program.batchRow(row);
  const int32_t firedStyle = shots.empty() ? 0 : shots.front()->GetShotDataID();
  code.fillDefaults(batch, false, program.styles, firedStyle);
  for (const FireUniform &uniform : uniforms) {
    if (uniform.index < 0 || static_cast<size_t>(uniform.index) >= code.uniforms.size()) continue;
    const bullet::UniformInfo &info = code.uniforms[static_cast<size_t>(uniform.index)];
    if (info.group) continue;
    toLanes(info.type, uniform.values.data(), uniform.lanes, batch + info.slot);
  }
  if (emit) code.applyEmitUniforms(batch, emit->uniformCount, emit->uniforms.data());

  const bool hasLeave = code.hook(bullet::Hook::Leave).present;
  const bool seeded = code.reads[static_cast<size_t>(Column::Seed)];
  RandProvider *rand = stage.GetStageInformation()->GetRandProvider().get();
  if (!shots.empty()) programCatalog().noteBound(programId);
  for (size_t i = 0; i < shots.size(); ++i) {
    StgShotObject *shot = shots[i];
    auto binding = std::make_unique<ProgramBinding>();
    binding->serial = nextSerial();
    binding->program = programId;
    binding->batch = row;
    binding->group = group;
    // A fire draws each bullet's SEED from the stage's generator; children replay from their parent's emit
    if (emit) {
      binding->seed = bullet::childSeed(emit->seed, static_cast<int32_t>(i));
    } else if (seeded) {
      binding->seed = static_cast<uint32_t>(rand->getInt());
    }
    binding->index = static_cast<int32_t>(i);
    binding->count = static_cast<int32_t>(shots.size());
    binding->originX = x;
    binding->originY = y;
    binding->hasLeave = hasLeave;
    if (auto *laser = dynamic_cast<StgLaserObject *>(shot)) {
      binding->laser = dynamic_cast<StgStraightLaserObject *>(shot) ? ProgramBinding::Laser::Straight : ProgramBinding::Laser::Loose;
      binding->length = static_cast<float>(laser->GetLength());
    }
    // The motion's later changes are the program's to make; the preset keeps them
    if (!program.preset) shot->ClearScheduledPatterns();
    program.shots.push_back({shot->GetObjectID(), binding->serial, row});
    ++program.batchRefs[static_cast<size_t>(row)];
    shot->SetProgram(MOVE(binding));
  }
  if (program.batchRefs[static_cast<size_t>(row)] == 0) program.freeBatches.push_back(row);
  return true;
}

// ----------------------------------------------------------------------------------------------------------- one hook

namespace {
// What a hook sees of the stage, taken once per step
struct Snapshot {
  Array<uint32_t, bullet::globalCount> globals{};
  Vec<float> enemies;
};

Snapshot takeSnapshot(StgStageController &stage) {
  Snapshot s;
  StgStageInformation *info = stage.GetStageInformation().get();
  s.globals[static_cast<size_t>(bullet::Global::Frame)] = ibits(static_cast<int32_t>(info->GetCurrentFrame()));
  const irect *frame = info->GetStgFrameRect();
  s.globals[static_cast<size_t>(bullet::Global::PlayfieldWidth)] = fbits(static_cast<float>(frame->size.x));
  s.globals[static_cast<size_t>(bullet::Global::PlayfieldHeight)] = fbits(static_cast<float>(frame->size.y));
  float px = 0;
  float py = 0;
  if (Rc<StgPlayerObject> player = stage.GetPlayerObject()) {
    px = static_cast<float>(player->position[0]);
    py = static_cast<float>(player->position[1]);
    s.globals[static_cast<size_t>(bullet::Global::PlayerAlive)] = player->GetState() == StgPlayerObject::STATE_NORMAL ? 1u : 0u;
  }
  s.globals[static_cast<size_t>(bullet::Global::PlayerX)] = fbits(px);
  s.globals[static_cast<size_t>(bullet::Global::PlayerY)] = fbits(py);
  float bx = px;
  float by = py;
  bool boss = false;
  for (const Rc<StgEnemyObject> &enemy : stage.GetEnemyManager()->GetEnemyList()) {
    if (!enemy || enemy->IsDeleted() || enemy->GetLife() <= 0) continue;
    const float ex = static_cast<float>(enemy->position[0]);
    const float ey = static_cast<float>(enemy->position[1]);
    s.enemies.push_back(ex);
    s.enemies.push_back(ey);
    if (!boss && dynamic_cast<StgEnemyBossObject *>(enemy.get())) {
      boss = true;
      bx = ex;
      by = ey;
    }
  }
  s.globals[static_cast<size_t>(bullet::Global::HasEnemy)] = s.enemies.empty() ? 0u : 1u;
  s.globals[static_cast<size_t>(bullet::Global::HasBoss)] = boss ? 1u : 0u;
  s.globals[static_cast<size_t>(bullet::Global::BossX)] = fbits(bx);
  s.globals[static_cast<size_t>(bullet::Global::BossY)] = fbits(by);
  return s;
}

thread_local const Snapshot *gSnapshot = nullptr;

enum class Pass : uint8_t { Normal, Leave };

StgMovePattern_Angle *anglePattern(StgShotObject &shot) {
  if (auto *angle = dynamic_cast<StgMovePattern_Angle *>(shot.GetPattern())) return angle;
  // Make one that keeps the current speed and heading (as ObjMove_SetSpeed does)
  const double speed = shot.GetSpeed();
  const double direction = shot.GetDirectionAngle();
  shot.SetSpeed(speed);
  shot.SetDirectionAngle(direction);
  return dynamic_cast<StgMovePattern_Angle *>(shot.GetPattern());
}
} // namespace

void ProgramRunner::runHook(StgStageController &stage, Program &program, const bullet::Hook hook, Vec<StgShotObject *> &shots) {
  const bullet::CompiledProgram &code = *program.code;
  const size_t n = shots.size();
  if (n == 0 || !code.hook(hook).present) return;
  const Pass pass = hook == bullet::Hook::Leave ? Pass::Leave : Pass::Normal;
  const uint32_t frame = stage.GetStageInformation()->GetCurrentFrame();

  // Group rows
  for (StgShotObject *shot : shots) {
    const int32_t group = shot->GetProgram()->group;
    const auto found = mGroups.find(group);
    const uint64_t version = found == mGroups.end() ? 0 : found->second.version;
    auto row = program.groupRows.find(group);
    if (row != program.groupRows.end() && row->second.version == version) continue;
    const size_t slots = static_cast<size_t>(std::max(code.groupSlots, 1));
    if (row == program.groupRows.end()) {
      row = program.groupRows.emplace(group, Program::GroupRow{static_cast<int32_t>(program.groupTable.size() / slots), 0}).first;
      program.groupTable.resize(program.groupTable.size() + slots, 0);
    }
    row->second.version = version;
    uint32_t *values = program.groupTable.data() + static_cast<size_t>(row->second.row) * slots;
    code.fillDefaults(values, true, program.styles, 0);
    if (found != mGroups.end()) {
      for (const bullet::UniformInfo &info : code.uniforms) {
        if (!info.group) continue;
        const auto value = found->second.values.find(info.name);
        if (value == found->second.values.end()) continue;
        toLanes(info.type, value->second.data(), static_cast<int>(value->second.size()), values + info.slot);
      }
    }
  }

  // Gather
  for (size_t c = 0; c < bullet::columnCount; ++c) program.columns[c].assign(n, 0);
  program.state.resize(static_cast<size_t>(code.stateSlots));
  program.statePointers.clear();
  for (Vec<uint32_t> &slot : program.state) {
    slot.assign(n, 0);
    program.statePointers.push_back(slot.data());
  }
  program.emitted.assign(n, 0);
  auto &cols = program.columns;
  for (size_t i = 0; i < n; ++i) {
    StgShotObject &shot = *shots[i];
    ProgramBinding &b = *shot.GetProgram();
    const StgMovePattern *pattern = shot.GetPattern();
    const auto *angle = dynamic_cast<const StgMovePattern_Angle *>(pattern);
    cols[col(Column::PositionX)][i] = fbits(static_cast<float>(shot.position[0]));
    cols[col(Column::PositionY)][i] = fbits(static_cast<float>(shot.position[1]));
    cols[col(Column::Speed)][i] = fbits(static_cast<float>(shot.GetSpeed()));
    cols[col(Column::Angle)][i] = fbits(static_cast<float>(shot.GetDirectionAngle() * radToDeg));
    cols[col(Column::VelocityX)][i] = fbits(pattern ? static_cast<float>(pattern->GetSpeedX()) : 0.0f);
    cols[col(Column::VelocityY)][i] = fbits(pattern ? static_cast<float>(pattern->GetSpeedY()) : 0.0f);
    if (b.cartesian) {
      cols[col(Column::Accel)][i] = fbits(b.accel);
      cols[col(Column::Turn)][i] = fbits(b.turn);
    } else if (angle) {
      cols[col(Column::Accel)][i] = fbits(static_cast<float>(angle->acceleration));
      cols[col(Column::Turn)][i] = fbits(static_cast<float>(angle->angularVelocity * radToDeg));
    }
    if (angle) cols[col(Column::MaxSpeed)][i] = fbits(static_cast<float>(angle->maxSpeed));
    cols[col(Column::MoveMode)][i] = b.cartesian ? 1u : 0u;
    const D3DCOLOR color = shot.GetColor();
    cols[col(Column::ColorR)][i] = fbits(static_cast<float>((color >> 16) & 0xff) / 255.0f);
    cols[col(Column::ColorG)][i] = fbits(static_cast<float>((color >> 8) & 0xff) / 255.0f);
    cols[col(Column::ColorB)][i] = fbits(static_cast<float>(color & 0xff) / 255.0f);
    cols[col(Column::Alpha)][i] = fbits(static_cast<float>((color >> 24) & 0xff) / 255.0f);
    cols[col(Column::Scale)][i] = fbits(shot.GetScale().x);
    if (auto *normal = dynamic_cast<StgNormalShotObject *>(&shot)) {
      cols[col(Column::Spin)][i] = fbits(static_cast<float>(normal->GetGraphicAngularVelocity() * radToDeg));
    }
    if (auto *laser = dynamic_cast<StgLaserObject *>(&shot)) {
      // The engine keeps whole pixels: LENGTH keeps its fraction unless a script changed the length meanwhile
      if (std::lround(b.length) != laser->GetLength()) b.length = static_cast<float>(laser->GetLength());
      cols[col(Column::Length)][i] = fbits(b.length);
      cols[col(Column::Width)][i] = fbits(static_cast<float>(laser->GetRenderWidth()));
      if (auto *straight = dynamic_cast<StgStraightLaserObject *>(laser)) {
        // A straight laser points by its own angle and turns by the program's TURN
        cols[col(Column::Angle)][i] = fbits(static_cast<float>(straight->GetLaserAngle() * radToDeg));
        cols[col(Column::Turn)][i] = fbits(b.turn);
        cols[col(Column::Grow)][i] = fbits(b.grow);
      }
      cols[col(Column::Warning)][i] = shot.GetDelay() > 0 ? 1u : 0u;
    }
    cols[col(Column::Grazeable)][i] = shot.IsGrazeable() ? 1u : 0u;
    cols[col(Column::Collides)][i] = shot.IsIntersectionEnable() ? 1u : 0u;
    cols[col(Column::Delete)][i] = pass == Pass::Leave ? 1u : 0u;
    cols[col(Column::Style)][i] = ibits(shot.GetShotDataID());
    cols[col(Column::Age)][i] = ibits(b.age);
    cols[col(Column::Index)][i] = ibits(b.index);
    cols[col(Column::Count)][i] = ibits(b.count);
    cols[col(Column::Seed)][i] = b.seed;
    cols[col(Column::OriginX)][i] = fbits(b.originX);
    cols[col(Column::OriginY)][i] = fbits(b.originY);
    cols[col(Column::BatchIndex)][i] = ibits(b.batch);
    cols[col(Column::GroupIndex)][i] = ibits(program.groupRows[b.group].row);
    for (int s = 0; s < code.stateSlots; ++s) program.state[static_cast<size_t>(s)][i] = b.state[static_cast<size_t>(s)];
    program.emitted[i] = b.emittedFrame == frame ? b.emitted : 0;
  }
  for (size_t c = 0; c < bullet::columnCount; ++c) program.before[c] = program.columns[c];

  // Run
  Vec<bullet::EmitRequest> emits;
  bullet::RunDiagnostics diagnostics;
  bullet::ExecContext context;
  context.count = n;
  for (size_t c = 0; c < bullet::columnCount; ++c) context.columns[c] = cols[c].data();
  context.state = program.statePointers;
  context.batchUniforms = program.batchTable.data();
  context.groupUniforms = program.groupTable.data();
  context.styles = program.styles;
  context.globals = gSnapshot->globals;
  context.enemies = gSnapshot->enemies;
  context.emitted = program.emitted.data();
  context.emits = &emits;
  context.diagnostics = &diagnostics;
  mVm.run(code, hook, context);
  mStats.droppedEmits += diagnostics.droppedEmits;

  // Scatter what changed
  const auto changed = [&](const Column c, const size_t i) { return cols[col(c)][i] != program.before[col(c)][i]; };
  for (size_t i = 0; i < n; ++i) {
    StgShotObject &shot = *shots[i];
    ProgramBinding &b = *shot.GetProgram();
    for (int s = 0; s < code.stateSlots; ++s) b.state[static_cast<size_t>(s)] = program.state[static_cast<size_t>(s)][i];
    b.emitted = program.emitted[i];
    b.emittedFrame = frame;

    if (changed(Column::PositionX, i) || changed(Column::PositionY, i)) {
      const float x = bitsf(cols[col(Column::PositionX)][i]);
      const float y = bitsf(cols[col(Column::PositionY)][i]);
      if (changed(Column::PositionX, i)) shot.position[0] = x;
      if (changed(Column::PositionY, i)) shot.position[1] = y;
      shot.SetX(static_cast<float>(shot.position[0]));
      shot.SetY(static_cast<float>(shot.position[1]));
    }

    auto *laser = dynamic_cast<StgLaserObject *>(&shot);
    auto *straight = dynamic_cast<StgStraightLaserObject *>(&shot);
    if (straight) {
      // A straight laser moves only by POSITION: its ANGLE is where it points, TURN and GROW act each frame
      if (changed(Column::Angle, i)) straight->SetLaserAngle(bitsf(cols[col(Column::Angle)][i]) * degToRad);
      if (changed(Column::Turn, i)) b.turn = bitsf(cols[col(Column::Turn)][i]);
      if (changed(Column::Grow, i)) b.grow = bitsf(cols[col(Column::Grow)][i]);
      if (changed(Column::Warning, i)) {
        b.warningHeld = cols[col(Column::Warning)][i] != 0;
        shot.SetDelay(b.warningHeld ? std::max(shot.GetDelay(), 2) : 0);
      }
    }
    if (laser) {
      if (changed(Column::Length, i)) {
        b.length = std::max(bitsf(cols[col(Column::Length)][i]), 0.0f);
        laser->SetLength(static_cast<int>(std::lround(b.length)));
      }
      if (changed(Column::Width, i)) {
        // The hitbox keeps its share of the drawn width
        const int before = laser->GetRenderWidth();
        const int hit = laser->GetIntersectionWidth();
        const float width = std::max(bitsf(cols[col(Column::Width)][i]), 0.0f);
        laser->SetRenderWidth(static_cast<int>(std::lround(width)));
        laser->SetIntersectionWidth(static_cast<int>(
          std::lround(before > 0 ? width * static_cast<float>(hit) / static_cast<float>(before) : width / 4.0f)));
      }
    }

    const bool velocity = !straight && (changed(Column::VelocityX, i) || changed(Column::VelocityY, i));
    const bool motion = !straight && (velocity || changed(Column::Speed, i) || changed(Column::Angle, i) ||
                                      changed(Column::Accel, i) || changed(Column::MaxSpeed, i) || changed(Column::Turn, i) ||
                                      changed(Column::MoveMode, i));
    if (motion) {
      StgMovePattern_Angle *angle = anglePattern(shot);
      const bool cartesian = cols[col(Column::MoveMode)][i] != 0;
      const bool modeChanged = cartesian != b.cartesian;
      b.cartesian = cartesian;
      if (angle) {
        if (velocity) {
          // A velocity is a speed and a heading on the engine's pattern
          const double vx = bitsf(cols[col(Column::VelocityX)][i]);
          const double vy = bitsf(cols[col(Column::VelocityY)][i]);
          angle->speed = std::hypot(vx, vy);
          if (vx != 0 || vy != 0) angle->SetDirectionAngle(std::atan2(vy, vx));
        } else {
          if (changed(Column::Speed, i)) angle->speed = bitsf(cols[col(Column::Speed)][i]);
          if (changed(Column::Angle, i)) angle->SetDirectionAngle(bitsf(cols[col(Column::Angle)][i]) * degToRad);
        }
        if (changed(Column::MaxSpeed, i)) angle->maxSpeed = bitsf(cols[col(Column::MaxSpeed)][i]);
        if (cartesian) {
          b.accel = bitsf(cols[col(Column::Accel)][i]);
          b.turn = bitsf(cols[col(Column::Turn)][i]);
          angle->acceleration = 0;
          angle->angularVelocity = 0;
        } else {
          if (changed(Column::Accel, i) || modeChanged) angle->acceleration = bitsf(cols[col(Column::Accel)][i]);
          if (changed(Column::Turn, i) || modeChanged) angle->angularVelocity = bitsf(cols[col(Column::Turn)][i]) * degToRad;
        }
      }
    }

    if (changed(Column::ColorR, i) || changed(Column::ColorG, i) || changed(Column::ColorB, i)) {
      const auto byte = [&](const Column c) {
        return static_cast<int>(std::lround(std::clamp(bitsf(cols[col(c)][i]), 0.0f, 1.0f) * 255.0f));
      };
      shot.SetColor(byte(Column::ColorR), byte(Column::ColorG), byte(Column::ColorB));
    }
    if (changed(Column::Alpha, i)) {
      shot.SetAlpha(static_cast<int>(std::lround(std::clamp(bitsf(cols[col(Column::Alpha)][i]), 0.0f, 1.0f) * 255.0f)));
    }
    if (changed(Column::Scale, i)) {
      const float scale = bitsf(cols[col(Column::Scale)][i]);
      shot.SetScaleX(scale);
      shot.SetScaleY(scale);
    }
    if (changed(Column::Spin, i)) {
      if (auto *normal = dynamic_cast<StgNormalShotObject *>(&shot)) {
        normal->SetGraphicAngularVelocity(bitsf(cols[col(Column::Spin)][i]) * degToRad);
      }
    }
    if (changed(Column::Grazeable, i)) shot.SetGrazeable(cols[col(Column::Grazeable)][i] != 0);
    if (changed(Column::Collides, i)) shot.SetIntersectionEnable(cols[col(Column::Collides)][i] != 0);
    if (changed(Column::Style, i)) {
      const int32_t style = bitsi(cols[col(Column::Style)][i]);
      if (shot._GetShotData(style)) {
        shot.SetShotDataID(style);
      } else {
        ++mStats.unknownStyles;
      }
    }

    const bool remove = cols[col(Column::Delete)][i] != 0;
    if (pass == Pass::Leave) {
      if (remove) {
        stage.GetMainObjectManager()->DeleteObject(&shot);
      } else {
        b.outside = true;
      }
    } else if (remove) {
      shot.SetFadeDelete();
    }
  }

  for (const bullet::EmitRequest &request : emits) {
    StgShotObject &parent = *shots[request.bullet];
    mEmits.push_back({program.id, parent.GetProgram()->group, parent.GetOwnerType(), request});
  }
}

// ------------------------------------------------------------------------------------------------------------- steps

namespace {
// What a straight laser does each frame that the engine has no place for: TURN, GROW, and a warning line held by WARNING
void stepStraightLaser(StgStraightLaserObject &laser, ProgramBinding &b) {
  if (b.turn != 0) laser.SetLaserAngle(laser.GetLaserAngle() + static_cast<double>(b.turn) * degToRad);
  if (b.grow != 0) {
    if (std::lround(b.length) != laser.GetLength()) b.length = static_cast<float>(laser.GetLength());
    b.length = std::max(b.length + b.grow, 0.0f);
    laser.SetLength(static_cast<int>(std::lround(b.length)));
  }
  // (the engine counts the delay down before the programs step: kept above 1, the line stays)
  if (b.warningHeld) laser.SetDelay(std::max(laser.GetDelay(), 2));
}
} // namespace

void ProgramRunner::runPrograms(StgStageController &stage) {
  if (mPrograms.empty()) return;
  const bool any = std::ranges::any_of(mPrograms, [](const Box<Program> &program) { return program->stepHooks; });
  const Snapshot snapshot = any ? takeSnapshot(stage) : Snapshot{};
  gSnapshot = &snapshot;
  mStats.bullets = 0;
  Vec<StgShotObject *> active;
  Vec<StgShotObject *> fresh;
  const uint32_t frame = stage.GetStageInformation()->GetCurrentFrame();
  for (const Box<Program> &slot : mPrograms) {
    Program &program = *slot;
    // The Motion preset (every bullet fired without a program) costs nothing per frame: its list is only tidied now and then
    if (program.preset && frame % 64 != 0) continue;
    active.clear();
    fresh.clear();
    // Drop the shots that are gone, keeping the order of the rest
    size_t write = 0;
    for (size_t read = 0; read < program.shots.size(); ++read) {
      const Program::Entry entry = program.shots[read];
      auto *shot = dynamic_cast<StgShotObject *>(stage.GetMainObjectManager()->GetObjectPointer(entry.object));
      ProgramBinding *binding = shot ? shot->GetProgram() : nullptr;
      const bool same = binding && binding->serial == entry.serial;
      if (!same || shot->IsDeleted()) {
        program.release(entry.batch); // the row is free once no bullet uses it
        continue;
      }
      program.shots[write++] = entry;
      if (binding->controlled) continue; // a script has it (takeControl): AGE and state wait for release
      // A straight laser's warning line is the program's too (WARNING); other shots start once their delay is over
      const bool straight = binding->laser == ProgramBinding::Laser::Straight;
      if ((shot->GetDelay() > 0 && !straight) || shot->IsFading()) continue;
      active.push_back(shot);
      if (!binding->spawned) {
        fresh.push_back(shot);
      } else if (straight) {
        stepStraightLaser(static_cast<StgStraightLaserObject &>(*shot), *binding);
      }
    }
    program.shots.resize(write);
    if (!program.preset) mStats.bullets += active.size();
    if (!program.stepHooks) continue;

    runHook(stage, program, bullet::Hook::Spawn, fresh);
    for (StgShotObject *shot : fresh) shot->GetProgram()->spawned = true;
    // A shot spawn() deleted does not run update()
    std::erase_if(active, [](StgShotObject *shot) { return shot->IsDeleted() || shot->IsFading(); });
    runHook(stage, program, bullet::Hook::Update, active);
    for (StgShotObject *shot : active) ++shot->GetProgram()->age;
  }
  gSnapshot = nullptr;
}

void ProgramRunner::afterCollision(StgStageController &stage) {
  if (std::ranges::none_of(mPrograms, [](const Box<Program> &program) { return program->collideHooks; })) {
    spawnEmits(stage);
    return;
  }
  const Snapshot snapshot = takeSnapshot(stage);
  gSnapshot = &snapshot;
  Vec<StgShotObject *> grazed;
  Vec<StgShotObject *> leaving;
  for (const Box<Program> &slot : mPrograms) {
    Program &program = *slot;
    if (!program.collideHooks) continue;
    grazed.clear();
    leaving.clear();
    for (const Program::Entry &entry : program.shots) {
      StgShotObject *shot = liveShot(stage, entry.object, entry.serial);
      if (!shot) continue;
      ProgramBinding &b = *shot->GetProgram();
      if (b.grazed && !b.controlled) grazed.push_back(shot);
      if (b.leaving && !b.controlled) leaving.push_back(shot);
      b.grazed = false;
      b.leaving = false;
    }
    runHook(stage, program, bullet::Hook::Graze, grazed);
    std::erase_if(leaving, [](StgShotObject *shot) { return shot->IsDeleted(); });
    runHook(stage, program, bullet::Hook::Leave, leaving);
  }
  gSnapshot = nullptr;
  spawnEmits(stage);
}

void ProgramRunner::spawnEmits(StgStageController &stage) {
  if (mEmits.empty()) return;
  bullet::ProgramLibrary &library = programCatalog().library();
  Vec<PendingEmit> emits = MOVE(mEmits);
  mEmits.clear();
  Vec<StgShotObject *> made;
  for (size_t e = 0; e < emits.size(); ++e) {
    const PendingEmit &pending = emits[e];
    const bullet::EmitRequest &request = pending.request;
    int32_t child = -1;
    if (request.program == bullet::programSelf) {
      child = pending.program;
    } else if (request.program >= 0) {
      const Vec<int> &children = library.childIds(pending.program);
      if (static_cast<size_t>(request.program) < children.size()) child = children[static_cast<size_t>(request.program)];
    }

    // A laser program's children are lasers: straight ones emitted at rest, loose ones moving at their speed. They start with
    // no length and no width, which their spawn() gives them.
    const bool laser = child >= 0 && library.program(child).kind == bullet::ProgramKind::Laser;
    made.clear();
    bool full = false;
    for (int32_t i = 0; i < request.count; ++i) {
      const float angle = bullet::emitAngle(request, i);
      const int32_t id =
        !laser                ? createShotA1(stage, request.x, request.y, request.speed, angle, request.style, 0, pending.owner)
        : request.speed == 0 ? createStraightLaserA1(stage, request.x, request.y, angle, 0, 0, 0, request.style, 0, pending.owner)
                              : createLooseLaserA1(stage, request.x, request.y, request.speed, angle, 0, 0, request.style, 0,
                                                   pending.owner);
      if (id < 0) {
        full = true;
        break;
      }
      made.push_back(dynamic_cast<StgShotObject *>(stage.GetMainObjectManager()->GetObjectPointer(id)));
    }
    if (full) {
      // The bullet cap: this emit's rest and every later one are dropped
      mStats.droppedEmits += static_cast<uint64_t>(request.count) - made.size();
      for (size_t later = e + 1; later < emits.size(); ++later) {
        mStats.droppedEmits += static_cast<uint64_t>(emits[later].request.count);
      }
    }
    if (child >= 0 && !made.empty()) bindShots(stage, child, pending.group, {}, &request, made, request.x, request.y);
    if (full) break;
  }
}
