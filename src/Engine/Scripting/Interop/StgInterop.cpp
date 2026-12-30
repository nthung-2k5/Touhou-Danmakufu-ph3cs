#include "Scripting/Interop/StgInterop.hpp"
#include "Core/Log.hpp"
#include "Stage/MovePatterns.hpp"
#include "Utility/FpsController.hpp"
#include <cmath>
#include "Audio/Audio.hpp"
#include "Scripting/ScriptWorld.hpp"
#include "Scripting/Interop/AudioInterop.hpp"
#include "Scripting/Interop/DxScriptInterop.hpp"

#include "Graphics/Texture.hpp"
#include "Input/Input.hpp"
#include "Stage/Enemy.hpp"
#include "Stage/Item/ItemManager.hpp"
#include "Stage/Item/ItemObject.hpp"
#include "Stage/Player.hpp"
#include "Stage/Fire.hpp"
#include "Stage/Shot/ShotManager.hpp"
#include "Stage/Shot/ShotData.hpp"
#include "Stage/Shot/ShotObject.hpp"
#include "Stage/Shot/NormalShot.hpp"
#include "Stage/Shot/Laser.hpp"
#include "Stage/Shot/CurveLaser.hpp"
#include "Stage/Shot/PatternGenerator.hpp"
#include "Engine.hpp"

using namespace danmakufu;
using namespace danmakufu::stage;

namespace {
// The stage the scripts play on (null before the first initialize).
StageController *currentStage() { return engine().scriptWorld().stage(); }

script::DrawableObject *getStgObject(const int32_t handle) {
  StageController *stage = currentStage();
  if (!stage) return nullptr;

  return dynamic_cast<script::DrawableObject *>(stage->GetMainObjectManager()->GetObjectPointer(handle));
}

script::PrimitiveObject *getStgPrimitive(const int32_t handle) {
  return dynamic_cast<script::PrimitiveObject *>(getStgObject(handle));
}

script::SpriteObject2D *getStgSprite2D(const int32_t handle) {
  return dynamic_cast<script::SpriteObject2D *>(getStgObject(handle));
}

PlayerObject *getStgPlayer(const int32_t handle) { return dynamic_cast<PlayerObject *>(getStgObject(handle)); }

// MoveObject is a sibling of script::DrawableObject under multiple inheritance (ShotObject/
// ItemObject/EnemyObject/PlayerObject all derive both), not a base of it - this needs
// its own dynamic_cast straight from the script::ObjectBase pointer, not chained through
// getStgObject()'s script::DrawableObject*.
MoveObject *getStgMoveObject(const int32_t handle) {
  StageController *stage = currentStage();
  if (!stage) return nullptr;

  return dynamic_cast<MoveObject *>(stage->GetMainObjectManager()->GetObjectPointer(handle));
}

EnemyObject *getStgEnemy(const int32_t handle) { return dynamic_cast<EnemyObject *>(getStgObject(handle)); }
} // namespace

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

int32_t Stg_Animation_Attach(const int32_t handle, const char *pathUtf8) {
  StageController *stage = currentStage();
  if (!stage || !pathUtf8) return 0;
  return stage->GetAnimators().attach(*stage, handle, pathUtf8) ? 1 : 0;
}

void Stg_Animation_Detach(const int32_t handle) {
  if (StageController *stage = currentStage()) stage->GetAnimators().detach(handle);
}

void Stg_Animation_Set(const int32_t handle, const char *name, const double value) {
  StageController *stage = currentStage();
  if (stage && name) stage->GetAnimators().set(handle, name, value);
}

int32_t Stg_Animation_IsPlaying(const int32_t handle, const char *name) {
  StageController *stage = currentStage();
  return stage && name && stage->GetAnimators().clip(handle) == name ? 1 : 0;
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

void Stg_Object_Delete(const int32_t handle) {
  StageController *stage = currentStage();
  if (stage) stage->GetMainObjectManager()->DeleteObject(handle);
}

float Stg_Object_GetX(const int32_t handle) {
  script::DrawableObject *obj = getStgObject(handle);
  return obj ? obj->GetPosition().x : 0.f;
}

float Stg_Object_GetY(const int32_t handle) {
  script::DrawableObject *obj = getStgObject(handle);
  return obj ? obj->GetPosition().y : 0.f;
}

void Stg_Object_SetX(const int32_t handle, const float x) {
  if (script::DrawableObject *obj = getStgObject(handle)) obj->SetX(x);
}

void Stg_Object_SetY(const int32_t handle, const float y) {
  if (script::DrawableObject *obj = getStgObject(handle)) obj->SetY(y);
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

void Stg_Object_SetTexture(const int32_t handle, const char *pathUtf8) {
  script::PrimitiveObject *obj = getStgPrimitive(handle);
  if (!obj || !pathUtf8) return;

  const Rc<Texture> texture = TextureManager::instance().createFromFile(pathUtf8, true);
  if (texture && texture->state() != AssetState::Error) {
    obj->SetTexture(texture);
    if (auto *enemy = dynamic_cast<EnemyObject *>(obj)) enemy->OnTextureSet();
  }
}

void Stg_Object_SetAlpha(const int32_t handle, const int32_t alpha) {
  if (script::DrawableObject *obj = getStgObject(handle)) obj->SetAlpha(alpha);
}

void Stg_Object_SetColor(const int32_t handle, const int32_t r, const int32_t g, const int32_t b) {
  if (script::DrawableObject *obj = getStgObject(handle)) obj->SetColor(r, g, b);
}

void Stg_Object_SetVisible(const int32_t handle, const int32_t visible) {
  if (script::DrawableObject *obj = getStgObject(handle)) obj->SetVisible(visible != 0);
}

void Stg_Object_SetScale(const int32_t handle, const float x, const float y) {
  if (script::DrawableObject *obj = getStgObject(handle)) obj->SetScale(vec3{x, y, 1.f});
}

void Stg_Object_SetAngleZ(const int32_t handle, const float degrees) {
  if (script::DrawableObject *obj = getStgObject(handle)) obj->SetAngleZ(degrees);
}

int32_t Stg_Object_GetLooks(const int32_t handle, double *out) {
  script::DrawableObject *obj = getStgObject(handle);
  if (!obj || !out) return 0;
  const ArgbColor color = obj->GetColorARGB();
  const vec3 &scale = obj->GetScale();
  out[0] = static_cast<double>((color >> 24) & 0xff);
  out[1] = static_cast<double>((color >> 16) & 0xff);
  out[2] = static_cast<double>((color >> 8) & 0xff);
  out[3] = static_cast<double>(color & 0xff);
  out[4] = scale.x;
  out[5] = scale.y;
  out[6] = Math::RadianToDegree(static_cast<double>(obj->GetAngle().z));
  return 1;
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

int32_t Stg_Object_GetType(const int32_t handle) {
  script::DrawableObject *obj = getStgObject(handle);
  return obj ? static_cast<int32_t>(obj->GetObjectType()) : static_cast<int32_t>(TypeObject::Invalid);
}

int32_t Stg_Object_GetExistFrame(const int32_t handle) {
  script::DrawableObject *obj = getStgObject(handle);
  return obj ? static_cast<int32_t>(obj->GetExistFrame()) : 0;
}

void Stg_Object_SetBlendMode(const int32_t handle, const int32_t mode) {
  if (script::DrawableObject *obj = getStgObject(handle)) obj->SetBlendType(static_cast<BlendMode>(mode));
}

int32_t Stg_CreatePlayer() {
  StageController *stage = currentStage();
  return stage ? stage->GetMainObjectManager()->CreatePlayerObject() : -1;
}

void Stg_Sprite_SetSourceRect(const int32_t handle, const float x, const float y, const float w, const float h) {
  if (script::SpriteObject2D *sprite = getStgSprite2D(handle)) {
    if (Sprite2D *ptr = sprite->GetSpritePointer()) {
      ptr->sourceRect(rect{x, y, w, h});
    }
  }
}

void Stg_Sprite_SetDestRect(const int32_t handle, const float x, const float y, const float w, const float h) {
  if (script::SpriteObject2D *sprite = getStgSprite2D(handle)) {
    if (Sprite2D *ptr = sprite->GetSpritePointer()) ptr->destinationRect(rect{x, y, w, h});
  }
}

double Stg_Player_GetLife(const int32_t handle) {
  PlayerObject *player = getStgPlayer(handle);
  return player ? player->GetLife() : 0.0;
}

void Stg_Player_SetLife(const int32_t handle, const double life) {
  if (PlayerObject *player = getStgPlayer(handle)) player->SetLife(life);
}

double Stg_Player_GetSpell(const int32_t handle) {
  PlayerObject *player = getStgPlayer(handle);
  return player ? player->GetSpell() : 0.0;
}

void Stg_Player_SetSpell(const int32_t handle, const double spell) {
  if (PlayerObject *player = getStgPlayer(handle)) player->SetSpell(spell);
}

double Stg_Player_GetPower(const int32_t handle) {
  PlayerObject *player = getStgPlayer(handle);
  return player ? player->GetPower() : 0.0;
}

void Stg_Player_SetPower(const int32_t handle, const double power) {
  if (PlayerObject *player = getStgPlayer(handle)) player->SetPower(power);
}

int32_t Stg_Player_GetState(const int32_t handle) {
  PlayerObject *player = getStgPlayer(handle);
  return player ? player->GetState() : PlayerObject::STATE_END;
}

int32_t Stg_Player_Continue(const int32_t handle, const double life) {
  PlayerObject *player = getStgPlayer(handle);
  if (!player) return 0;
  player->Continue(life);
  return 1;
}

int32_t Stg_Player_GetInvincibilityFrame(const int32_t handle) {
  PlayerObject *player = getStgPlayer(handle);
  return player ? player->GetInvincibilityFrame() : 0;
}

void Stg_Player_EndSpell(const int32_t handle) {
  if (PlayerObject *player = getStgPlayer(handle)) player->EndSpell();
}

namespace {
Rc<PlayerSpellObject> getStgSpell(const int32_t handle) {
  StageController *stage = currentStage();
  return stage ? std::dynamic_pointer_cast<PlayerSpellObject>(stage->GetMainRenderObject(handle)) : nullptr;
}
} // namespace

int32_t Stg_Spell_Create() {
  StageController *stage = currentStage();
  if (!stage) return -1;

  Rc<PlayerSpellObject> obj(new PlayerSpellObject(stage));
  return stage->GetMainObjectManager()->AddObject(obj);
}

void Stg_Spell_SetDamage(const int32_t handle, const double damage) {
  if (auto spell = getStgSpell(handle)) spell->SetDamage(damage);
}

void Stg_Spell_SetEraseShot(const int32_t handle, const int32_t erase) {
  if (auto spell = getStgSpell(handle)) spell->SetEraseShot(erase != 0);
}

namespace {
geometry::RoundedBox rectShape(const float x, const float y, const float width, const float height, const float angle,
                       const float cornerRadius) {
  return geometry::RoundedBox::Rect(x, y, width, height, static_cast<float>(Math::DegreeToRadian(angle)), cornerRadius);
}

// A new hit area of a rounded box shape for `owner`; nothing if the shape has no area
Rc<BoxTarget> boxTarget(const IntersectionTarget::Type type, const Rc<IntersectionObject> &owner,
                                        const geometry::RoundedBox &box) {
  if (!box.HasArea()) return nullptr;
  auto target = std::make_shared<BoxTarget>();
  target->SetTargetType(type);
  target->SetObject(owner);
  target->SetBox(box);
  return target;
}

void addSpellBox(const int32_t handle, const geometry::RoundedBox &box) {
  StageController *stage = currentStage();
  auto spell = getStgSpell(handle);
  if (!stage || !spell) return;
  if (auto target = boxTarget(IntersectionTarget::TYPE_PLAYER_SPELL, spell, box))
    stage->GetIntersectionManager()->AddTarget(target);
}
} // namespace

void Stg_Spell_SetIntersectionRect(const int32_t handle, const float x, const float y, const float width, const float height,
                                   const float angle, const float cornerRadius) {
  addSpellBox(handle, rectShape(x, y, width, height, angle, cornerRadius));
}

void Stg_Spell_SetIntersectionCapsule(const int32_t handle, const float x1, const float y1, const float x2, const float y2,
                                      const float radius) {
  addSpellBox(handle, geometry::RoundedBox::Capsule(x1, y1, x2, y2, radius));
}

void Stg_Spell_SetIntersectionCircle(const int32_t handle, const float x, const float y, const float radius) {
  StageController *stage = currentStage();
  auto spell = getStgSpell(handle);
  if (!stage || !spell) return;

  Rc<CircleTarget> target(new CircleTarget());
  target->SetTargetType(IntersectionTarget::TYPE_PLAYER_SPELL);
  target->SetObject(spell);
  target->SetCircle(geometry::Circle(x, y, radius));
  stage->GetIntersectionManager()->AddTarget(target);
}

int32_t Stg_GetEnemyIntersectionPosition(const float x, const float y, float *out2) {
  StageController *stage = currentStage();
  if (!stage || !out2) return 0;

  bool found = false;
  int64_t best = 0;
  for (IntersectionTargetPoint &point : *stage->GetIntersectionManager()->GetAllEnemyTargetPoint()) {
    auto obj = point.GetObjectRef().lock();
    if (!obj || !obj->GetEnableGetIntersectionPosition()) continue;

    const ivec2 &pos = point.GetPoint();
    const int64_t dx = pos.x - static_cast<int64_t>(x), dy = pos.y - static_cast<int64_t>(y);
    const int64_t dist = dx * dx + dy * dy;
    if (!found || dist < best) {
      found = true;
      best = dist;
      out2[0] = static_cast<float>(pos.x);
      out2[1] = static_cast<float>(pos.y);
    }
  }
  return found ? 1 : 0;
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

int32_t Stg_GetEnemyIntersectionPositions(const float x, const float y, const int32_t count, float *out) {
  StageController *stage = currentStage();
  if (!stage || !out || count <= 0) return 0;

  Vec<std::pair<int64_t, std::pair<float, float>>> found;
  for (IntersectionTargetPoint &point : *stage->GetIntersectionManager()->GetAllEnemyTargetPoint()) {
    auto obj = point.GetObjectRef().lock();
    if (!obj || !obj->GetEnableGetIntersectionPosition()) continue;

    const ivec2 &pos = point.GetPoint();
    const int64_t dx = pos.x - static_cast<int64_t>(x), dy = pos.y - static_cast<int64_t>(y);
    found.push_back({dx * dx + dy * dy, {static_cast<float>(pos.x), static_cast<float>(pos.y)}});
  }
  std::stable_sort(found.begin(), found.end(), [](const auto &a, const auto &b) { return a.first < b.first; });

  const int32_t n = std::min<int32_t>(count, static_cast<int32_t>(found.size()));
  for (int32_t i = 0; i < n; ++i) {
    out[2 * i] = found[i].second.first;
    out[2 * i + 1] = found[i].second.second;
  }
  return n;
}

void Stg_SetWorldShake(const float x, const float y) { engine().graphics().worldShake(vec2{x, y}); }

void Stg_SetHitboxDisplay(const int32_t enable) {
  if (StageController *stage = currentStage()) {
    stage->GetIntersectionManager()->SetEnableVisualizer(enable != 0);
  }
}

int32_t Stg_GetHitboxDisplay() {
  StageController *stage = currentStage();
  return stage && stage->GetIntersectionManager()->IsEnableVisualizer();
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

void Stg_SetPaused(const int32_t paused) { engine().scriptWorld().harness().setPaused(paused != 0); }

void Stg_SetSlowSkip(const int32_t skip) { engine().scriptWorld().harness().setSlowSkip(skip != 0); }

int32_t Stg_GetCurrentFps() { return static_cast<int32_t>(std::lround(engine().fps().currentWorkFps())); }

int32_t Stg_GetCurrentRenderFps() { return static_cast<int32_t>(std::lround(engine().fps().currentRenderFps())); }

int32_t Stg_IsFastMode() { return engine().fps().isFastMode(); }

int32_t Stg_GetStageFrame() {
  StageController *stage = currentStage();
  return stage ? static_cast<int32_t>(stage->GetStageInformation()->GetCurrentFrame()) : 0;
}

int32_t Stg_GetPaused() { return engine().scriptWorld().harness().isPaused() ? 1 : 0; }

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

void Stg_Player_SetClip(const int32_t handle, const int32_t left, const int32_t top, const int32_t right, const int32_t bottom) {
  if (PlayerObject *player = getStgPlayer(handle)) player->SetClip(irect::fromLTRB(left, top, right, bottom));
}

void Stg_Player_SetRebirthLossFrame(const int32_t handle, const int32_t frame) {
  if (PlayerObject *player = getStgPlayer(handle)) player->SetRebirthLossFrame(frame);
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
IntersectionObject *getIntersectionObject(const int32_t handle) {
  StageController *stage = currentStage();
  return stage ? dynamic_cast<IntersectionObject *>(stage->GetMainObjectManager()->GetObject(handle).get()) : nullptr;
}
} // namespace

int32_t Stg_Col_IsIntersected(const int32_t handle) {
  IntersectionObject *obj = getIntersectionObject(handle);
  return obj && obj->IsIntersected();
}

int32_t Stg_Col_GetIntersectedCount(const int32_t handle) {
  IntersectionObject *obj = getIntersectionObject(handle);
  return obj ? static_cast<int32_t>(obj->GetIntersectedCount()) : 0;
}

int32_t Stg_Col_GetIntersectedEnemies(const int32_t handle, int32_t *out, const int32_t max) {
  IntersectionObject *obj = getIntersectionObject(handle);
  if (!obj || !out || max <= 0) return 0;
  int32_t n = 0;
  for (const std::weak_ptr<IntersectionObject> &weak : obj->GetIntersectedIdList()) {
    const std::shared_ptr<IntersectionObject> other = weak.lock();
    if (!other || n >= max) continue;
    if (auto *enemy = dynamic_cast<EnemyObject *>(other.get())) out[n++] = enemy->GetObjectID();
  }
  return n;
}

int32_t Stg_Col_GetIntersectedShots(const int32_t handle, const int32_t owner, int32_t *out, const int32_t max) {
  IntersectionObject *obj = getIntersectionObject(handle);
  if (!obj || !out || max <= 0) return 0;
  const int typeOwner = owner == 0 ? ShotObject::OWNER_PLAYER : ShotObject::OWNER_ENEMY;
  int32_t n = 0;
  for (const std::weak_ptr<IntersectionObject> &weak : obj->GetIntersectedIdList()) {
    const std::shared_ptr<IntersectionObject> other = weak.lock();
    if (!other || n >= max) continue;
    if (auto *shot = dynamic_cast<ShotObject *>(other.get())) {
      if (shot->GetOwnerType() == typeOwner) out[n++] = shot->GetObjectID();
    }
  }
  return n;
}

int32_t Stg_Col_AreIntersecting(const int32_t handleA, const int32_t handleB, const int32_t all) {
  IntersectionObject *a = getIntersectionObject(handleA);
  IntersectionObject *b = getIntersectionObject(handleB);
  if (!a || !b) return 0;

  // Only the hit areas that are switched on count. Shots say what theirs are; an object that does not (an enemy, the player) is
  // taken to have the areas it registered: for an enemy the one player shots hit this frame, and the circles that follow the object.
  using Targets = Vec<Rc<IntersectionTarget>>;
  const auto active = [](IntersectionObject *obj) {
    Targets targets;
    for (const auto &[enabled, target] : obj->GetIntersectionTargetList()) {
      if (enabled && target) targets.push_back(target);
    }
    if (targets.empty()) {
      if (auto *enemy = dynamic_cast<EnemyObject *>(obj)) {
        for (const auto &weak : *enemy->GetIntersectionListShot()) {
          if (auto target = weak.lock()) targets.push_back(target);
        }
      }
      for (size_t i = 0; i < obj->GetIntersectionRelativeTargetCount(); ++i) {
        if (auto target = obj->GetIntersectionRelativeTarget(i)) targets.push_back(target);
      }
    }
    return targets;
  };
  const Targets targetsA = active(a);
  const Targets targetsB = active(b);

  if (!all) {
    for (const Rc<IntersectionTarget> &ta : targetsA) {
      for (const Rc<IntersectionTarget> &tb : targetsB) {
        if (IntersectionManager::IsIntersected(ta.get(), tb.get())) return 1;
      }
    }
    return 0;
  }

  // Every hit area of both has to touch at least one of the other's
  Vec<bool> hitA(targetsA.size(), false), hitB(targetsB.size(), false);
  for (size_t i = 0; i < targetsA.size(); ++i) {
    for (size_t j = 0; j < targetsB.size(); ++j) {
      if (IntersectionManager::IsIntersected(targetsA[i].get(), targetsB[j].get())) hitA[i] = hitB[j] = true;
    }
  }
  return std::ranges::all_of(hitA, [](const bool hit) { return hit; }) && std::ranges::all_of(hitB, [](const bool hit) { return hit; });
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

void Stg_Player_SetSpeed(const int32_t handle, const double fast, const double slow) {
  if (PlayerObject *player = getStgPlayer(handle)) {
    player->SetFastSpeed(fast);
    player->SetSlowSpeed(slow);
  }
}

void Stg_Player_SetForbidShot(const int32_t handle, const int32_t forbid) {
  if (PlayerObject *player = getStgPlayer(handle)) player->SetForbidShot(forbid != 0);
}

void Stg_Player_SetForbidSpell(const int32_t handle, const int32_t forbid) {
  if (PlayerObject *player = getStgPlayer(handle)) player->SetForbidSpell(forbid != 0);
}

int32_t Stg_Player_IsPermitShot(const int32_t handle) {
  PlayerObject *player = getStgPlayer(handle);
  return player && player->IsPermitShot();
}

int32_t Stg_Player_CallSpell(const int32_t handle) {
  PlayerObject *player = getStgPlayer(handle);
  return player && player->CallSpell();
}

int32_t Stg_Player_IsPermitSpell(const int32_t handle) {
  PlayerObject *player = getStgPlayer(handle);
  return player && player->IsPermitSpell();
}

int32_t Stg_Player_IsWaitLastSpell(const int32_t handle) {
  PlayerObject *player = getStgPlayer(handle);
  return player && player->IsWaitLastSpell();
}

int32_t Stg_Player_IsSpellActive(const int32_t handle) {
  PlayerObject *player = getStgPlayer(handle);
  if (!player) return 0;
  const auto spell = player->GetSpellManageObject();
  return spell && !spell->IsDeleted();
}

void Stg_Player_SetItemScope(const int32_t handle, const double radius) {
  if (PlayerObject *player = getStgPlayer(handle)) player->SetItemIntersectionRadius(radius);
}

void Stg_Player_SetInvincibleGraze(const int32_t handle, const int32_t enable) {
  if (PlayerObject *player = getStgPlayer(handle)) player->SetEnableInvincibleGraze(enable != 0);
}

void Stg_Player_SetEraseShotOnHit(const int32_t handle, const int32_t enable) {
  if (PlayerObject *player = getStgPlayer(handle)) player->SetDeleteShotOnHit(enable != 0);
}

void Stg_Player_SetStateEndEnable(const int32_t handle, const int32_t enable) {
  if (PlayerObject *player = getStgPlayer(handle)) player->SetEnableStateEnd(enable != 0);
}

void Stg_Player_SetShootdownEventEnable(const int32_t handle, const int32_t enable) {
  if (PlayerObject *player = getStgPlayer(handle)) player->SetEnableShootdownEvent(enable != 0);
}

void Stg_Player_SetRebirthPosition(const int32_t handle, const double x, const double y) {
  if (PlayerObject *player = getStgPlayer(handle)) player->SetRebirthPosition(x, y);
}

void Stg_Player_Kill(const int32_t handle) {
  if (PlayerObject *player = getStgPlayer(handle)) player->KillSelf(script::ID_INVALID);
}

void Stg_Player_SetDownStateFrame(const int32_t handle, const int32_t frames) {
  if (PlayerObject *player = getStgPlayer(handle)) player->SetDownStateFrame(frames);
}

int32_t Stg_Player_GetItemCollectY(const int32_t handle) {
  PlayerObject *player = getStgPlayer(handle);
  return player ? player->GetAutoItemCollectY() : -1;
}

double Stg_Player_GetSpeed(const int32_t handle, const int32_t slow) {
  PlayerObject *player = getStgPlayer(handle);
  if (!player) return 0.0;
  return slow ? player->GetSlowSpeed() : player->GetFastSpeed();
}

int32_t Stg_Player_GetClip(const int32_t handle, const int32_t side) {
  PlayerObject *player = getStgPlayer(handle);
  if (!player) return 0;
  const irect *clip = player->GetClip();
  switch (side) {
  case 0: return clip->left();
  case 1: return clip->top();
  case 2: return clip->right();
  default: return clip->bottom();
  }
}

void Stg_CollectItemsAll() {
  if (StageController *stage = currentStage()) stage->GetItemManager()->CollectItemsAll();
}

void Stg_CollectItemsInCircle(const float x, const float y, const float radius) {
  if (StageController *stage = currentStage()) {
    stage->GetItemManager()->CollectItemsInCircle(geometry::Circle(x, y, radius));
  }
}

void Stg_CancelCollectItems() {
  if (StageController *stage = currentStage()) stage->GetItemManager()->CancelCollectItems();
}

void Stg_SetItemAutoDeleteClip(const int32_t left, const int32_t top, const int32_t right, const int32_t bottom) {
  if (StageController *stage = currentStage()) {
    stage->GetItemManager()->SetItemDeleteClip(irect::fromLTRB(-left, -top, right, bottom));
  }
}

void Stg_SetEnemyAutoDeleteClip(const int32_t left, const int32_t top, const int32_t right, const int32_t bottom) {
  if (StageController *stage = currentStage()) {
    stage->GetEnemyManager()->SetEnemyDeleteClip(irect::fromLTRB(-left, -top, right, bottom));
  }
}

namespace {
int32_t copyIds(const Vec<int> &ids, int32_t *out, const int32_t max) {
  const int32_t n = std::min<int32_t>(max, static_cast<int32_t>(ids.size()));
  for (int32_t i = 0; i < n; ++i) out[i] = ids[i];
  return n;
}
} // namespace

int32_t Stg_GetAllEnemyId(int32_t *out, const int32_t max) {
  StageController *stage = currentStage();
  if (!stage || !out || max <= 0) return 0;
  Vec<int> ids;
  for (const Rc<EnemyObject> &enemy : stage->GetEnemyManager()->GetEnemyList()) {
    if (!enemy->IsDeleted()) ids.push_back(enemy->GetObjectID());
  }
  return copyIds(ids, out, max);
}

int32_t Stg_GetAllShotId(const int32_t owner, int32_t *out, const int32_t max) {
  StageController *stage = currentStage();
  if (!stage || !out || max <= 0) return 0;
  const int typeOwner = owner == 0 ? ShotObject::OWNER_PLAYER : owner == 1 ? ShotObject::OWNER_ENEMY : ShotObject::OWNER_NULL;
  return copyIds(stage->GetShotManager()->GetShotIdInCircle(typeOwner, 0, 0, std::nullopt), out, max);
}

int32_t Stg_GetAllItemId(int32_t *out, const int32_t max) {
  StageController *stage = currentStage();
  if (!stage || !out || max <= 0) return 0;
  return copyIds(stage->GetItemManager()->GetItemIdInCircle(0, 0, std::nullopt, std::nullopt), out, max);
}

int32_t Stg_GetItemIdInCircle(
  const float x, const float y, const float radius, const int32_t itemType, const int32_t hasType, int32_t *out, const int32_t max
) {
  StageController *stage = currentStage();
  if (!stage || !out || max <= 0) return 0;
  std::optional<ItemType> type;
  if (hasType) type = static_cast<ItemType>(itemType);
  return copyIds(stage->GetItemManager()->GetItemIdInCircle(static_cast<int>(x), static_cast<int>(y), static_cast<int>(radius), type), out, max);
}

void Stg_Enemy_SetDeleteFrame(const int32_t handle, const int32_t frames) {
  if (auto *enemy = dynamic_cast<EnemyObject *>(getStgObject(handle))) enemy->SetAutoDeleteFrame(frames);
}

void Stg_Enemy_SetMaximumDamage(const int32_t handle, const double damage) {
  if (auto *enemy = dynamic_cast<EnemyObject *>(getStgObject(handle))) enemy->SetMaximumDamage(damage);
}

void Stg_Enemy_AddLifeEx(const int32_t handle, const double delta) {
  if (auto *enemy = dynamic_cast<EnemyObject *>(getStgObject(handle))) enemy->AddLife2(delta);
}

void Stg_Enemy_SetDamageRateByShotData(const int32_t handle, const int32_t shotDataId, const double rate) {
  if (auto *enemy = dynamic_cast<EnemyObject *>(getStgObject(handle))) enemy->SetShotDamageRateByShotDataID(shotDataId, rate);
}

void Stg_Enemy_SetIntersectionPositionFetching(const int32_t handle, const int32_t enable) {
  if (auto *enemy = dynamic_cast<EnemyObject *>(getStgObject(handle))) enemy->SetEnableGetIntersectionPosition(enable != 0);
}

void Stg_Player_ClearIntersection(const int32_t handle) {
  if (PlayerObject *player = getStgPlayer(handle)) player->ClearIntersectionRelativeTarget();
}

int32_t Stg_Player_GetRebirthFrame(const int32_t handle) {
  PlayerObject *player = getStgPlayer(handle);
  return player ? player->GetRebirthFrame() : 0;
}

void Stg_Player_SetRebirthFrame(const int32_t handle, const int32_t frame) {
  if (PlayerObject *player = getStgPlayer(handle)) player->SetRebirthFrame(frame);
}

void Stg_Player_SetItemCollectY(const int32_t handle, const int32_t y) {
  if (PlayerObject *player = getStgPlayer(handle)) player->SetAutoItemCollectY(y);
}

void Stg_Player_SetInvincibilityFrame(const int32_t handle, const int32_t frame) {
  if (PlayerObject *player = getStgPlayer(handle)) player->SetInvincibilityFrame(frame);
}

int32_t Stg_Input_GetVirtualKeyState(const int32_t key) {
  return static_cast<int32_t>(Input::instance().getVirtualKeyState(static_cast<VirtualKey>(key)));
}

int32_t Stg_LoadItemData(const char *pathUtf8) {
  StageController *stage = currentStage();
  if (!stage || !pathUtf8) return 0;

  return stage->GetItemManager()->LoadItemData(pathUtf8) ? 1 : 0;
}

int32_t Stg_CreateItemA1(const int32_t itemType, const float x, const float y, const int64_t score) {
  StageController *stage = currentStage();
  if (!stage) return -1;

  ItemManager *itemManager = stage->GetItemManager();
  if (itemManager->GetItemCount() >= ItemManager::ITEM_MAX) return -1;

  Rc<ItemObject> obj = itemManager->CreateItem(static_cast<ItemType>(itemType));
  const int id = stage->GetMainObjectManager()->AddObject(obj);
  if (id < 0) return -1;

  itemManager->AddItem(obj);

  obj->SetX(x);
  obj->SetY(y);
  obj->score = score;
  obj->SetToPosition(Math::DVec2{static_cast<double>(x), static_cast<double>(y) - 128});

  return id;
}

int32_t Stg_CreateItemU2(
  const int32_t imageId, const float x, const float y, const float destX, const float destY, const int64_t score
) {
  const int32_t id = Stg_CreateItemU1(imageId, x, y, score);
  if (id < 0) return id;

  if (auto obj = std::dynamic_pointer_cast<ItemObject>(currentStage()->GetMainObjectManager()->GetObject(id))) {
    obj->SetMoveType(ItemPattern::ItemMoveType::ToPosition); // whatever the sheet's start_move says
    obj->SetToPosition(Math::DVec2{static_cast<double>(destX), static_cast<double>(destY)});
  }
  return id;
}

void Stg_SetDefaultBonusItemEnable(const int32_t enable) {
  if (StageController *stage = currentStage()) stage->GetItemManager()->useDefaultBonusItem = enable != 0;
}

int32_t Stg_SetBonusItem(const int32_t id) {
  StageController *stage = currentStage();
  return stage && stage->GetItemManager()->SetBonusItem(id) ? 1 : 0;
}

static ItemObject *getStgItem(const int32_t handle) {
  StageController *stage = currentStage();
  if (!stage) return nullptr;
  return dynamic_cast<ItemObject *>(stage->GetMainObjectManager()->GetObject(handle).get());
}

void Stg_Item_SetRenderScoreEnable(const int32_t handle, const int32_t enable) {
  if (ItemObject *item = getStgItem(handle)) item->useDefaultScoreText = enable != 0;
}

void Stg_Item_SetScale(const int32_t handle, const float scale) {
  if (ItemObject *item = getStgItem(handle)) item->SetScale(vec3{scale, scale, 1.f});
}

void Stg_Item_SetAngleZ(const int32_t handle, const float degrees) {
  if (ItemObject *item = getStgItem(handle)) {
    vec3 angle = item->GetAngle();
    angle.z = glm::radians(degrees);
    item->SetAngle(angle);
  }
}

void Stg_Item_MoveToPlayer(const int32_t handle) {
  if (ItemObject *item = getStgItem(handle)) item->SetMoveType(ItemPattern::ItemMoveType::ToPlayer);
}

int32_t Stg_CreateItemU1(const int32_t imageId, const float x, const float y, const int64_t score) {
  StageController *stage = currentStage();
  if (!stage) return -1;

  ItemManager *itemManager = stage->GetItemManager();
  if (itemManager->GetItemCount() >= ItemManager::ITEM_MAX) return -1;

  Rc<ItemObject> obj = itemManager->CreateSheetItem(imageId);
  const int id = stage->GetMainObjectManager()->AddObject(obj);
  if (id < 0) return -1;

  itemManager->AddItem(obj);

  obj->SetX(x);
  obj->SetY(y);
  obj->score = score;
  obj->SetToPosition(Math::DVec2{static_cast<double>(x), static_cast<double>(y) - 128});

  return id;
}

int32_t Stg_CreateItemScore(const int64_t score, const float x, const float y) {
  StageController *stage = currentStage();
  if (!stage) return -1;

  ItemManager *itemManager = stage->GetItemManager();
  if (itemManager->GetItemCount() >= ItemManager::ITEM_MAX) return -1;

  Rc<ScoreTextItem> obj(new ScoreTextItem(stage));
  const int id = stage->GetMainObjectManager()->AddObject(obj);
  if (id < 0) return -1;

  itemManager->AddItem(obj);
  obj->SetX(x);
  obj->SetY(y);
  obj->score = score;

  return id;
}

namespace {
// What ph3sx's ObjMove_Set* functions do: the value goes into the pattern the object moves by, and a pattern of another kind is
// turned into the kind that has it (AddPattern with no delay activates the new one from the old one, so the motion carries over).
AnglePattern *angleOf(MoveObject *obj) {
  if (auto *pattern = dynamic_cast<AnglePattern *>(obj->GetPattern())) return pattern;
  obj->AddPattern(0, std::make_unique<AnglePattern>(obj));
  return dynamic_cast<AnglePattern *>(obj->GetPattern());
}

// The vector (x, y) with the length `length`, along its own direction or, when it has none, along `heading`.
void resizeVector(double &x, double &y, const double length, const double heading) {
  const double current = std::hypot(x, y);
  if (current > 0) {
    x *= length / current;
    y *= length / current;
  } else {
    x = length * std::cos(heading);
    y = length * std::sin(heading);
  }
}

// Sets the velocity (vx, vy) of a pattern of the XY kinds, turning it back by the angle offset of an XY_Angle pattern.
void setVelocityXY(XYPattern *pattern, const double vx, const double vy) {
  if (auto *withAngle = dynamic_cast<XYAnglePattern *>(pattern)) {
    withAngle->SetSpeedXY(vx, vy);
  } else {
    pattern->SetSpeedX(vx);
    pattern->SetSpeedY(vy);
  }
}
} // namespace

void Stg_Object_SetSpeed(const int32_t handle, const double speed) {
  MoveObject *obj = getStgMoveObject(handle);
  if (!obj) return;
  if (auto *xy = dynamic_cast<XYPattern *>(obj->GetPattern())) {
    double vx = xy->GetSpeedX(), vy = xy->GetSpeedY();
    resizeVector(vx, vy, speed, xy->GetDirectionAngle());
    setVelocityXY(xy, vx, vy);
    return;
  }
  angleOf(obj)->speed = speed;
}

void Stg_Object_SetDirectionAngle(const int32_t handle, const double angleDegrees) {
  MoveObject *obj = getStgMoveObject(handle);
  if (!obj) return;
  const double angle = Math::DegreeToRadian(angleDegrees);
  if (auto *xy = dynamic_cast<XYPattern *>(obj->GetPattern())) {
    const double speed = xy->GetSpeed();
    setVelocityXY(xy, std::cos(angle) * speed, std::sin(angle) * speed);
    return;
  }
  angleOf(obj)->SetDirectionAngle(angle);
}

double Stg_Object_GetSpeed(const int32_t handle) {
  MoveObject *obj = getStgMoveObject(handle);
  return obj ? obj->GetSpeed() : 0.0;
}

int32_t Stg_CreateEnemy(const int32_t isBoss) {
  StageController *stage = currentStage();
  if (!stage) return -1;

  Rc<EnemyObject> obj =
    isBoss ? Rc<EnemyObject>(new EnemyBossObject(stage)) : Rc<EnemyObject>(new EnemyObject(stage));
  const int id = stage->GetMainObjectManager()->AddObject(obj);
  if (id < 0) return -1;

  stage->GetEnemyManager()->AddEnemy(obj);

  return id;
}

namespace {
// 0 = both sides, 1 = the player's shots and spells only, 2 = the player only; anything else is taken as both
IntersectionObject::HitRoute hitRoute(const int32_t route) {
  switch (route) {
  case 1:
    return IntersectionObject::HitRoute::ToShot;
  case 2:
    return IntersectionObject::HitRoute::ToPlayer;
  default:
    return IntersectionObject::HitRoute::Both;
  }
}

void addEnemyRelativeBox(const int32_t handle, const int32_t route, const geometry::RoundedBox &box) {
  EnemyObject *obj = getStgEnemy(handle);
  if (!obj) return;
  if (auto target = boxTarget(IntersectionTarget::TYPE_ENEMY, obj->GetOwnObject(), box))
    obj->AddIntersectionRelativeTarget(target, hitRoute(route));
}
} // namespace

void Stg_Enemy_AddColliderCircle(const int32_t handle, const int32_t route, const float offsetX, const float offsetY,
                                 const float radius) {
  EnemyObject *obj = getStgEnemy(handle);
  if (!obj) return;

  Rc<CircleTarget> target(new CircleTarget());
  target->SetTargetType(IntersectionTarget::TYPE_ENEMY);
  target->SetObject(obj->GetOwnObject());
  target->SetCircle(geometry::Circle(offsetX, offsetY, radius));
  obj->AddIntersectionRelativeTarget(target, hitRoute(route));
}

void Stg_Enemy_AddColliderRect(const int32_t handle, const int32_t route, const float offsetX, const float offsetY,
                               const float width, const float height, const float angle, const float cornerRadius) {
  addEnemyRelativeBox(handle, route, rectShape(offsetX, offsetY, width, height, angle, cornerRadius));
}

void Stg_Enemy_AddColliderCapsule(const int32_t handle, const int32_t route, const float x1, const float y1, const float x2,
                                  const float y2, const float radius) {
  addEnemyRelativeBox(handle, route, geometry::RoundedBox::Capsule(x1, y1, x2, y2, radius));
}

void Stg_Enemy_ClearColliders(const int32_t handle) {
  if (EnemyObject *obj = getStgEnemy(handle)) obj->ClearIntersectionRelativeTarget();
}

double Stg_Enemy_GetLife(const int32_t handle) {
  EnemyObject *obj = getStgEnemy(handle);
  return obj ? obj->GetLife() : 0.0;
}

void Stg_Enemy_SetLife(const int32_t handle, const double life) {
  if (EnemyObject *obj = getStgEnemy(handle)) obj->SetLife(life);
}

void Stg_Enemy_AddLife(const int32_t handle, const double delta) {
  if (EnemyObject *obj = getStgEnemy(handle)) obj->AddLife(delta);
}

double Stg_Enemy_GetLifeDelta(const int32_t handle) {
  EnemyObject *obj = getStgEnemy(handle);
  return obj ? obj->GetLifeDelta() : 0.0;
}

void Stg_Enemy_SetAutoDelete(const int32_t handle, const int32_t enable) {
  if (EnemyObject *obj = getStgEnemy(handle)) obj->SetAutoDelete(enable != 0);
}

//****************************************************************************
// Stage queries, movement patterns, enemy/player collision
//****************************************************************************
int32_t Stg_GetPlayerObjectID() {
  StageController *stage = currentStage();
  return stage ? stage->GetMainObjectManager()->GetPlayerObjectID() : -1;
}

void Stg_GetStgFrame(int32_t *out4) {
  StageController *stage = currentStage();
  if (!stage || !out4) return;

  const irect *rc = stage->GetStageInformation()->GetStgFrameRect();
  out4[0] = rc->left();
  out4[1] = rc->top();
  out4[2] = rc->right();
  out4[3] = rc->bottom();
}

uint32_t Stg_Rand_GetSeed() {
  StageController *stage = currentStage();
  return stage ? stage->GetStageInformation()->GetRandProvider()->getSeed() : 0;
}

void Stg_Rand_SetSeed(const uint32_t seed) {
  if (StageController *stage = currentStage()) {
    stage->GetStageInformation()->GetRandProvider()->initialize(seed);
  }
}

void Stg_Replay_Start(const int32_t mode, const uint32_t *frames, const int32_t count) {
  stage::programCatalog().replayStart(mode);
  Input &input = Input::instance();
  if (mode == 0) {
    input.replayStop();
    return;
  }

  Vec<uint32_t> data;
  if (mode == 2 && frames && count > 0) data.assign(frames, frames + count);
  input.replayStart(mode == 2 ? Input::ReplayMode::Play : Input::ReplayMode::Record, MOVE(data));
}

int32_t Stg_Replay_GetFrameCount() { return static_cast<int32_t>(Input::instance().replayFrames().size()); }

int32_t Stg_Replay_CopyFrames(uint32_t *out, const int32_t capacity) {
  const Vec<uint32_t> &frames = Input::instance().replayFrames();
  const auto count = static_cast<int32_t>(std::min<size_t>(frames.size(), std::max(capacity, 0)));
  if (out && count > 0) std::copy_n(frames.begin(), count, out);
  return count;
}

int32_t Stg_Replay_ProgramRecordLength() { return static_cast<int32_t>(stage::programCatalog().replayRecord().size()); }

int32_t Stg_Replay_CopyProgramRecord(uint8_t *out, const int32_t capacity) {
  const String record = stage::programCatalog().replayRecord();
  const auto count = static_cast<int32_t>(std::min<size_t>(record.size(), std::max(capacity, 0)));
  if (out && count > 0) std::copy_n(reinterpret_cast<const uint8_t *>(record.data()), count, out);
  return count;
}

int32_t Stg_Replay_CheckPrograms(const uint8_t *record, const int32_t count, const int32_t hasRecord, const char *stage) {
  Option<String> programs;
  if (hasRecord) programs = String(reinterpret_cast<const char *>(record), record ? static_cast<size_t>(std::max(count, 0)) : 0);
  return stage::programCatalog().checkReplay(programs, stage ? stage : "the stage", true).empty() ? 1 : 0;
}

int32_t Stg_Replay_IsExhausted() { return Input::instance().replayExhausted() ? 1 : 0; }

void Stg_ResetStage() { engine().scriptWorld().resetStage(); }

void Stg_SetStgFrame(const int32_t left, const int32_t top, const int32_t right, const int32_t bottom) {
  StageController *stage = currentStage();
  if (stage) stage->GetStageInformation()->SetStgFrameRect(irect::fromLTRB(left, top, right, bottom));
}

int32_t Stg_Object_IsDeleted(const int32_t handle) {
  script::DrawableObject *obj = getStgObject(handle);
  return !obj || obj->IsDeleted() ? 1 : 0;
}

double Stg_Object_GetDirectionAngle(const int32_t handle) {
  MoveObject *obj = getStgMoveObject(handle);
  return obj ? Math::RadianToDegree(obj->GetDirectionAngle()) : 0.0;
}

double Stg_Rand(const double min, const double max) {
  StageController *stage = currentStage();
  if (!stage) return min;
  return stage->GetStageInformation()->GetRandProvider()->getReal(min, max);
}

int32_t Stg_RandInt(const int32_t min, const int32_t max) {
  StageController *stage = currentStage();
  if (!stage) return min;
  return static_cast<int32_t>(
    stage->GetStageInformation()->GetRandProvider()->getReal(static_cast<double>(min), max + 0.9999999)
  );
}

void Stg_Move_SetDestAtFrame(
  const int32_t handle, const double x, const double y, const int32_t frames, const int32_t lerpType
) {
  MoveObject *obj = getStgMoveObject(handle);
  if (!obj) return;

  const auto type = static_cast<Math::Lerp::Type>(std::max(0, lerpType));
  auto pattern = std::make_unique<LineFramePattern>(obj);
  pattern->SetAtFrame(x, y, frames, Math::Lerp::GetFunc<double, double>(type), Math::Lerp::GetFuncDifferential<double>(type));
  obj->SetPattern(MOVE(pattern));
}

void Stg_Move_SetAcceleration(const int32_t handle, const double acceleration) {
  MoveObject *obj = getStgMoveObject(handle);
  if (!obj) return;
  if (auto *xy = dynamic_cast<XYPattern *>(obj->GetPattern())) {
    resizeVector(xy->accelerationX, xy->accelerationY, acceleration, xy->GetDirectionAngle());
    return;
  }
  angleOf(obj)->acceleration = acceleration;
}

void Stg_Move_SetMaxSpeed(const int32_t handle, const double maxSpeed) {
  MoveObject *obj = getStgMoveObject(handle);
  if (!obj) return;
  if (auto *xy = dynamic_cast<XYPattern *>(obj->GetPattern())) {
    resizeVector(xy->maxSpeedX, xy->maxSpeedY, maxSpeed, xy->GetDirectionAngle());
    return;
  }
  angleOf(obj)->maxSpeed = maxSpeed;
}

void Stg_Move_SetAngularVelocity(const int32_t handle, const double degrees) {
  MoveObject *obj = getStgMoveObject(handle);
  if (!obj) return;
  if (auto *withAngle = dynamic_cast<XYAnglePattern *>(obj->GetPattern())) {
    withAngle->angOffsetVelocity = Math::DegreeToRadian(degrees);
    return;
  }
  angleOf(obj)->angularVelocity = Math::DegreeToRadian(degrees);
}

void Stg_Move_SetAngularAcceleration(const int32_t handle, const double degrees) {
  MoveObject *obj = getStgMoveObject(handle);
  if (!obj) return;
  if (auto *withAngle = dynamic_cast<XYAnglePattern *>(obj->GetPattern())) {
    withAngle->angOffsetAcceleration = Math::DegreeToRadian(degrees);
    return;
  }
  angleOf(obj)->angularAcceleration = Math::DegreeToRadian(degrees);
}

void Stg_Move_SetAngularMaxVelocity(const int32_t handle, const double degrees) {
  MoveObject *obj = getStgMoveObject(handle);
  if (!obj) return;
  if (auto *withAngle = dynamic_cast<XYAnglePattern *>(obj->GetPattern())) {
    withAngle->angOffsetMaxVelocity = Math::DegreeToRadian(degrees);
    return;
  }
  angleOf(obj)->angularMaxVelocity = Math::DegreeToRadian(degrees);
}

namespace {
// ObjMove_SetSpeedX / SetSpeedY / SetSpeedXY: the new velocity along the axes (vx / vy set; the other one stays) on whatever pattern
// the object moves by. An angle pattern takes the velocity as a speed and a heading, a pattern with no kind that holds axis velocities
// is replaced by a fresh XY pattern.
void setAxisSpeed(MoveObject *obj, const std::optional<double> speedX, const std::optional<double> speedY) {
  MovePattern *pattern = obj->GetPattern();
  if (auto *angle = dynamic_cast<AnglePattern *>(pattern)) {
    const double vx = speedX ? *speedX : angle->GetSpeedX();
    const double vy = speedY ? *speedY : angle->GetSpeedY();
    angle->SetDirectionAngle(std::atan2(vy, vx));
    angle->speed = std::hypot(vx, vy);
  } else if (auto *xy = dynamic_cast<XYPattern *>(pattern)) {
    setVelocityXY(xy, speedX ? *speedX : xy->GetSpeedX(), speedY ? *speedY : xy->GetSpeedY());
  } else {
    if (speedX) obj->SetSpeedX(*speedX);
    if (speedY) obj->SetSpeedY(*speedY);
  }
}
} // namespace

void Stg_Move_SetSpeedX(const int32_t handle, const double speedX) {
  if (MoveObject *obj = getStgMoveObject(handle)) setAxisSpeed(obj, speedX, std::nullopt);
}

void Stg_Move_SetSpeedY(const int32_t handle, const double speedY) {
  if (MoveObject *obj = getStgMoveObject(handle)) setAxisSpeed(obj, std::nullopt, speedY);
}

void Stg_Move_SetSpeedXY(const int32_t handle, const double speedX, const double speedY) {
  if (MoveObject *obj = getStgMoveObject(handle)) setAxisSpeed(obj, speedX, speedY);
}

double Stg_Move_GetSpeedX(const int32_t handle) {
  MoveObject *obj = getStgMoveObject(handle);
  return obj && obj->GetPattern() ? obj->GetPattern()->GetSpeedX() : 0.0;
}

double Stg_Move_GetSpeedY(const int32_t handle) {
  MoveObject *obj = getStgMoveObject(handle);
  return obj && obj->GetPattern() ? obj->GetPattern()->GetSpeedY() : 0.0;
}

void Stg_Move_SetDestAtSpeed(const int32_t handle, const double x, const double y, const double speed) {
  MoveObject *obj = getStgMoveObject(handle);
  if (!obj) return;
  auto pattern = std::make_unique<LineSpeedPattern>(obj);
  pattern->SetAtSpeed(x, y, speed);
  obj->SetPattern(MOVE(pattern));
}

void Stg_Move_SetDestAtWeight(const int32_t handle, const double x, const double y, const double weight, const double maxSpeed) {
  MoveObject *obj = getStgMoveObject(handle);
  if (!obj) return;
  auto pattern = std::make_unique<LineWeightPattern>(obj);
  pattern->SetAtWeight(x, y, weight, maxSpeed);
  obj->SetPattern(MOVE(pattern));
}

int32_t Stg_Move_SetMotion(const int32_t handle, const double *motion, const int32_t count) {
  StageController *stage = currentStage();
  MoveObject *obj = getStgMoveObject(handle);
  if (!stage || !obj) return 0;
  stage::FireMotion start;
  Vec<stage::FireMotion> changes;
  String error;
  if (!stage::FireSpec::parseMotion(motion, count, start, changes, &error)) {
    DNH_LOG_ERROR("move: {}", error);
    return 0;
  }
  stage::move(*stage, *obj, start, changes);
  return 1;
}

void Stg_Move_SetProcessMovement(const int32_t handle, const int32_t enable) {
  if (MoveObject *obj = getStgMoveObject(handle)) obj->enableMovement = enable != 0;
}

int32_t Stg_Move_GetProcessMovement(const int32_t handle) {
  MoveObject *obj = getStgMoveObject(handle);
  return obj ? obj->enableMovement : 1;
}

void Stg_Enemy_SetDamageRate(const int32_t handle, const double rateShot, const double rateSpell) {
  if (EnemyObject *obj = getStgEnemy(handle)) obj->SetDamageRate(rateShot, rateSpell);
}

void Stg_Player_AddIntersectionCircle(
  const int32_t handle, const float offsetX, const float offsetY, const float hitRadius, const float grazeRadius
) {
  StageController *stage = currentStage();
  if (!stage) return;
  const Rc<PlayerObject> obj = std::dynamic_pointer_cast<PlayerObject>(stage->GetMainObjectManager()->GetObject(handle));
  if (!obj) return;

  geometry::Circle circle(offsetX, offsetY, hitRadius);

  Rc<PlayerTarget> target(new PlayerTarget(false));
  target->SetObject(obj);
  target->SetCircle(circle);
  obj->AddIntersectionRelativeTarget(target);

  circle.SetR(hitRadius + grazeRadius);

  target.reset(new PlayerTarget(true));
  target->SetObject(obj);
  target->SetCircle(circle);
  obj->AddIntersectionRelativeTarget(target);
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

//****************************************************************************
// Pattern shots
//****************************************************************************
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
Rc<StageInfo> stageInfo() {
  StageController *stage = currentStage();
  return stage ? stage->GetStageInformation() : nullptr;
}
} // namespace

int64_t Stg_Info_GetScore() {
  const auto info = stageInfo();
  return info ? info->GetScore() : 0;
}
void Stg_Info_SetScore(const int64_t value) {
  if (const auto info = stageInfo()) info->SetScore(value);
}
void Stg_Info_AddScore(const int64_t delta) {
  if (const auto info = stageInfo()) info->AddScore(delta);
}
int64_t Stg_Info_GetGraze() {
  const auto info = stageInfo();
  return info ? info->GetGraze() : 0;
}
void Stg_Info_SetGraze(const int64_t value) {
  if (const auto info = stageInfo()) info->SetGraze(value);
}
void Stg_Info_AddGraze(const int64_t delta) {
  if (const auto info = stageInfo()) info->AddGraze(delta);
}
int64_t Stg_Info_GetPoint() {
  const auto info = stageInfo();
  return info ? info->GetPoint() : 0;
}
void Stg_Info_SetPoint(const int64_t value) {
  if (const auto info = stageInfo()) info->SetPoint(value);
}
void Stg_Info_AddPoint(const int64_t delta) {
  if (const auto info = stageInfo()) info->AddPoint(delta);
}

int32_t Stg_DrainEvents(Event *buffer, const int32_t capacity) {
  StageController *stage = currentStage();
  if (!stage || !buffer || capacity <= 0) return 0;
  return static_cast<int32_t>(stage->GetEvents().drain(buffer, static_cast<size_t>(capacity)));
}

//****************************************************************************
// More of the ph3sx API (lasers, shot data, enemy hit areas, frame timing)
//****************************************************************************
namespace {
StraightLaserObject *getStraightLaser(const int32_t handle) {
  return dynamic_cast<StraightLaserObject *>(getStgObject(handle));
}

TextureFilter toFilter(const int32_t value) { return static_cast<TextureFilter>(std::clamp(value, 0, 3)); }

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

void Stg_SetItemTextureFilter(const int32_t minFilter, const int32_t magFilter) {
  if (StageController *stage = currentStage()) stage->GetItemManager()->SetTextureFilter(toFilter(minFilter), toFilter(magFilter));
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

int32_t Stg_Enemy_GetHitPositions(
  const int32_t handle, const float x, const float y, const int32_t sorted, float *out, const int32_t max
) {
  StageController *stage = currentStage();
  if (!stage || !out || max <= 0) return 0;

  Vec<std::pair<int64_t, ivec2>> found;
  for (IntersectionTargetPoint &point : *stage->GetIntersectionManager()->GetAllEnemyTargetPoint()) {
    const Rc<EnemyObject> obj = point.GetObjectRef().lock();
    if (!obj || !obj->GetEnableGetIntersectionPosition()) continue;
    if (handle != -1 && obj->GetObjectID() != handle) continue;
    const ivec2 &pos = point.GetPoint();
    const int64_t dx = pos.x - static_cast<int64_t>(x), dy = pos.y - static_cast<int64_t>(y);
    found.emplace_back(dx * dx + dy * dy, pos);
  }
  if (sorted != 0) {
    std::stable_sort(found.begin(), found.end(), [](const auto &a, const auto &b) { return a.first < b.first; });
  }

  const int32_t count = std::min(static_cast<int32_t>(found.size()), max);
  for (int32_t i = 0; i < count; ++i) {
    out[i * 2] = static_cast<float>(found[i].second.x);
    out[i * 2 + 1] = static_cast<float>(found[i].second.y);
  }
  return count;
}

double Stg_Enemy_GetDamageRateShot(const int32_t handle) {
  EnemyObject *enemy = getStgEnemy(handle);
  return enemy ? enemy->GetShotDamageRate() : 0.0;
}

double Stg_Enemy_GetDamageRateSpell(const int32_t handle) {
  EnemyObject *enemy = getStgEnemy(handle);
  return enemy ? enemy->GetSpellDamageRate() : 0.0;
}

int32_t Stg_Enemy_GetShotHitCount(const int32_t handle) {
  EnemyObject *enemy = getStgEnemy(handle);
  return enemy ? static_cast<int32_t>(enemy->GetIntersectedPlayerShotCount()) : 0;
}

void Stg_Item_SetImageId(const int32_t handle, const int32_t imageId) {
  if (ItemObject *item = getStgItem(handle)) item->SetImageID(imageId);
}

int32_t Stg_Item_GetImageId(const int32_t handle) {
  ItemObject *item = getStgItem(handle);
  return item ? item->GetImageID() : 0;
}

void Stg_Item_SetMoveType(const int32_t handle, const int32_t moveType) {
  using MoveType = ItemPattern::ItemMoveType;
  if (moveType < 0 || moveType > static_cast<int32_t>(MoveType::ScoreText)) return;
  if (ItemObject *item = getStgItem(handle)) item->SetMoveType(static_cast<MoveType>(moveType));
}

int32_t Stg_Item_GetMoveType(const int32_t handle) {
  ItemObject *item = getStgItem(handle);
  return item ? static_cast<int32_t>(item->GetMoveType()) : 0;
}

void Stg_Item_SetAutoCollectFlags(const int32_t handle, const int32_t flags) {
  if (ItemObject *item = getStgItem(handle)) item->moveToPlayerFlags = flags & ItemObject::MoveToPlayerFlag_All;
}

void Stg_Item_SetIntersectionRadius(const int32_t handle, const int32_t radius) {
  // kept squared, as the pickup test compares squared distances
  const auto r = static_cast<uint32_t>(std::max(radius, 0));
  if (ItemObject *item = getStgItem(handle)) item->itemIntersectRadius = r * r;
}

void Stg_Item_SetIntersectionEnable(const int32_t handle, const int32_t enable) {
  if (ItemObject *item = getStgItem(handle)) item->isIntersectEnable = enable != 0;
}

int32_t Stg_Item_GetIntersectionEnable(const int32_t handle) {
  ItemObject *item = getStgItem(handle);
  return item && item->isIntersectEnable ? 1 : 0;
}

void Stg_Item_SetMoveToPlayer(const int32_t handle, const int32_t enable) {
  ItemObject *item = getStgItem(handle);
  if (!item || item->isMovingToPlayer == (enable != 0)) return;
  item->isMovingToPlayer = enable != 0;
  if (item->isMovingToPlayer) {
    item->NotifyItemCollectEvent(ItemObject::CollectType::Single, 0);
  } else {
    item->NotifyItemCancelEvent(ItemObject::CancelType::Single);
  }
}

int32_t Stg_Item_IsMoveToPlayer(const int32_t handle) {
  ItemObject *item = getStgItem(handle);
  return item && item->isMovingToPlayer ? 1 : 0;
}

void Stg_Item_Collect(const int32_t handle) {
  ItemObject *item = getStgItem(handle);
  if (item && !item->IsDeleted()) item->Intersect(nullptr, nullptr);
}

void Stg_Item_SetAutoDelete(const int32_t handle, const int32_t enable) {
  if (ItemObject *item = getStgItem(handle)) item->canAutoDelete = enable != 0;
}

void Stg_Item_SetDefaultCollectMovement(const int32_t handle, const int32_t enable) {
  if (ItemObject *item = getStgItem(handle)) item->isDefaultCollectionMove = enable != 0;
}

void Stg_Item_SetPositionRounding(const int32_t handle, const int32_t enable) {
  if (ItemObject *item = getStgItem(handle)) item->isRoundingPosition = enable != 0;
}

namespace {
// The stage object `handle` if it can be drawn with a shader of its own. A score number cannot: they are all drawn together.
script::DrawableObject *shadableStgObject(const int32_t handle) {
  script::DrawableObject *obj = getStgObject(handle);
  return dynamic_cast<ScoreTextItem *>(obj) ? nullptr : obj;
}
} // namespace

int32_t Stg_Object_SetShader(const int32_t handle, const char *pathUtf8) {
  script::DrawableObject *obj = shadableStgObject(handle);
  if (!obj) return 0;
  const Rc<Program> shader = objectShader(pathUtf8);
  if (!shader) return 0;
  obj->SetShader(shader);
  return 1;
}

int32_t Stg_Object_SetMaterial(const int32_t handle, const int32_t material) {
  script::DrawableObject *obj = shadableStgObject(handle);
  Rc<Program> program = scriptMaterial(material);
  if (!obj || !program) return 0;
  obj->SetShader(MOVE(program));
  return 1;
}

void Stg_Object_ResetShader(const int32_t handle) {
  if (script::DrawableObject *obj = getStgObject(handle)) obj->SetShader(nullptr);
}

double Stg_GetLastFrameUpdateMs() { return engine().fps().lastUpdateMs(); }

double Stg_GetLastFrameRenderMs() { return engine().fps().lastRenderMs(); }
