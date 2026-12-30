#include "Stg/StgFire.hpp"

#include "Stg/StgStageController.hpp"

#include <cmath>
#include <format>
#include <numbers>
#include <utility>

using namespace danmakufu;
using namespace danmakufu::stg;

namespace {
// An enumerator as the double a fire record holds it as (C++20 deprecates comparing an enum with a double directly)
template <typename E> constexpr double number(E value) { return static_cast<double>(std::to_underlying(value)); }

bool fail(String *error, String message) {
  if (error) *error = MOVE(message);
  return false;
}

bool readValue(const double *at, FireValue &out) {
  const double mode = at[0];
  if (mode != number(FireValue::Constant) && mode != number(FireValue::Random) && mode != number(FireValue::Unset)) {
    return false;
  }
  out.mode = static_cast<FireValue::Mode>(static_cast<int>(mode));
  out.a = at[1];
  out.b = at[2];
  return std::isfinite(out.a) && std::isfinite(out.b);
}

bool readMotion(const double *at, FireMotion &out) {
  const double kind = at[0];
  if (kind < number(FireMotion::Linear) || kind > number(FireMotion::Change) || kind != std::floor(kind)) return false;
  out.kind = static_cast<FireMotion::Kind>(static_cast<int>(kind));
  out.frame = static_cast<int>(at[1]);
  out.aim = at[2] != 0;
  return out.frame >= 0 && readValue(at + 3, out.speed) && readValue(at + 6, out.angle) &&
         readValue(at + 9, out.acceleration) && readValue(at + 12, out.maxSpeed) && readValue(at + 15, out.angularVelocity);
}

// The value one bullet gets: a random range draws from the stage's generator (in [a, b], as Stg_Rand)
double sample(StgStageController &stage, const FireValue &value, const double fallback) {
  switch (value.mode) {
  case FireValue::Constant:
    return value.a;
  case FireValue::Random:
    return stage.GetStageInformation()->GetRandProvider()->getReal(value.a, value.b);
  case FireValue::Unset:
    break;
  }
  return fallback;
}

// A change as AddPatternA1 / AddPattern make it, the values drawn for this bullet. NO_CHANGE marks what is left as it is.
struct DrawnChange {
  const FireMotion *motion;
  double speed, angle, acceleration, maxSpeed, angularVelocity;
};

constexpr double NO_CHANGE = StgMovePattern::NO_CHANGE;

void addChange(StgMoveObject &object, StgStageController &stage, const DrawnChange &change) {
  const FireMotion &motion = *change.motion;
  auto pattern = std::make_unique<StgMovePattern_Angle>(&object);
  if (motion.kind == FireMotion::Reset) {
    // AddPatternA1
    pattern->AddCommand(StgMovePattern_Angle::SET_ZERO, 0);
    pattern->AddCommandChecked(StgMovePattern_Angle::SET_SPEED, change.speed);
    pattern->AddCommandChecked(StgMovePattern_Angle::SET_ANGLE, change.angle, Math::DegreeToRadian(change.angle));
  } else {
    // AddPattern
    pattern->AddCommandChecked(StgMovePattern_Angle::SET_SPEED, change.speed);
    pattern->AddCommandChecked(StgMovePattern_Angle::SET_ANGLE, change.angle, Math::DegreeToRadian(change.angle));
    pattern->AddCommandChecked(StgMovePattern_Angle::SET_ACCEL, change.acceleration);
    pattern->AddCommandChecked(StgMovePattern_Angle::SET_SPMAX, change.maxSpeed);
    pattern->AddCommandChecked(
      StgMovePattern_Angle::SET_AGVEL, change.angularVelocity, Math::DegreeToRadian(change.angularVelocity)
    );
  }
  if (motion.aim) {
    if (Rc<StgPlayerObject> player = stage.GetPlayerObject()) pattern->SetRelativeObject(player->GetObjectID());
  }
  object.AddPattern(static_cast<uint32_t>(motion.frame), MOVE(pattern));
}

template <class Shot> Rc<Shot> newShotOf(StgStageController &stage, int32_t &id) {
  id = -1;
  StgShotManager *shots = stage.GetShotManager();
  if (shots->GetShotCountAll() >= StgShotManager::SHOT_MAX) return nullptr;

  Rc<Shot> obj(new Shot(&stage));
  id = stage.GetMainObjectManager()->AddObject(obj);
  if (id < 0) return nullptr;

  shots->AddShot(obj);
  return obj;
}

Rc<StgNormalShotObject> newShot(StgStageController &stage, int32_t &id) { return newShotOf<StgNormalShotObject>(stage, id); }

void place(StgNormalShotObject &obj, float x, float y, float speed, float angle, int32_t shotDataId, int32_t delay,
           int32_t ownerType) {
  obj.SetX(x);
  obj.SetY(y);
  obj.SetSpeed(speed);
  obj.SetDirectionAngle(Math::DegreeToRadian(angle));
  obj.SetShotDataID(shotDataId);
  obj.SetDelay(delay);
  obj.SetOwnerType(ownerType);
}
} // namespace

bool FireSpec::parseProgram(const double *data, const int32_t count, int &program, int &group, Vec<FireUniform> &uniforms,
                            int &used, String *error) {
  if (!data || count < PROGRAM) return fail(error, "a bullet program section is too short");
  program = static_cast<int>(data[0]);
  group = static_cast<int>(data[1]);
  const int length = static_cast<int>(data[2]);
  if (length < 0 || PROGRAM + length > count) return fail(error, "a bullet description's uniforms are malformed");
  uniforms.clear();
  const double *at = data + PROGRAM;
  const double *end = at + length;
  while (at < end) {
    if (end - at < 2) return fail(error, "a bullet description's uniforms are malformed");
    FireUniform uniform;
    uniform.index = static_cast<int>(at[0]);
    uniform.lanes = static_cast<int>(at[1]);
    if (uniform.index < 0 || uniform.lanes < 1 || uniform.lanes > 3 || end - at < 2 + uniform.lanes) {
      return fail(error, "a bullet description's uniforms are malformed");
    }
    for (int i = 0; i < uniform.lanes; ++i) uniform.values[i] = at[2 + i];
    uniforms.push_back(uniform);
    at += 2 + uniform.lanes;
  }
  used = PROGRAM + length;
  return true;
}

bool FireSpec::parse(const double *data, const int32_t count, FireSpec &out, String *error) {
  if (!data || count < HEADER + MOTION) return fail(error, "a bullet description is too short");
  const int version = static_cast<int>(data[0]);
  if (version != 1 && version != VERSION) return fail(error, std::format("unknown bullet description version {}", data[0]));

  out = FireSpec{};
  int motions = HEADER;
  if (version == 2) {
    if (count < HEADER + PROGRAM + MOTION) return fail(error, "a bullet description is too short");
    int used = 0;
    if (!parseProgram(data + HEADER, count - HEADER, out.program, out.group, out.uniforms, used, error)) return false;
    motions = HEADER + used;
  }
  if (count - motions < MOTION || (count - motions) % MOTION != 0) {
    return fail(error, "a bullet description has a partial motion");
  }

  out.shotDataId = static_cast<int>(data[1]);
  out.delay = std::max(0, static_cast<int>(data[2]));
  out.ownerType = data[3] == 0 ? 0 : 1;

  const double shapeKind = data[4];
  if (shapeKind != number(FireShape::Single) && shapeKind != number(FireShape::Ring) &&
      shapeKind != number(FireShape::Spread)) {
    return fail(error, std::format("unknown bullet shape {}", shapeKind));
  }
  out.shape.kind = static_cast<FireShape::Kind>(static_cast<int>(shapeKind));
  out.shape.ways = static_cast<int>(data[5]);
  out.shape.arc = data[6];
  out.shape.angle = data[7];
  out.shape.radius = data[8];
  out.shape.stack = static_cast<int>(data[9]);
  out.shape.stackSpeed = data[10];
  if (out.shape.kind == FireShape::Single) out.shape.ways = 1;
  if (out.shape.ways < 1 || out.shape.ways > 4096) return fail(error, "a shape needs 1 to 4096 ways");
  if (out.shape.stack < 1 || out.shape.stack > 256) return fail(error, "a shape needs a stack of 1 to 256");
  for (int i = 6; i <= 10; ++i) {
    if (!std::isfinite(data[i])) return fail(error, "a shape number is not finite");
  }

  return parseMotion(data + motions, count - motions, out.start, out.changes, error);
}

bool FireSpec::parseMotion(const double *data, const int32_t count, FireMotion &start, Vec<FireMotion> &changes,
                           String *error) {
  if (!data || count < MOTION || count % MOTION != 0) return fail(error, "a motion is malformed");
  if (!readMotion(data, start) || (start.kind != FireMotion::Linear && start.kind != FireMotion::Accelerating)) {
    return fail(error, "a bullet's motion does not start as linear or accelerating");
  }
  const int later = count / MOTION - 1;
  if (later > MAX_CHANGES) return fail(error, std::format("a motion has at most {} later changes", MAX_CHANGES));
  changes.clear();
  for (int i = 0; i < later; ++i) {
    FireMotion change;
    if (!readMotion(data + MOTION * (i + 1), change) ||
        (change.kind != FireMotion::Reset && change.kind != FireMotion::Change)) {
      return fail(error, "a later change of a motion is malformed");
    }
    changes.push_back(change);
  }
  return true;
}

void danmakufu::stg::move(StgStageController &stage, StgMoveObject &object, const FireMotion &start,
                          const Vec<FireMotion> &changes) {
  // Drawn in the order a bullet draws them: the start's five numbers, then each change's
  const double speed = sample(stage, start.speed, 0);
  double angle = sample(stage, start.angle, 0);
  const double acceleration = sample(stage, start.acceleration, 0);
  const double maxSpeed = sample(stage, start.maxSpeed, 0);
  const double angularVelocity = sample(stage, start.angularVelocity, 0);
  Vec<DrawnChange> drawn;
  drawn.reserve(changes.size());
  for (const FireMotion &change : changes) {
    drawn.push_back({
      &change,
      sample(stage, change.speed, NO_CHANGE),
      sample(stage, change.angle, NO_CHANGE),
      sample(stage, change.acceleration, NO_CHANGE),
      sample(stage, change.maxSpeed, NO_CHANGE),
      sample(stage, change.angularVelocity, NO_CHANGE),
    });
  }

  if (start.aim) {
    if (Rc<StgPlayerObject> player = stage.GetPlayerObject()) {
      const double dy = static_cast<double>(player->GetPosition().y) - object.position[1];
      const double dx = static_cast<double>(player->GetPosition().x) - object.position[0];
      angle += std::atan2(dy, dx) * (180.0 / std::numbers::pi);
    }
  }

  // The start replaces the movement at once, from rest: speed and angle, and for an accelerating one the rest too
  auto pattern = std::make_unique<StgMovePattern_Angle>(&object);
  pattern->AddCommand(StgMovePattern_Angle::SET_ZERO, 0);
  pattern->AddCommand(StgMovePattern_Angle::SET_SPEED, speed);
  pattern->AddCommand(StgMovePattern_Angle::SET_ANGLE, Math::DegreeToRadian(angle));
  if (start.kind == FireMotion::Accelerating) {
    pattern->AddCommand(StgMovePattern_Angle::SET_ACCEL, acceleration);
    pattern->AddCommand(StgMovePattern_Angle::SET_SPMAX, maxSpeed);
    pattern->AddCommand(StgMovePattern_Angle::SET_AGVEL, Math::DegreeToRadian(angularVelocity));
  }
  object.ClearScheduledPatterns();
  object.AddPattern(0, MOVE(pattern));
  for (const DrawnChange &change : drawn) addChange(object, stage, change);
}

int32_t danmakufu::stg::createShotA1(StgStageController &stage, const float x, const float y, const float speed,
                                     const float angle, const int32_t shotDataId, const int32_t delay,
                                     const int32_t ownerType) {
  int32_t id;
  Rc<StgNormalShotObject> obj = newShot(stage, id);
  if (!obj) return -1;
  place(*obj, x, y, speed, angle, shotDataId, delay, ownerType);
  return id;
}

int32_t danmakufu::stg::createLooseLaserA1(StgStageController &stage, const float x, const float y, const float speed,
                                           const float angle, const int32_t length, const int32_t width,
                                           const int32_t shotDataId, const int32_t delay, const int32_t ownerType) {
  int32_t id;
  Rc<StgLooseLaserObject> obj = newShotOf<StgLooseLaserObject>(stage, id);
  if (!obj) return -1;
  obj->SetX(x);
  obj->SetY(y);
  obj->SetSpeed(speed);
  obj->SetDirectionAngle(Math::DegreeToRadian(angle));
  obj->SetLength(length);
  obj->SetRenderWidth(width);
  obj->SetShotDataID(shotDataId);
  obj->SetDelay(delay);
  obj->SetOwnerType(ownerType);
  return id;
}

int32_t danmakufu::stg::createStraightLaserA1(StgStageController &stage, const float x, const float y, const float angle,
                                              const int32_t length, const int32_t width, const int32_t deleteFrame,
                                              const int32_t shotDataId, const int32_t delay, const int32_t ownerType) {
  int32_t id;
  Rc<StgStraightLaserObject> obj = newShotOf<StgStraightLaserObject>(stage, id);
  if (!obj) return -1;
  obj->SetX(x);
  obj->SetY(y);
  obj->SetLaserAngle(Math::DegreeToRadian(angle));
  obj->SetLength(length);
  obj->SetRenderWidth(width);
  if (deleteFrame > 0) obj->SetAutoDeleteFrame(deleteFrame); // 0 = never: handed on as it is, it would fade out at once
  obj->SetShotDataID(shotDataId);
  obj->SetDelay(delay);
  obj->SetOwnerType(ownerType);
  return id;
}

int32_t danmakufu::stg::createShotA2(StgStageController &stage, const float x, const float y, const float speed,
                                     const float angle, const float acceleration, const float maxSpeed,
                                     const float angularVelocity, const int32_t shotDataId, const int32_t delay,
                                     const int32_t ownerType) {
  int32_t id;
  Rc<StgNormalShotObject> obj = newShot(stage, id);
  if (!obj) return -1;
  place(*obj, x, y, speed, angle, shotDataId, delay, ownerType);

  if (auto *pattern = dynamic_cast<StgMovePattern_Angle *>(obj->GetPattern())) {
    pattern->acceleration = acceleration;
    pattern->angularVelocity = Math::DegreeToRadian(angularVelocity);
    pattern->maxSpeed = maxSpeed;
  }
  return id;
}

int32_t danmakufu::stg::fire(StgStageController &stage, const FireSpec &spec, const float x, const float y,
                             int32_t *idsOut, const int32_t capacity) {
  const FireShape &shape = spec.shape;
  const FireMotion &start = spec.start;

  // The line to the player, as Deg.atan2 has it (degrees, from the fire point)
  double aim = 0;
  if (start.aim) {
    if (Rc<StgPlayerObject> player = stage.GetPlayerObject()) {
      const double dy = static_cast<double>(player->GetPosition().y) - y;
      const double dx = static_cast<double>(player->GetPosition().x) - x;
      aim = std::atan2(dy, dx) * (180.0 / std::numbers::pi);
    }
  }

  // A bullet program drives the bullets in place of the motion's later changes; without one they run the Motion preset's
  // built-in program, which keeps them
  const int32_t preset = programCatalog().motionPreset();
  const bool programmed = spec.program >= 0 && spec.program != preset;
  if (programmed && !spec.changes.empty()) programCatalog().warnDroppedChanges(spec.program);
  Vec<StgShotObject *> bound;
  Vec<DrawnChange> drawn(spec.changes.size());
  int32_t made = 0;
  bool full = false;
  for (int way = 0; way < shape.ways && !full; ++way) {
    double offset = shape.angle;
    if (shape.kind == FireShape::Ring) {
      offset = shape.angle + way * 360.0 / shape.ways;
    } else if (shape.kind == FireShape::Spread && shape.ways > 1) {
      offset = shape.angle - shape.arc / 2 + way * shape.arc / (shape.ways - 1);
    }

    for (int layer = 0; layer < shape.stack; ++layer) {
      // This bullet's own numbers, drawn in a fixed order
      const double speed = sample(stage, start.speed, 0);
      const double baseAngle = sample(stage, start.angle, 0);
      const double acceleration = sample(stage, start.acceleration, 0);
      const double maxSpeed = sample(stage, start.maxSpeed, 0);
      const double angularVelocity = sample(stage, start.angularVelocity, 0);
      for (size_t i = 0; i < spec.changes.size(); ++i) {
        const FireMotion &change = spec.changes[i];
        drawn[i] = {
          &change,
          sample(stage, change.speed, NO_CHANGE),
          sample(stage, change.angle, NO_CHANGE),
          sample(stage, change.acceleration, NO_CHANGE),
          sample(stage, change.maxSpeed, NO_CHANGE),
          sample(stage, change.angularVelocity, NO_CHANGE),
        };
      }

      // (offset + aim) + base: what a script loop `createA1(x, y, s, angle + aimAngle + base)` computes
      const double angle = (offset + aim) + baseAngle;
      const double layerSpeed = layer == 0 ? speed : speed + layer * shape.stackSpeed;
      float px = x;
      float py = y;
      if (shape.radius != 0) {
        const double radians = Math::DegreeToRadian(angle);
        px = static_cast<float>(x + shape.radius * std::cos(radians));
        py = static_cast<float>(y + shape.radius * std::sin(radians));
      }

      const int32_t id =
        start.kind == FireMotion::Accelerating
          ? createShotA2(stage, px, py, static_cast<float>(layerSpeed), static_cast<float>(angle),
                         static_cast<float>(acceleration), static_cast<float>(maxSpeed),
                         static_cast<float>(angularVelocity), spec.shotDataId, spec.delay, spec.ownerType)
          : createShotA1(stage, px, py, static_cast<float>(layerSpeed), static_cast<float>(angle), spec.shotDataId,
                         spec.delay, spec.ownerType);
      if (id < 0) { // the shot cap
        full = true;
        break;
      }

      if (auto *shot = dynamic_cast<StgShotObject *>(stage.GetMainObjectManager()->GetObjectPointer(id))) {
        if (!programmed) {
          for (const DrawnChange &change : drawn) addChange(*shot, stage, change);
        }
        bound.push_back(shot);
      }
      if (made < capacity && idsOut) idsOut[made] = id;
      ++made;
    }
  }
  if (!bound.empty()) {
    const int32_t program = programmed ? spec.program : preset;
    stage.GetPrograms().bind(stage, program, spec.group, spec.uniforms, bound, x, y);
  }
  return made;
}

int32_t EmitterList::create(FireSpec spec, const int32_t sourceHandle, const int32_t every, const int32_t times) {
  const int32_t id = mNextId++;
  mEmitters.push_back({id, MOVE(spec), sourceHandle, std::max(1, every), times > 0 ? times : -1, 0, true});
  return id;
}

void EmitterList::stop(const int32_t id) {
  for (Emitter &emitter : mEmitters) {
    if (emitter.id == id) emitter.active = false;
  }
}

namespace {
script::DrawableObject *liveObject(StgStageController &stage, const int32_t handle) {
  auto *obj = dynamic_cast<script::DrawableObject *>(stage.GetMainObjectManager()->GetObjectPointer(handle));
  return obj && !obj->IsDeleted() ? obj : nullptr;
}
} // namespace

bool EmitterList::isActive(StgStageController &stage, const int32_t id) const {
  for (const Emitter &emitter : mEmitters) {
    if (emitter.id == id) return emitter.active && liveObject(stage, emitter.source) != nullptr;
  }
  return false;
}

void EmitterList::work(StgStageController &stage) {
  // In the order they were made, as the script tasks they replace would have run. One made during this step (it cannot be,
  // emitters are made by scripts) would wait for the next.
  const size_t count = mEmitters.size();
  for (size_t i = 0; i < count; ++i) {
    Emitter &emitter = mEmitters[i];
    if (!emitter.active) continue;

    script::DrawableObject *source = liveObject(stage, emitter.source);
    if (!source) {
      emitter.active = false;
      continue;
    }
    if (emitter.countdown > 0) {
      --emitter.countdown;
      continue;
    }

    const vec3 &position = source->GetPosition();
    fire(stage, emitter.spec, position.x, position.y, nullptr, 0);
    emitter.countdown = emitter.every - 1;
    if (emitter.remaining > 0 && --emitter.remaining == 0) emitter.active = false;
  }
  std::erase_if(mEmitters, [](const Emitter &emitter) { return !emitter.active; });
}
