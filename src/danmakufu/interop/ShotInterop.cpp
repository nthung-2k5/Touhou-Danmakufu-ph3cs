#include "danmakufu/interop/ShotInterop.hpp"

#include "danmakufu/core/Log.hpp"
#include "danmakufu/core/Math.hpp"
#include "danmakufu/core/Types.hpp"
#include "danmakufu/geometry/Shapes.hpp"
#include "danmakufu/graphics/Types.hpp"
#include "danmakufu/interop/MovementInterop.hpp"
#include "danmakufu/interop/StageSupport.hpp"
#include "danmakufu/stage/Fire.hpp"
#include "danmakufu/stage/Movement.hpp"
#include "danmakufu/stage/ProgramRunner.hpp"
#include "danmakufu/stage/shot/CurveLaser.hpp"
#include "danmakufu/stage/shot/Laser.hpp"
#include "danmakufu/stage/shot/NormalShot.hpp"
#include "danmakufu/stage/shot/PatternGenerator.hpp"
#include "danmakufu/stage/shot/ShotData.hpp"
#include "danmakufu/stage/shot/ShotManager.hpp"
#include "danmakufu/stage/shot/ShotObject.hpp"
#include "danmakufu/stage/StageController.hpp"

#include <cmath>

using namespace danmakufu;
using namespace danmakufu::interop;
using namespace danmakufu::stage;

int32_t Stg_LoadEnemyShotData(const char *pathUtf8) {
  StageController *stage = currentStage();
  if (!stage || !pathUtf8) return 0;

  return stage->GetShotManager()->LoadEnemyShotData(pathUtf8) ? 1 : 0;
}

int32_t Stg_LoadPlayerShotData(const char *pathUtf8) {
  StageController *stage = currentStage();
  if (!stage || !pathUtf8) return 0;

  return stage->GetShotManager()->LoadPlayerShotData(pathUtf8) ? 1 : 0;
}

namespace {
bool parseSpec(const double *spec, const int32_t count, stage::FireSpec &out, const char *what) {
  String error;
  if (stage::FireSpec::parse(spec, count, out, &error)) return true;
  DNH_LOG_ERROR("{}: {}", what, error);
  return false;
}
} // namespace

int32_t Stg_Fire(const double *spec, const int32_t count, const float x, const float y, int32_t *idsOut,
                 const int32_t capacity) {
  StageController *stage = currentStage();
  if (!stage) return 0;
  stage::FireSpec parsed;
  if (!parseSpec(spec, count, parsed, "fire")) return 0;
  const int32_t made = stage::fire(*stage, parsed, x, y, idsOut, std::max(0, capacity));
  return std::min(made, std::max(0, capacity));
}

int32_t Stg_Emitter_Create(const double *spec, const int32_t count, const int32_t sourceHandle, const int32_t every,
                           const int32_t times) {
  StageController *stage = currentStage();
  if (!stage || Stg_Object_IsDeleted(sourceHandle)) return 0;
  stage::FireSpec parsed;
  if (!parseSpec(spec, count, parsed, "emit")) return 0;
  return stage->GetEmitters().create(MOVE(parsed), sourceHandle, every, times);
}

void Stg_Emitter_Stop(const int32_t id) {
  if (StageController *stage = currentStage()) stage->GetEmitters().stop(id);
}

int32_t Stg_Program_Load(const char *pathUtf8) { return stage::programCatalog().load(pathUtf8 ? pathUtf8 : ""); }

int32_t Stg_Program_Source(const char *sourceUtf8) { return stage::programCatalog().source(sourceUtf8 ? sourceUtf8 : ""); }

int32_t Stg_Program_MotionPreset() { return stage::programCatalog().motionPreset(); }

int32_t Stg_Program_LastErrorsLength() { return static_cast<int32_t>(stage::programCatalog().lastErrors().size()); }

int32_t Stg_Program_CopyLastErrors(uint8_t *out, const int32_t capacity) {
  const String &errors = stage::programCatalog().lastErrors();
  const auto count = static_cast<int32_t>(std::min<size_t>(errors.size(), std::max(capacity, 0)));
  if (out && count > 0) std::copy_n(reinterpret_cast<const uint8_t *>(errors.data()), count, out);
  return count;
}

namespace {
stage::ProgramBinding *programOf(const int32_t handle) {
  StageController *stage = currentStage();
  auto *shot = stage ? dynamic_cast<ShotObject *>(stage->GetMainObjectManager()->GetObjectPointer(handle)) : nullptr;
  return shot && !shot->IsDeleted() ? shot->GetProgram() : nullptr;
}
} // namespace

int32_t Stg_Program_Of(const int32_t handle) {
  const stage::ProgramBinding *binding = programOf(handle);
  return binding ? binding->program : -1;
}

int32_t Stg_Program_TakeControl(const int32_t handle) {
  stage::ProgramBinding *binding = programOf(handle);
  if (!binding) return 0;
  binding->controlled = true;
  return 1;
}

int32_t Stg_Program_Release(const int32_t handle) {
  stage::ProgramBinding *binding = programOf(handle);
  if (!binding) return 0;
  binding->controlled = false;
  return 1;
}

int32_t Stg_Program_IsControlled(const int32_t handle) {
  const stage::ProgramBinding *binding = programOf(handle);
  return binding && binding->controlled ? 1 : 0;
}

int32_t Stg_Program_Bind(const int32_t handle, const double *section, const int32_t count) {
  StageController *stage = currentStage();
  if (!stage) return 0;
  auto *shot = dynamic_cast<ShotObject *>(stage->GetMainObjectManager()->GetObjectPointer(handle));
  if (!shot || shot->IsDeleted()) return 0;
  int program = -1;
  int group = 0;
  Vec<stage::FireUniform> uniforms;
  int used = 0;
  String error;
  if (!stage::FireSpec::parseProgram(section, count, program, group, uniforms, used, &error)) {
    DNH_LOG_ERROR("program bind: {}", error);
    return 0;
  }
  const auto x = static_cast<float>(shot->position[0]);
  const auto y = static_cast<float>(shot->position[1]);
  return stage->GetPrograms().bind(*stage, program, group, uniforms, {shot}, x, y) ? 1 : 0;
}

void Stg_Program_DefineStyle(const char *name, const int32_t shotDataId) {
  if (name && *name) stage::programCatalog().defineStyle(name, shotDataId);
}

namespace {
const bullet::UniformInfo *uniformOf(const int32_t program, const int32_t index) {
  bullet::ProgramLibrary &library = stage::programCatalog().library();
  if (program < 0 || static_cast<size_t>(program) >= library.size()) return nullptr;
  const bullet::CompiledProgram &code = library.program(program);
  if (index < 0 || static_cast<size_t>(index) >= code.uniforms.size()) return nullptr;
  return &code.uniforms[static_cast<size_t>(index)];
}
} // namespace

int32_t Stg_Program_UniformIndex(const int32_t program, const char *name) {
  bullet::ProgramLibrary &library = stage::programCatalog().library();
  if (!name || program < 0 || static_cast<size_t>(program) >= library.size()) return -1;
  const bullet::CompiledProgram &code = library.program(program);
  for (size_t i = 0; i < code.uniforms.size(); ++i) {
    if (code.uniforms[i].name == name) return static_cast<int32_t>(i);
  }
  return -1;
}

int32_t Stg_Program_UniformLanes(const int32_t program, const int32_t index) {
  const bullet::UniformInfo *info = uniformOf(program, index);
  return info ? bullet::laneCount(info->type) : 0;
}

int32_t Stg_Program_UniformIsGroup(const int32_t program, const int32_t index) {
  const bullet::UniformInfo *info = uniformOf(program, index);
  return info && info->group ? 1 : 0;
}

int32_t Stg_Program_BulletCount() {
  StageController *stage = currentStage();
  return stage ? static_cast<int32_t>(stage->GetPrograms().stats().bullets) : 0;
}

int32_t Stg_Program_DroppedEmits() {
  StageController *stage = currentStage();
  return stage ? static_cast<int32_t>(stage->GetPrograms().stats().droppedEmits) : 0;
}

int32_t Stg_ProgramGroup_Create() {
  StageController *stage = currentStage();
  return stage ? stage->GetPrograms().createGroup() : 0;
}

void Stg_ProgramGroup_Set(const int32_t group, const char *name, const double *values, const int32_t count) {
  StageController *stage = currentStage();
  if (!stage || !name) return;
  Vec<double> lanes;
  for (int32_t i = 0; i < std::min(count, 3); ++i) lanes.push_back(values[i]);
  stage->GetPrograms().setGroupValue(group, name, lanes);
}

int32_t Stg_ProgramGroup_Get(const int32_t group, const char *name, double *out, const int32_t capacity) {
  StageController *stage = currentStage();
  if (!stage || !name || !out) return 0;
  double lanes[3] = {};
  const int32_t count = stage->GetPrograms().getGroupValue(group, name, lanes);
  const int32_t written = std::min(count, capacity);
  for (int32_t i = 0; i < written; ++i) out[i] = lanes[i];
  return written;
}

int32_t Stg_ProgramGroup_DeleteBullets(const int32_t group, const int32_t effect) {
  StageController *stage = currentStage();
  return stage ? stage->GetPrograms().deleteGroup(*stage, group, effect != 0) : 0;
}

int32_t Stg_ProgramGroup_Count(const int32_t group) {
  StageController *stage = currentStage();
  return stage ? stage->GetPrograms().groupCount(*stage, group) : 0;
}

int32_t Stg_Emitter_IsActive(const int32_t id) {
  StageController *stage = currentStage();
  return stage && stage->GetEmitters().isActive(*stage, id) ? 1 : 0;
}

int32_t Stg_CreateLooseLaserA1(
  const float x, const float y, const float speed, const float angle, const int32_t length, const int32_t width,
  const int32_t idShot, const int32_t delay, const int32_t ownerType
) {
  StageController *stage = currentStage();
  if (!stage) return -1;
  return stage::createLooseLaserA1(*stage, x, y, speed, angle, length, width, idShot, delay, ownerType);
}

int32_t Stg_CreateStraightLaserA1(
  const float x, const float y, const float angle, const int32_t length, const int32_t width,
  const int32_t deleteFrame, const int32_t idShot, const int32_t delay, const int32_t ownerType
) {
  StageController *stage = currentStage();
  if (!stage) return -1;
  return stage::createStraightLaserA1(*stage, x, y, angle, length, width, deleteFrame, idShot, delay, ownerType);
}

int32_t Stg_CreateCurveLaserA1(
  const float x, const float y, const float speed, const float angle, const int32_t length, const int32_t width,
  const int32_t idShot, const int32_t delay, const int32_t ownerType
) {
  StageController *stage = currentStage();
  if (!stage) return -1;

  ShotManager *shotManager = stage->GetShotManager();
  if (shotManager->GetShotCountAll() >= ShotManager::SHOT_MAX) return -1;

  Rc<CurveLaserObject> obj(new CurveLaserObject(stage));
  const int id = stage->GetMainObjectManager()->AddObject(obj);
  if (id < 0) return -1;

  shotManager->AddShot(obj);

  obj->SetX(x);
  obj->SetY(y);
  obj->SetSpeed(speed);
  obj->SetDirectionAngle(Math::DegreeToRadian(angle));
  obj->SetLength(length);
  obj->SetRenderWidth(width);
  obj->SetShotDataID(idShot);
  obj->SetDelay(delay);
  obj->SetOwnerType(ownerType);

  return id;
}

int32_t Stg_GetShotCountAll() {
  StageController *stage = currentStage();
  return stage ? static_cast<int32_t>(stage->GetShotManager()->GetShotCountAll()) : 0;
}

void Stg_DeleteShotInCircle(
  const int32_t typeDelete, const int32_t typeTo, const int32_t ownerType, const float cx, const float cy,
  const float radius, const int32_t hasRadius
) {
  StageController *stage = currentStage();
  if (!stage) return;

  std::optional<int> radiusArg;
  if (hasRadius) radiusArg = static_cast<int>(radius);

  // The managed side numbers the effects 0=Immediate, 1=Fade, 2=ConvertToItem; the manager's own constants come after the
  // three delete types (DEL_TYPE_*), so they have to be translated or no effect matches and nothing is deleted.
  int to = ShotManager::TO_TYPE_IMMEDIATE;
  if (typeTo == 1) to = ShotManager::TO_TYPE_FADE;
  else if (typeTo == 2) to = ShotManager::TO_TYPE_ITEM;

  stage->GetShotManager()->DeleteInCircle(
    typeDelete, to, ownerType, static_cast<int>(cx), static_cast<int>(cy), radiusArg
  );
}

void Stg_Shot_SetIntersectionEnable(const int32_t handle, const int32_t enable) {
  if (auto *shot = dynamic_cast<ShotObject *>(getStgObject(handle))) shot->SetIntersectionEnable(enable != 0);
}

void Stg_Laser_SetSourceEnable(const int32_t handle, const int32_t enable) {
  if (auto *laser = dynamic_cast<StraightLaserObject *>(getStgObject(handle))) laser->SetSourceEnable(enable != 0);
}

void Stg_Shot_SetDeleteFrame(const int32_t handle, const int32_t frame) {
  if (auto *shot = dynamic_cast<ShotObject *>(getStgObject(handle))) shot->SetAutoDeleteFrame(frame);
}

int32_t Stg_GetShotIdInCircle(const int32_t owner, const float x, const float y, const float radius, int32_t *out, const int32_t max) {
  StageController *stage = currentStage();
  if (!stage || !out || max <= 0) return 0;

  const int typeOwner = owner == 0 ? ShotObject::OWNER_PLAYER : owner == 1 ? ShotObject::OWNER_ENEMY : ShotObject::OWNER_NULL;
  const Vec<int> ids = stage->GetShotManager()->GetShotIdInCircle(typeOwner, static_cast<int>(x), static_cast<int>(y), static_cast<int>(radius));
  const int32_t n = std::min<int32_t>(max, static_cast<int32_t>(ids.size()));
  for (int32_t i = 0; i < n; ++i) out[i] = ids[i];
  return n;
}

void Stg_SetShotAutoDeleteClip(const int32_t left, const int32_t top, const int32_t right, const int32_t bottom) {
  StageController *stage = currentStage();
  if (!stage) return;
  stage->GetShotManager()->SetShotDeleteClip(irect::fromLTRB(-left, -top, right, bottom));
}

void Stg_SetShotRenderPriorities(const int32_t shot, const int32_t item) {
  StageController *stage = currentStage();
  if (!stage) return;

  stage->GetStageInformation()->SetShotObjectSubLayer(static_cast<u16>(std::clamp(shot, 0, 0xFFFF)));
  stage->GetStageInformation()->SetItemObjectSubLayer(static_cast<u16>(std::clamp(item, 0, 0xFFFF)));
}

int32_t Stg_TakePlayerShotHits() {
  StageController *stage = currentStage();
  return stage ? stage->GetStageInformation()->TakePlayerShotHits() : 0;
}

int32_t Stg_Shot_GetHitCount(const int32_t handle) {
  StageController *stage = currentStage();
  if (!stage) return 0;
  const auto shot = std::dynamic_pointer_cast<ShotObject>(stage->GetMainObjectManager()->GetObject(handle));
  return shot ? shot->GetHitCount() : 0;
}

int32_t Stg_Shot_GetImageId(const int32_t handle) {
  StageController *stage = currentStage();
  if (!stage) return 0;
  const auto shot = std::dynamic_pointer_cast<ShotObject>(stage->GetMainObjectManager()->GetObject(handle));
  return shot ? shot->GetShotDataID() : 0;
}

namespace {
ShotObject *getStgShot(const int32_t handle) {
  StageController *stage = currentStage();
  return stage ? dynamic_cast<ShotObject *>(stage->GetMainObjectManager()->GetObject(handle).get()) : nullptr;
}
} // namespace

void Stg_Shot_SetIntersectionRect(const int32_t handle, const float offsetX, const float offsetY, const float width,
                                  const float height, const float angle, const float cornerRadius, const int32_t add) {
  if (ShotObject *shot = getStgShot(handle))
    shot->SetOverrideBox(rectShape(offsetX, offsetY, width, height, angle, cornerRadius), add != 0);
}

void Stg_Shot_SetIntersectionCapsule(const int32_t handle, const float x1, const float y1, const float x2, const float y2,
                                     const float radius, const int32_t add) {
  if (ShotObject *shot = getStgShot(handle))
    shot->SetOverrideBox(geometry::RoundedBox::Capsule(x1, y1, x2, y2, radius), add != 0);
}

void Stg_Shot_SetIntersectionCircle(
  const int32_t handle, const float offsetX, const float offsetY, const float radius, const int32_t add
) {
  if (ShotObject *shot = getStgShot(handle)) shot->SetOverrideCircle(offsetX, offsetY, radius, add != 0);
}

void Stg_Shot_SetSpellResist(const int32_t handle, const int32_t enable) {
  if (ShotObject *shot = getStgShot(handle)) shot->SetSpellResist(enable != 0);
}

void Stg_Shot_SetEraseShot(const int32_t handle, const int32_t enable) {
  if (ShotObject *shot = getStgShot(handle)) shot->SetEraseShot(enable != 0);
}

void Stg_Shot_SetAutoDelete(const int32_t handle, const int32_t enable) {
  if (ShotObject *shot = getStgShot(handle)) shot->SetAutoDelete(enable != 0);
}

void Stg_Shot_SetDamage(const int32_t handle, const double damage) {
  if (ShotObject *shot = getStgShot(handle)) shot->SetDamage(damage);
}

void Stg_Shot_SetPenetration(const int32_t handle, const double life) {
  if (ShotObject *shot = getStgShot(handle)) shot->SetLife(life);
}

double Stg_Shot_GetDamage(const int32_t handle) {
  ShotObject *shot = getStgShot(handle);
  return shot ? shot->GetDamage() : 0.0;
}

double Stg_Shot_GetPenetration(const int32_t handle) {
  ShotObject *shot = getStgShot(handle);
  return shot ? shot->GetLife() : 0.0;
}

int32_t Stg_Shot_IsSpellResist(const int32_t handle) {
  ShotObject *shot = getStgShot(handle);
  return shot && shot->IsSpellResist();
}

int32_t Stg_Shot_GetIntersectionEnable(const int32_t handle) {
  ShotObject *shot = getStgShot(handle);
  return shot && shot->IsIntersectionEnable();
}

void Stg_Shot_SetDelay(const int32_t handle, const int32_t frames) {
  if (ShotObject *shot = getStgShot(handle)) shot->SetDelay(frames);
}

int32_t Stg_Shot_GetDelay(const int32_t handle) {
  ShotObject *shot = getStgShot(handle);
  return shot ? shot->GetDelay() : 0;
}

void Stg_Shot_SetGraphic(const int32_t handle, const int32_t shotDataId) {
  if (ShotObject *shot = getStgShot(handle)) shot->SetShotDataID(shotDataId);
}

void Stg_Shot_SetOwnerType(const int32_t handle, const int32_t owner) {
  if (ShotObject *shot = getStgShot(handle)) shot->SetOwnerType(owner);
}

void Stg_Shot_FadeDelete(const int32_t handle) {
  if (ShotObject *shot = getStgShot(handle)) shot->SetFadeDelete();
}

void Stg_Shot_ToItem(const int32_t handle) {
  if (ShotObject *shot = getStgShot(handle)) shot->ConvertToItem();
}

void Stg_Shot_SetFrameDeleteType(const int32_t handle, const int32_t effect) {
  ShotObject *shot = getStgShot(handle);
  if (!shot) return;
  // The same translation as Stg_DeleteShotInCircle: scripts number the effects 0 / 1 / 2, the manager has its own constants
  int to = ShotManager::TO_TYPE_IMMEDIATE;
  if (effect == 1) to = ShotManager::TO_TYPE_FADE;
  else if (effect == 2) to = ShotManager::TO_TYPE_ITEM;
  shot->SetAutoDeleteType(to);
}

void Stg_Shot_SetSpellFactor(const int32_t handle, const int32_t enable) {
  if (ShotObject *shot = getStgShot(handle)) shot->SetSpellFactor(enable != 0);
}

void Stg_Shot_SetItemChange(const int32_t handle, const int32_t enable) {
  if (ShotObject *shot = getStgShot(handle)) shot->SetItemChangeEnable(enable != 0);
}

void Stg_Shot_SetPositionRounding(const int32_t handle, const int32_t enable) {
  if (ShotObject *shot = getStgShot(handle)) shot->SetPositionRounding(enable != 0);
}

void Stg_Shot_SetAngleRounding(const int32_t handle, const double degrees) {
  if (ShotObject *shot = getStgShot(handle)) shot->SetAngleRounding(Math::DegreeToRadian(degrees));
}

void Stg_Shot_SetPenetrateShotEnable(const int32_t handle, const int32_t enable) {
  if (ShotObject *shot = getStgShot(handle)) shot->SetPenetrateShotEnable(enable != 0);
}

void Stg_Shot_SetFixedAngle(const int32_t handle, const int32_t enable) {
  if (auto *shot = dynamic_cast<NormalShotObject *>(getStgShot(handle))) shot->SetFixedAngle(enable != 0);
}

void Stg_Shot_SetSpinAngularVelocity(const int32_t handle, const double degreesPerFrame) {
  if (auto *shot = dynamic_cast<NormalShotObject *>(getStgShot(handle))) {
    shot->SetGraphicAngularVelocity(Math::DegreeToRadian(degreesPerFrame));
  }
}

void Stg_Shot_SetHitboxScale(const int32_t handle, const float x, const float y) {
  if (ShotObject *shot = getStgShot(handle)) {
    shot->SetHitboxScaleX(x);
    shot->SetHitboxScaleY(y);
  }
}

void Stg_Shot_SetGrazeInvalidFrame(const int32_t handle, const int32_t frames) {
  if (ShotObject *shot = getStgShot(handle)) shot->SetGrazeInvalidFrame(frames);
}

void Stg_Shot_SetGrazeFrame(const int32_t handle, const int32_t frames) {
  if (ShotObject *shot = getStgShot(handle)) shot->SetGrazeFrame(frames);
}

int32_t Stg_Shot_IsValidGraze(const int32_t handle) {
  ShotObject *shot = getStgShot(handle);
  return shot && shot->IsValidGraze();
}

void Stg_Shot_SetEnemyIntersectionInvalidFrame(const int32_t handle, const int32_t frames) {
  if (ShotObject *shot = getStgShot(handle)) shot->SetEnemyIntersectionInvalidFrame(static_cast<uint32_t>(std::max(frames, 0)));
}

void Stg_Shot_SetDelayMotionEnable(const int32_t handle, const int32_t enable) {
  if (ShotObject *shot = getStgShot(handle)) shot->SetEnableDelayMotion(enable != 0);
}

void Stg_Shot_SetDelayAngularVelocity(const int32_t handle, const double degreesPerFrame) {
  if (ShotObject *shot = getStgShot(handle)) {
    shot->SetDelayAngularVelocity(static_cast<float>(Math::DegreeToRadian(degreesPerFrame)));
  }
}

void Stg_Shot_SetDelayGraphic(const int32_t handle, const int32_t shotDataId) {
  if (ShotObject *shot = getStgShot(handle)) shot->SetShotDataDelayID(shotDataId);
}

void Stg_Shot_SetDelayBlend(const int32_t handle, const int32_t blendMode) {
  if (ShotObject *shot = getStgShot(handle)) shot->SetDelayBlendType(static_cast<BlendMode>(blendMode));
}

void Stg_Shot_SetDelayScale(const int32_t handle, const float endValue, const float startValue, const float rate) {
  if (ShotObject *shot = getStgShot(handle)) shot->GetDelayParameter()->scale = vec3{endValue, startValue, rate};
}

void Stg_Shot_SetDelayAlpha(const int32_t handle, const float endValue, const float startValue, const float rate) {
  if (ShotObject *shot = getStgShot(handle)) shot->GetDelayParameter()->alpha = vec3{endValue, startValue, rate};
}

void Stg_Shot_SetDelayMode(const int32_t handle, const int32_t mode, const int32_t scaleEasing, const int32_t alphaEasing) {
  ShotObject *shot = getStgShot(handle);
  if (!shot) return;
  ShotObject::DelayParameter *delay = shot->GetDelayParameter();
  delay->type = static_cast<uint8_t>(mode);
  // As in ph3sx, a delay animation runs its easing backwards: asking for Accelerate gives Decelerate and the other way round
  const auto pick = [](const int32_t easing) {
    if (easing == static_cast<int32_t>(Math::Lerp::Type::Accelerate)) return Math::Lerp::GetFunc<float, float>(Math::Lerp::Type::Decelerate);
    if (easing == static_cast<int32_t>(Math::Lerp::Type::Decelerate)) return Math::Lerp::GetFunc<float, float>(Math::Lerp::Type::Accelerate);
    return Math::Lerp::GetFunc<float, float>(static_cast<Math::Lerp::Type>(easing));
  };
  delay->scaleLerpFunc = pick(scaleEasing);
  delay->alphaLerpFunc = pick(alphaEasing);
}

void Stg_Shot_SetDelayColor(const int32_t handle, const uint32_t argb) {
  if (ShotObject *shot = getStgShot(handle)) shot->GetDelayParameter()->colorRep = argb;
}

void Stg_Shot_SetDelayColoring(const int32_t handle, const int32_t enable) {
  if (ShotObject *shot = getStgShot(handle)) shot->GetDelayParameter()->colorMix = enable != 0;
}

void Stg_Shot_SetDelayScaling(const int32_t handle, const int32_t enable) {
  if (ShotObject *shot = getStgShot(handle)) shot->GetDelayParameter()->scaleMix = enable != 0;
}

void Stg_Laser_Configure(const int32_t handle, const int32_t length, const int32_t renderWidth, const int32_t hitWidth, const double angleDegrees) {
  StageController *stage = currentStage();
  if (!stage) return;
  auto *laser = dynamic_cast<LaserObject *>(stage->GetMainObjectManager()->GetObject(handle).get());
  if (!laser) return;
  laser->SetLength(length);
  laser->SetRenderWidth(renderWidth);
  laser->SetIntersectionWidth(hitWidth);
  laser->SetInvalidLength(0, 0);
  if (auto *straight = dynamic_cast<StraightLaserObject *>(laser)) straight->SetLaserAngle(Math::DegreeToRadian(angleDegrees));
}

namespace {
CurveLaserObject *getCurveLaser(const int32_t handle) {
  StageController *stage = currentStage();
  return stage ? dynamic_cast<CurveLaserObject *>(stage->GetMainObjectManager()->GetObject(handle).get()) : nullptr;
}

CurveLaserObject::LaserNode *getCurveNode(const int32_t handle, const int32_t index) {
  CurveLaserObject *laser = getCurveLaser(handle);
  return laser && index >= 0 ? laser->GetNodeAt(static_cast<size_t>(index)) : nullptr;
}

// The offset of a node's two corners from its point: perpendicular to the heading
void setNodeHeading(CurveLaserObject::LaserNode *node, const double heading) {
  const double angle = Math::DegreeToRadian(heading);
  const vec2 offset{-std::sin(angle), std::cos(angle)};
  node->vertOff[0] = offset;
  node->vertOff[1] = -offset;
}
} // namespace

int32_t Stg_CrLaser_GetNodeCount(const int32_t handle) {
  const CurveLaserObject *laser = getCurveLaser(handle);
  return laser ? static_cast<int32_t>(laser->GetNodeCount()) : 0;
}

int32_t Stg_CrLaser_GetNode(const int32_t handle, const int32_t index, double *out) {
  const CurveLaserObject::LaserNode *node = getCurveNode(handle, index);
  if (!node || !out) return 0;
  out[0] = node->pos.x;
  out[1] = node->pos.y;
  // (the corner offset is the heading turned a quarter, see setNodeHeading)
  out[2] = Math::RadianToDegree(std::atan2(node->vertOff[0].y, node->vertOff[0].x)) - 90.0;
  out[3] = node->widthMul;
  out[4] = node->color;
  return 1;
}

void Stg_CrLaser_SetNode(
  const int32_t handle, const int32_t index, const float x, const float y, const double heading, const uint32_t color,
  const float widthFactor
) {
  CurveLaserObject::LaserNode *node = getCurveNode(handle, index);
  if (!node) return;
  node->pos = vec2{x, y};
  setNodeHeading(node, heading);
  node->color = color;
  node->widthMul = widthFactor;
}

void Stg_CrLaser_SetNodePosition(const int32_t handle, const int32_t index, const float x, const float y) {
  if (CurveLaserObject::LaserNode *node = getCurveNode(handle, index)) node->pos = vec2{x, y};
}

void Stg_CrLaser_SetNodeAngle(const int32_t handle, const int32_t index, const double heading) {
  if (CurveLaserObject::LaserNode *node = getCurveNode(handle, index)) setNodeHeading(node, heading);
}

void Stg_CrLaser_SetNodeWidthFactor(const int32_t handle, const int32_t index, const float widthFactor) {
  if (CurveLaserObject::LaserNode *node = getCurveNode(handle, index)) node->widthMul = widthFactor;
}

void Stg_CrLaser_SetNodeColor(const int32_t handle, const int32_t index, const uint32_t color) {
  if (CurveLaserObject::LaserNode *node = getCurveNode(handle, index)) node->color = color;
}

void Stg_CrLaser_AddNode(
  const int32_t handle, const float x, const float y, const double heading, const uint32_t color, const float widthFactor
) {
  CurveLaserObject *laser = getCurveLaser(handle);
  if (!laser) return;
  const double angle = Math::DegreeToRadian(heading);
  laser->PushNode(laser->CreateNode(
    vec2{x, y}, vec2{static_cast<float>(-std::sin(angle)), static_cast<float>(std::cos(angle))}, widthFactor, color
  ));
}

void Stg_CrLaser_SetTipDecrement(const int32_t handle, const float decrement) {
  if (CurveLaserObject *laser = getCurveLaser(handle)) laser->SetTipDecrement(decrement);
}

void Stg_CrLaser_SetTipCapping(const int32_t handle, const int32_t enable) {
  if (CurveLaserObject *laser = getCurveLaser(handle)) laser->SetTipCapping(enable != 0);
}

int32_t Stg_GetAllShotId(const int32_t owner, int32_t *out, const int32_t max) {
  StageController *stage = currentStage();
  if (!stage || !out || max <= 0) return 0;
  const int typeOwner = owner == 0 ? ShotObject::OWNER_PLAYER : owner == 1 ? ShotObject::OWNER_ENEMY : ShotObject::OWNER_NULL;
  return copyIds(stage->GetShotManager()->GetShotIdInCircle(typeOwner, 0, 0, std::nullopt), out, max);
}

int32_t Stg_CreatePlayerShotA1(
  const float x, const float y, const double speed, const double angle, const double damage, const double life,
  const int32_t idShot
) {
  StageController *stage = currentStage();
  if (!stage || !stage->GetPlayerObject()) return -1;

  ShotManager *shotManager = stage->GetShotManager();
  if (shotManager->GetShotCountAll() >= ShotManager::SHOT_MAX) return -1;

  Rc<NormalShotObject> obj(new NormalShotObject(stage));
  const int id = stage->GetMainObjectManager()->AddObject(obj);
  if (id < 0) return -1;

  shotManager->AddShot(obj);

  obj->SetOwnerType(ShotObject::OWNER_PLAYER);
  obj->SetX(x);
  obj->SetY(y);
  obj->SetSpeed(speed);
  obj->SetDirectionAngle(Math::DegreeToRadian(angle));
  obj->SetLife(life);
  obj->SetDamage(damage);
  obj->SetShotDataID(idShot);

  return id;
}

namespace {
ShotPatternGenerator *getPatternShot(const int32_t handle) {
  StageController *stage = currentStage();
  if (!stage) return nullptr;
  return dynamic_cast<ShotPatternGenerator *>(stage->GetMainObjectManager()->GetObjectPointer(handle));
}

ShotPatternTransform makeTransform(const int32_t type, const double *params, const int32_t count) {
  ShotPatternTransform transform;
  transform.act = static_cast<uint8_t>(type);
  for (int32_t i = 0; params && i < count && i < 8; ++i) transform.param[i] = params[i];
  return transform;
}
} // namespace

int32_t Stg_PatternShot_Create(const int32_t ownerType) {
  StageController *stage = currentStage();
  if (!stage) return -1;

  Rc<ShotPatternGenerator> obj(new ShotPatternGenerator(stage));
  obj->SetTypeOwner(ownerType);
  return stage->GetMainObjectManager()->AddObject(obj);
}

int32_t Stg_PatternShot_Clone(const int32_t handle) {
  StageController *stage = currentStage();
  ShotPatternGenerator *src = getPatternShot(handle);
  if (!stage || !src) return -1;

  Rc<ShotPatternGenerator> obj(new ShotPatternGenerator(stage));
  obj->Clone(src);
  return stage->GetMainObjectManager()->AddObject(obj);
}

void Stg_PatternShot_SetParent(const int32_t handle, const int32_t parentHandle) {
  StageController *stage = currentStage();
  ShotPatternGenerator *obj = getPatternShot(handle);
  if (!stage || !obj) return;

  if (auto parent = std::dynamic_pointer_cast<MoveObject>(stage->GetMainObjectManager()->GetObject(parentHandle))) {
    obj->SetParent(parent);
  }
}

void Stg_PatternShot_SetPatternType(const int32_t handle, const int32_t patternType) {
  if (auto *obj = getPatternShot(handle)) obj->SetTypePattern(patternType);
}

void Stg_PatternShot_SetShotType(const int32_t handle, const int32_t shotType) {
  auto *obj = getPatternShot(handle);
  if (!obj) return;

  switch (shotType) {
  case 1:
    obj->SetTypeShot(TypeObject::LooseLaser);
    break;
  case 2:
    obj->SetTypeShot(TypeObject::StraightLaser);
    break;
  case 3:
    obj->SetTypeShot(TypeObject::CurveLaser);
    break;
  default:
    obj->SetTypeShot(TypeObject::Shot);
    break;
  }
}

void Stg_PatternShot_SetInitialBlend(const int32_t handle, const int32_t blendMode) {
  if (auto *obj = getPatternShot(handle)) obj->SetBlendType(static_cast<BlendMode>(blendMode));
}

void Stg_PatternShot_SetShotCount(const int32_t handle, const int32_t way, const int32_t stack) {
  if (auto *obj = getPatternShot(handle)) {
    obj->SetWayStack(static_cast<size_t>(std::max(0, way)), static_cast<size_t>(std::max(0, stack)));
  }
}

void Stg_PatternShot_SetSpeed(const int32_t handle, const double baseSpeed, const double argument) {
  if (auto *obj = getPatternShot(handle)) obj->SetSpeed(static_cast<float>(baseSpeed), static_cast<float>(argument));
}

void Stg_PatternShot_SetAngle(const int32_t handle, const double baseAngle, const double argument) {
  if (auto *obj = getPatternShot(handle)) {
    obj->SetAngle(Math::DegreeToRadian(static_cast<float>(baseAngle)), Math::DegreeToRadian(static_cast<float>(argument)));
  }
}

void Stg_PatternShot_SetBasePoint(const int32_t handle, const float x, const float y) {
  if (auto *obj = getPatternShot(handle)) obj->SetBasePoint(x, y);
}

void Stg_PatternShot_SetBasePointOffset(const int32_t handle, const float x, const float y) {
  if (auto *obj = getPatternShot(handle)) obj->SetOffsetFromBasePoint(x, y);
}

void Stg_PatternShot_SetBasePointOffsetCircle(const int32_t handle, const float angle, const float radius) {
  if (auto *obj = getPatternShot(handle)) {
    const float rad = static_cast<float>(Math::DegreeToRadian(angle));
    obj->SetOffsetFromBasePoint(radius * std::cos(rad), radius * std::sin(rad));
  }
}

void Stg_PatternShot_SetShootRadius(const int32_t handle, const float radius) {
  if (auto *obj = getPatternShot(handle)) obj->SetRadiusFromFirePoint(radius);
}

void Stg_PatternShot_SetDelay(const int32_t handle, const int32_t delay) {
  if (auto *obj = getPatternShot(handle)) obj->SetDelay(delay);
}

void Stg_PatternShot_SetGraphic(const int32_t handle, const int32_t shotDataId) {
  if (auto *obj = getPatternShot(handle)) obj->SetGraphic(shotDataId);
}

void Stg_PatternShot_SetLaserParameter(const int32_t handle, const int32_t width, const int32_t length) {
  if (auto *obj = getPatternShot(handle)) obj->SetLaserArgument(width, length);
}

void Stg_PatternShot_AddTransform(const int32_t handle, const int32_t type, const double *params, const int32_t count) {
  if (auto *obj = getPatternShot(handle)) {
    ShotPatternTransform transform = makeTransform(type, params, count);
    obj->AddTransformation(transform);
  }
}

void Stg_PatternShot_SetTransform(
  const int32_t handle, const int32_t slot, const int32_t type, const double *params, const int32_t count
) {
  if (auto *obj = getPatternShot(handle)) {
    ShotPatternTransform transform = makeTransform(type, params, count);
    obj->SetTransformation(static_cast<size_t>(std::max(0, slot)), transform);
  }
}

int32_t Stg_PatternShot_Fire(const int32_t handle, int32_t *idsOut, const int32_t capacity) {
  StageController *stage = currentStage();
  auto *obj = getPatternShot(handle);
  if (!stage || !obj) return 0;

  Vec<int> ids;
  obj->FireSet(nullptr, stage, &ids);

  const auto fired = static_cast<int32_t>(ids.size());
  for (int32_t i = 0; idsOut && i < capacity && i < fired; ++i) idsOut[i] = ids[static_cast<size_t>(i)];
  return fired;
}

namespace {
StraightLaserObject *getStraightLaser(const int32_t handle) {
  return dynamic_cast<StraightLaserObject *>(getStgObject(handle));
}

ShotData *getShotData(const int32_t shotDataId, const int32_t player) {
  StageController *stage = currentStage();
  if (!stage) return nullptr;
  ShotManager *shots = stage->GetShotManager();
  ShotDataList *list = player != 0 ? shots->GetPlayerShotDataList() : shots->GetEnemyShotDataList();
  return list ? list->GetData(shotDataId) : nullptr;
}
} // namespace

void Stg_Laser_SetItemDistance(const int32_t handle, const float distance) {
  if (auto *laser = dynamic_cast<LaserObject *>(getStgObject(handle))) laser->SetItemDistance(distance);
}

void Stg_StLaser_SetEndEnable(const int32_t handle, const int32_t enable) {
  if (StraightLaserObject *laser = getStraightLaser(handle)) laser->SetEndEnable(enable != 0);
}

void Stg_StLaser_SetEndGraphic(const int32_t handle, const int32_t shotDataId) {
  if (StraightLaserObject *laser = getStraightLaser(handle)) laser->SetEndGraphic(shotDataId);
}

void Stg_StLaser_SetDelayScale(const int32_t handle, const float sourceScale, const float endScale) {
  if (StraightLaserObject *laser = getStraightLaser(handle)) laser->SetSourceEndScale(vec2{sourceScale, endScale});
}

void Stg_StLaser_SetPermitExpand(const int32_t handle, const int32_t enable) {
  if (StraightLaserObject *laser = getStraightLaser(handle)) laser->SetLaserExpand(enable != 0);
}

int32_t Stg_StLaser_GetPermitExpand(const int32_t handle) {
  StraightLaserObject *laser = getStraightLaser(handle);
  return laser && laser->GetLaserExpand() ? 1 : 0;
}

double Stg_StLaser_GetAngle(const int32_t handle) {
  StraightLaserObject *laser = getStraightLaser(handle);
  return laser ? Math::RadianToDegree(laser->GetLaserAngle()) : 0.0;
}

namespace {
LaserObject *getLaser(const int32_t handle) { return dynamic_cast<LaserObject *>(getStgShot(handle)); }
} // namespace

int32_t Stg_Laser_GetLength(const int32_t handle) {
  LaserObject *laser = getLaser(handle);
  return laser ? laser->GetLength() : 0;
}

int32_t Stg_Laser_GetRenderWidth(const int32_t handle) {
  LaserObject *laser = getLaser(handle);
  return laser ? laser->GetRenderWidth() : 0;
}

int32_t Stg_Laser_GetIntersectionWidth(const int32_t handle) {
  LaserObject *laser = getLaser(handle);
  return laser ? laser->GetIntersectionWidth() : 0;
}

void Stg_SetShotDeleteEventEnable(const int32_t kind, const int32_t enable) {
  StageController *stage = currentStage();
  if (!stage || kind < 0 || kind >= static_cast<int32_t>(ShotManager::TypeDelete::_Max)) return;
  stage->GetShotManager()->SetDeleteEventEnable(static_cast<ShotManager::TypeDelete>(kind), enable != 0);
}

void Stg_SetShotTextureFilter(const int32_t minFilter, const int32_t magFilter) {
  if (StageController *stage = currentStage()) stage->GetShotManager()->SetTextureFilter(toFilter(minFilter), toFilter(magFilter));
}

int32_t Stg_GetShotDataInfo(const int32_t shotDataId, const int32_t player, double *out) {
  ShotData *data = getShotData(shotDataId, player);
  if (!data || !out) return 0;
  const ShotDataFrame *frame = data->GetFrameCount() > 0 ? data->GetFrame(0) : nullptr;
  if (frame) {
    out[0] = frame->rcSrc_.left();
    out[1] = frame->rcSrc_.top();
    out[2] = frame->rcSrc_.right();
    out[3] = frame->rcSrc_.bottom();
  }
  out[4] = static_cast<double>(data->GetRenderType());
  out[5] = static_cast<double>(data->GetDelayRenderType());
  out[6] = data->GetAlpha();
  out[7] = static_cast<double>(static_cast<uint32_t>(data->GetDelayColor()));
  out[8] = data->GetDefaultDelayID();
  out[9] = static_cast<double>(data->GetFrameCount());
  out[10] = data->IsFixedAngle() ? 1.0 : 0.0;
  out[11] = Math::RadianToDegree(data->GetAngularVelocityMin());
  out[12] = Math::RadianToDegree(data->GetAngularVelocityMax());
  out[13] = static_cast<double>(data->GetIntersectionCircleList().size());
  return 1;
}

int32_t Stg_GetShotDataCircles(const int32_t shotDataId, const int32_t player, float *out, const int32_t max) {
  ShotData *data = getShotData(shotDataId, player);
  if (!data || !out || max <= 0) return 0;
  int32_t count = 0;
  for (const geometry::Circle &circle : data->GetIntersectionCircleList()) {
    if (count >= max) break;
    out[count * 3] = circle.GetX();
    out[count * 3 + 1] = circle.GetY();
    out[count * 3 + 2] = circle.GetR();
    ++count;
  }
  return count;
}
