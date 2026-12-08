#include "StgInterop.hpp"
#include "Core/Log.hpp"
#include "Utility/FpsController.hpp"
#include <cmath>
#include "../../Audio/Audio.hpp"
#include "../ScriptWorld.hpp"
#include "AudioInterop.hpp"
#include "DxScriptInterop.hpp"

#include "../../Graphics/Texture.hpp"
#include "Input/Input.hpp"
#include "../../Stg/StgEnemy.hpp"
#include "../../Stg/StgItem.hpp"
#include "../../Stg/StgPlayer.hpp"
#include "../../Stg/StgFire.hpp"
#include "../../Stg/StgShot.hpp"
#include "Engine.hpp"

namespace {
// The stage the scripts play on (null before the first initialize).
StgStageController *currentStage() { return engine().scriptWorld().stage(); }

DxScriptRenderObject *getStgObject(const int32_t handle) {
  StgStageController *stage = currentStage();
  if (!stage) return nullptr;

  return dynamic_cast<DxScriptRenderObject *>(stage->GetMainObjectManager()->GetObjectPointer(handle));
}

DxScriptPrimitiveObject *getStgPrimitive(const int32_t handle) {
  return dynamic_cast<DxScriptPrimitiveObject *>(getStgObject(handle));
}

DxScriptSpriteObject2D *getStgSprite2D(const int32_t handle) {
  return dynamic_cast<DxScriptSpriteObject2D *>(getStgObject(handle));
}

StgPlayerObject *getStgPlayer(const int32_t handle) { return dynamic_cast<StgPlayerObject *>(getStgObject(handle)); }

// StgMoveObject is a sibling of DxScriptRenderObject under multiple inheritance (StgShotObject/
// StgItemObject/StgEnemyObject/StgPlayerObject all derive both), not a base of it - this needs
// its own dynamic_cast straight from the DxScriptObjectBase pointer, not chained through
// getStgObject()'s DxScriptRenderObject*.
StgMoveObject *getStgMoveObject(const int32_t handle) {
  StgStageController *stage = currentStage();
  if (!stage) return nullptr;

  return dynamic_cast<StgMoveObject *>(stage->GetMainObjectManager()->GetObjectPointer(handle));
}

StgEnemyObject *getStgEnemy(const int32_t handle) { return dynamic_cast<StgEnemyObject *>(getStgObject(handle)); }
} // namespace

int32_t Stg_LoadEnemyShotData(const char *pathUtf8) {
  StgStageController *stage = currentStage();
  if (!stage || !pathUtf8) return 0;

  return stage->GetShotManager()->LoadEnemyShotData(pathUtf8) ? 1 : 0;
}

int32_t Stg_LoadPlayerShotData(const char *pathUtf8) {
  StgStageController *stage = currentStage();
  if (!stage || !pathUtf8) return 0;

  return stage->GetShotManager()->LoadPlayerShotData(pathUtf8) ? 1 : 0;
}

int32_t Stg_CreateShotA1(
  const float x, const float y, const float speed, const float angle, const int32_t idShot, const int32_t delay,
  const int32_t ownerType
) {
  StgStageController *stage = currentStage();
  if (!stage) return -1;
  return stg::createShotA1(*stage, x, y, speed, angle, idShot, delay, ownerType);
}

int32_t Stg_CreateShotA2(
  const float x, const float y, const float speed, const float angle, const float accel, const float maxSpeed,
  const float angularVelocity, const int32_t idShot, const int32_t delay, const int32_t ownerType
) {
  StgStageController *stage = currentStage();
  if (!stage) return -1;
  return stg::createShotA2(*stage, x, y, speed, angle, accel, maxSpeed, angularVelocity, idShot, delay, ownerType);
}

namespace {
bool parseSpec(const double *spec, const int32_t count, stg::FireSpec &out, const char *what) {
  String error;
  if (stg::FireSpec::parse(spec, count, out, &error)) return true;
  DNH_LOG_ERROR("{}: {}", what, error);
  return false;
}
} // namespace

int32_t Stg_Fire(const double *spec, const int32_t count, const float x, const float y, int32_t *idsOut,
                 const int32_t capacity) {
  StgStageController *stage = currentStage();
  if (!stage) return 0;
  stg::FireSpec parsed;
  if (!parseSpec(spec, count, parsed, "fire")) return 0;
  const int32_t made = stg::fire(*stage, parsed, x, y, idsOut, std::max(0, capacity));
  return std::min(made, std::max(0, capacity));
}

int32_t Stg_Emitter_Create(const double *spec, const int32_t count, const int32_t sourceHandle, const int32_t every,
                           const int32_t times) {
  StgStageController *stage = currentStage();
  if (!stage || Stg_Object_IsDeleted(sourceHandle)) return 0;
  stg::FireSpec parsed;
  if (!parseSpec(spec, count, parsed, "emit")) return 0;
  return stage->GetEmitters().create(MOVE(parsed), sourceHandle, every, times);
}

void Stg_Emitter_Stop(const int32_t id) {
  if (StgStageController *stage = currentStage()) stage->GetEmitters().stop(id);
}

int32_t Stg_Emitter_IsActive(const int32_t id) {
  StgStageController *stage = currentStage();
  return stage && stage->GetEmitters().isActive(*stage, id) ? 1 : 0;
}

int32_t Stg_Animation_Attach(const int32_t handle, const char *pathUtf8) {
  StgStageController *stage = currentStage();
  if (!stage || !pathUtf8) return 0;
  return stage->GetAnimators().attach(*stage, handle, pathUtf8) ? 1 : 0;
}

void Stg_Animation_Detach(const int32_t handle) {
  if (StgStageController *stage = currentStage()) stage->GetAnimators().detach(handle);
}

void Stg_Animation_Set(const int32_t handle, const char *name, const double value) {
  StgStageController *stage = currentStage();
  if (stage && name) stage->GetAnimators().set(handle, name, value);
}

int32_t Stg_Animation_IsPlaying(const int32_t handle, const char *name) {
  StgStageController *stage = currentStage();
  return stage && name && stage->GetAnimators().clip(handle) == name ? 1 : 0;
}

int32_t Stg_CreateShotB1(
  const float x, const float y, const float speedX, const float speedY, const int32_t idShot, const int32_t delay,
  const int32_t ownerType
) {
  StgStageController *stage = currentStage();
  if (!stage) return -1;

  StgShotManager *shotManager = stage->GetShotManager();
  if (shotManager->GetShotCountAll() >= StgShotManager::SHOT_MAX) return -1;

  Rc<StgNormalShotObject> obj(new StgNormalShotObject(stage));
  const int id = stage->GetMainObjectManager()->AddObject(obj);
  if (id < 0) return -1;

  shotManager->AddShot(obj);

  obj->SetX(x);
  obj->SetY(y);
  obj->SetShotDataID(idShot);
  obj->SetDelay(delay);
  obj->SetOwnerType(ownerType);

  auto pattern = std::make_unique<StgMovePattern_XY>(obj.get());
  pattern->SetSpeedX(speedX);
  pattern->SetSpeedY(speedY);
  obj->SetPattern(MOVE(pattern));

  return id;
}

int32_t Stg_CreateLooseLaserA1(
  const float x, const float y, const float speed, const float angle, const int32_t length, const int32_t width,
  const int32_t idShot, const int32_t delay, const int32_t ownerType
) {
  StgStageController *stage = currentStage();
  if (!stage) return -1;

  StgShotManager *shotManager = stage->GetShotManager();
  if (shotManager->GetShotCountAll() >= StgShotManager::SHOT_MAX) return -1;

  Rc<StgLooseLaserObject> obj(new StgLooseLaserObject(stage));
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

int32_t Stg_CreateStraightLaserA1(
  const float x, const float y, const float angle, const int32_t length, const int32_t width,
  const int32_t deleteFrame, const int32_t idShot, const int32_t delay, const int32_t ownerType
) {
  StgStageController *stage = currentStage();
  if (!stage) return -1;

  StgShotManager *shotManager = stage->GetShotManager();
  if (shotManager->GetShotCountAll() >= StgShotManager::SHOT_MAX) return -1;

  Rc<StgStraightLaserObject> obj(new StgStraightLaserObject(stage));
  const int id = stage->GetMainObjectManager()->AddObject(obj);
  if (id < 0) return -1;

  shotManager->AddShot(obj);

  obj->SetX(x);
  obj->SetY(y);
  obj->SetLaserAngle(Math::DegreeToRadian(angle));
  obj->SetLength(length);
  obj->SetRenderWidth(width);
  if (deleteFrame > 0) obj->SetAutoDeleteFrame(deleteFrame); // 0 = never: handed on as it is, it would fade out at once
  obj->SetShotDataID(idShot);
  obj->SetDelay(delay);
  obj->SetOwnerType(ownerType);

  return id;
}

int32_t Stg_CreateCurveLaserA1(
  const float x, const float y, const float speed, const float angle, const int32_t length, const int32_t width,
  const int32_t idShot, const int32_t delay, const int32_t ownerType
) {
  StgStageController *stage = currentStage();
  if (!stage) return -1;

  StgShotManager *shotManager = stage->GetShotManager();
  if (shotManager->GetShotCountAll() >= StgShotManager::SHOT_MAX) return -1;

  Rc<StgCurveLaserObject> obj(new StgCurveLaserObject(stage));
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
  StgStageController *stage = currentStage();
  if (stage) stage->GetMainObjectManager()->DeleteObject(handle);
}

float Stg_Object_GetX(const int32_t handle) {
  DxScriptRenderObject *obj = getStgObject(handle);
  return obj ? obj->GetPosition().x : 0.f;
}

float Stg_Object_GetY(const int32_t handle) {
  DxScriptRenderObject *obj = getStgObject(handle);
  return obj ? obj->GetPosition().y : 0.f;
}

void Stg_Object_SetX(const int32_t handle, const float x) {
  if (DxScriptRenderObject *obj = getStgObject(handle)) obj->SetX(x);
}

void Stg_Object_SetY(const int32_t handle, const float y) {
  if (DxScriptRenderObject *obj = getStgObject(handle)) obj->SetY(y);
}

int32_t Stg_GetShotCountAll() {
  StgStageController *stage = currentStage();
  return stage ? static_cast<int32_t>(stage->GetShotManager()->GetShotCountAll()) : 0;
}

void Stg_DeleteShotInCircle(
  const int32_t typeDelete, const int32_t typeTo, const int32_t ownerType, const float cx, const float cy,
  const float radius, const int32_t hasRadius
) {
  StgStageController *stage = currentStage();
  if (!stage) return;

  std::optional<int> radiusArg;
  if (hasRadius) radiusArg = static_cast<int>(radius);

  // The managed side numbers the effects 0=Immediate, 1=Fade, 2=ConvertToItem; the manager's own constants come after the
  // three delete types (DEL_TYPE_*), so they have to be translated or no effect matches and nothing is deleted.
  int to = StgShotManager::TO_TYPE_IMMEDIATE;
  if (typeTo == 1) to = StgShotManager::TO_TYPE_FADE;
  else if (typeTo == 2) to = StgShotManager::TO_TYPE_ITEM;

  stage->GetShotManager()->DeleteInCircle(
    typeDelete, to, ownerType, static_cast<int>(cx), static_cast<int>(cy), radiusArg
  );
}

void Stg_Object_SetTexture(const int32_t handle, const char *pathUtf8) {
  DxScriptPrimitiveObject *obj = getStgPrimitive(handle);
  if (!obj || !pathUtf8) return;

  const Rc<Texture> texture = TextureManager::instance().createFromFile(pathUtf8, true);
  if (texture && texture->state() != AssetState::Error) {
    obj->SetTexture(texture);
    if (auto *enemy = dynamic_cast<StgEnemyObject *>(obj)) enemy->OnTextureSet();
  }
}

void Stg_Object_SetAlpha(const int32_t handle, const int32_t alpha) {
  if (DxScriptRenderObject *obj = getStgObject(handle)) obj->SetAlpha(alpha);
}

void Stg_Object_SetColor(const int32_t handle, const int32_t r, const int32_t g, const int32_t b) {
  if (DxScriptRenderObject *obj = getStgObject(handle)) obj->SetColor(r, g, b);
}

void Stg_Object_SetVisible(const int32_t handle, const int32_t visible) {
  if (DxScriptRenderObject *obj = getStgObject(handle)) obj->SetVisible(visible != 0);
}

void Stg_Object_SetScale(const int32_t handle, const float x, const float y) {
  if (DxScriptRenderObject *obj = getStgObject(handle)) obj->SetScale(vec3{x, y, 1.f});
}

void Stg_Object_SetAngleZ(const int32_t handle, const float degrees) {
  if (DxScriptRenderObject *obj = getStgObject(handle)) obj->SetAngleZ(degrees);
}

void Stg_Shot_SetIntersectionEnable(const int32_t handle, const int32_t enable) {
  if (auto *shot = dynamic_cast<StgShotObject *>(getStgObject(handle))) shot->SetIntersectionEnable(enable != 0);
}

void Stg_Laser_SetSourceEnable(const int32_t handle, const int32_t enable) {
  if (auto *laser = dynamic_cast<StgStraightLaserObject *>(getStgObject(handle))) laser->SetSourceEnable(enable != 0);
}

void Stg_Shot_SetDeleteFrame(const int32_t handle, const int32_t frame) {
  if (auto *shot = dynamic_cast<StgShotObject *>(getStgObject(handle))) shot->SetAutoDeleteFrame(frame);
}

int32_t Stg_Object_GetType(const int32_t handle) {
  DxScriptRenderObject *obj = getStgObject(handle);
  return obj ? static_cast<int32_t>(obj->GetObjectType()) : static_cast<int32_t>(TypeObject::Invalid);
}

int32_t Stg_Object_GetExistFrame(const int32_t handle) {
  DxScriptRenderObject *obj = getStgObject(handle);
  return obj ? static_cast<int32_t>(obj->GetExistFrame()) : 0;
}

void Stg_Object_SetBlendMode(const int32_t handle, const int32_t mode) {
  if (DxScriptRenderObject *obj = getStgObject(handle)) obj->SetBlendType(static_cast<BlendMode>(mode));
}

int32_t Stg_CreatePlayer() {
  StgStageController *stage = currentStage();
  return stage ? stage->GetMainObjectManager()->CreatePlayerObject() : -1;
}

void Stg_Sprite_SetSourceRect(const int32_t handle, const float x, const float y, const float w, const float h) {
  if (DxScriptSpriteObject2D *sprite = getStgSprite2D(handle)) {
    if (Sprite2D *ptr = sprite->GetSpritePointer()) {
      ptr->sourceRect(irect{static_cast<int>(x), static_cast<int>(y), static_cast<int>(w), static_cast<int>(h)});
    }
  }
}

void Stg_Sprite_SetDestRect(const int32_t handle, const float x, const float y, const float w, const float h) {
  if (DxScriptSpriteObject2D *sprite = getStgSprite2D(handle)) {
    if (Sprite2D *ptr = sprite->GetSpritePointer()) ptr->destinationRect(rect{x, y, w, h});
  }
}

double Stg_Player_GetLife(const int32_t handle) {
  StgPlayerObject *player = getStgPlayer(handle);
  return player ? player->GetLife() : 0.0;
}

void Stg_Player_SetLife(const int32_t handle, const double life) {
  if (StgPlayerObject *player = getStgPlayer(handle)) player->SetLife(life);
}

double Stg_Player_GetSpell(const int32_t handle) {
  StgPlayerObject *player = getStgPlayer(handle);
  return player ? player->GetSpell() : 0.0;
}

void Stg_Player_SetSpell(const int32_t handle, const double spell) {
  if (StgPlayerObject *player = getStgPlayer(handle)) player->SetSpell(spell);
}

double Stg_Player_GetPower(const int32_t handle) {
  StgPlayerObject *player = getStgPlayer(handle);
  return player ? player->GetPower() : 0.0;
}

void Stg_Player_SetPower(const int32_t handle, const double power) {
  if (StgPlayerObject *player = getStgPlayer(handle)) player->SetPower(power);
}

int32_t Stg_Player_GetState(const int32_t handle) {
  StgPlayerObject *player = getStgPlayer(handle);
  return player ? player->GetState() : StgPlayerObject::STATE_END;
}

int32_t Stg_Player_GetInvincibilityFrame(const int32_t handle) {
  StgPlayerObject *player = getStgPlayer(handle);
  return player ? player->GetInvincibilityFrame() : 0;
}

void Stg_Player_EndSpell(const int32_t handle) {
  if (StgPlayerObject *player = getStgPlayer(handle)) player->EndSpell();
}

namespace {
Rc<StgPlayerSpellObject> getStgSpell(const int32_t handle) {
  StgStageController *stage = currentStage();
  return stage ? std::dynamic_pointer_cast<StgPlayerSpellObject>(stage->GetMainRenderObject(handle)) : nullptr;
}
} // namespace

int32_t Stg_Spell_Create() {
  StgStageController *stage = currentStage();
  if (!stage) return -1;

  Rc<StgPlayerSpellObject> obj(new StgPlayerSpellObject(stage));
  return stage->GetMainObjectManager()->AddObject(obj);
}

void Stg_Spell_SetDamage(const int32_t handle, const double damage) {
  if (auto spell = getStgSpell(handle)) spell->SetDamage(damage);
}

void Stg_Spell_SetEraseShot(const int32_t handle, const int32_t erase) {
  if (auto spell = getStgSpell(handle)) spell->SetEraseShot(erase != 0);
}

namespace {
DxRoundedBox rectShape(const float x, const float y, const float width, const float height, const float angle,
                       const float cornerRadius) {
  return DxRoundedBox::Rect(x, y, width, height, static_cast<float>(Math::DegreeToRadian(angle)), cornerRadius);
}

// A new hit area of a rounded box shape for `owner`; nothing if the shape has no area
Rc<StgIntersectionTarget_Box> boxTarget(const StgIntersectionTarget::Type type, const Rc<StgIntersectionObject> &owner,
                                        const DxRoundedBox &box) {
  if (!box.HasArea()) return nullptr;
  auto target = std::make_shared<StgIntersectionTarget_Box>();
  target->SetTargetType(type);
  target->SetObject(owner);
  target->SetBox(box);
  return target;
}

void addSpellBox(const int32_t handle, const DxRoundedBox &box) {
  StgStageController *stage = currentStage();
  auto spell = getStgSpell(handle);
  if (!stage || !spell) return;
  if (auto target = boxTarget(StgIntersectionTarget::TYPE_PLAYER_SPELL, spell, box))
    stage->GetIntersectionManager()->AddTarget(target);
}
} // namespace

void Stg_Spell_SetIntersectionRect(const int32_t handle, const float x, const float y, const float width, const float height,
                                   const float angle, const float cornerRadius) {
  addSpellBox(handle, rectShape(x, y, width, height, angle, cornerRadius));
}

void Stg_Spell_SetIntersectionCapsule(const int32_t handle, const float x1, const float y1, const float x2, const float y2,
                                      const float radius) {
  addSpellBox(handle, DxRoundedBox::Capsule(x1, y1, x2, y2, radius));
}

void Stg_Spell_SetIntersectionCircle(const int32_t handle, const float x, const float y, const float radius) {
  StgStageController *stage = currentStage();
  auto spell = getStgSpell(handle);
  if (!stage || !spell) return;

  Rc<StgIntersectionTarget_Circle> target(new StgIntersectionTarget_Circle());
  target->SetTargetType(StgIntersectionTarget::TYPE_PLAYER_SPELL);
  target->SetObject(spell);
  target->SetCircle(DxCircle(x, y, radius));
  stage->GetIntersectionManager()->AddTarget(target);
}

int32_t Stg_GetEnemyIntersectionPosition(const float x, const float y, float *out2) {
  StgStageController *stage = currentStage();
  if (!stage || !out2) return 0;

  bool found = false;
  int64_t best = 0;
  for (StgIntersectionTargetPoint &point : *stage->GetIntersectionManager()->GetAllEnemyTargetPoint()) {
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
  StgStageController *stage = currentStage();
  if (!stage || !out || max <= 0) return 0;

  const int typeOwner = owner == 0 ? StgShotObject::OWNER_PLAYER : owner == 1 ? StgShotObject::OWNER_ENEMY : StgShotObject::OWNER_NULL;
  const Vec<int> ids = stage->GetShotManager()->GetShotIdInCircle(typeOwner, static_cast<int>(x), static_cast<int>(y), static_cast<int>(radius));
  const int32_t n = std::min<int32_t>(max, static_cast<int32_t>(ids.size()));
  for (int32_t i = 0; i < n; ++i) out[i] = ids[i];
  return n;
}

int32_t Stg_GetEnemyIntersectionPositions(const float x, const float y, const int32_t count, float *out) {
  StgStageController *stage = currentStage();
  if (!stage || !out || count <= 0) return 0;

  Vec<std::pair<int64_t, std::pair<float, float>>> found;
  for (StgIntersectionTargetPoint &point : *stage->GetIntersectionManager()->GetAllEnemyTargetPoint()) {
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
  if (StgStageController *stage = currentStage()) {
    stage->GetIntersectionManager()->SetEnableVisualizer(enable != 0);
  }
}

int32_t Stg_GetHitboxDisplay() {
  StgStageController *stage = currentStage();
  return stage && stage->GetIntersectionManager()->IsEnableVisualizer();
}

void Stg_SetShotAutoDeleteClip(const int32_t left, const int32_t top, const int32_t right, const int32_t bottom) {
  StgStageController *stage = currentStage();
  if (!stage) return;
  stage->GetShotManager()->SetShotDeleteClip(irect::fromLTRB(-left, -top, right, bottom));
}

void Stg_SetShotRenderPriorities(const int32_t shot, const int32_t item) {
  StgStageController *stage = currentStage();
  if (!stage) return;

  stage->GetStageInformation()->SetShotObjectSubLayer(static_cast<u16>(std::clamp(shot, 0, 127)));
  stage->GetStageInformation()->SetItemObjectSubLayer(static_cast<u16>(std::clamp(item, 0, 127)));
}

int32_t Stg_TakePlayerShotHits() {
  StgStageController *stage = currentStage();
  return stage ? stage->GetStageInformation()->TakePlayerShotHits() : 0;
}

void Stg_SetPaused(const int32_t paused) { engine().scriptWorld().harness().setPaused(paused != 0); }

void Stg_SetSlowSkip(const int32_t skip) { engine().scriptWorld().harness().setSlowSkip(skip != 0); }

int32_t Stg_GetCurrentFps() { return static_cast<int32_t>(std::lround(engine().fps().currentWorkFps())); }

int32_t Stg_GetCurrentRenderFps() { return static_cast<int32_t>(std::lround(engine().fps().currentRenderFps())); }

int32_t Stg_IsFastMode() { return engine().fps().isFastMode(); }

int32_t Stg_GetStageFrame() {
  StgStageController *stage = currentStage();
  return stage ? static_cast<int32_t>(stage->GetStageInformation()->GetCurrentFrame()) : 0;
}

int32_t Stg_GetPaused() { return engine().scriptWorld().harness().isPaused() ? 1 : 0; }

int32_t Stg_Shot_GetHitCount(const int32_t handle) {
  StgStageController *stage = currentStage();
  if (!stage) return 0;
  const auto shot = std::dynamic_pointer_cast<StgShotObject>(stage->GetMainObjectManager()->GetObject(handle));
  return shot ? shot->GetHitCount() : 0;
}

int32_t Stg_Shot_GetImageId(const int32_t handle) {
  StgStageController *stage = currentStage();
  if (!stage) return 0;
  const auto shot = std::dynamic_pointer_cast<StgShotObject>(stage->GetMainObjectManager()->GetObject(handle));
  return shot ? shot->GetShotDataID() : 0;
}

namespace {
StgShotObject *getStgShot(const int32_t handle) {
  StgStageController *stage = currentStage();
  return stage ? dynamic_cast<StgShotObject *>(stage->GetMainObjectManager()->GetObject(handle).get()) : nullptr;
}
} // namespace

void Stg_Shot_SetIntersectionRect(const int32_t handle, const float offsetX, const float offsetY, const float width,
                                  const float height, const float angle, const float cornerRadius, const int32_t add) {
  if (StgShotObject *shot = getStgShot(handle))
    shot->SetOverrideBox(rectShape(offsetX, offsetY, width, height, angle, cornerRadius), add != 0);
}

void Stg_Shot_SetIntersectionCapsule(const int32_t handle, const float x1, const float y1, const float x2, const float y2,
                                     const float radius, const int32_t add) {
  if (StgShotObject *shot = getStgShot(handle))
    shot->SetOverrideBox(DxRoundedBox::Capsule(x1, y1, x2, y2, radius), add != 0);
}

void Stg_Shot_SetIntersectionCircle(
  const int32_t handle, const float offsetX, const float offsetY, const float radius, const int32_t add
) {
  if (StgShotObject *shot = getStgShot(handle)) shot->SetOverrideCircle(offsetX, offsetY, radius, add != 0);
}

void Stg_Shot_SetSpellResist(const int32_t handle, const int32_t enable) {
  if (StgShotObject *shot = getStgShot(handle)) shot->SetSpellResist(enable != 0);
}

void Stg_Shot_SetEraseShot(const int32_t handle, const int32_t enable) {
  if (StgShotObject *shot = getStgShot(handle)) shot->SetEraseShot(enable != 0);
}

void Stg_Shot_SetAutoDelete(const int32_t handle, const int32_t enable) {
  if (StgShotObject *shot = getStgShot(handle)) shot->SetAutoDelete(enable != 0);
}

void Stg_Shot_SetDamage(const int32_t handle, const double damage) {
  if (StgShotObject *shot = getStgShot(handle)) shot->SetDamage(damage);
}

void Stg_Shot_SetPenetration(const int32_t handle, const double life) {
  if (StgShotObject *shot = getStgShot(handle)) shot->SetLife(life);
}

double Stg_Shot_GetDamage(const int32_t handle) {
  StgShotObject *shot = getStgShot(handle);
  return shot ? shot->GetDamage() : 0.0;
}

double Stg_Shot_GetPenetration(const int32_t handle) {
  StgShotObject *shot = getStgShot(handle);
  return shot ? shot->GetLife() : 0.0;
}

int32_t Stg_Shot_IsSpellResist(const int32_t handle) {
  StgShotObject *shot = getStgShot(handle);
  return shot && shot->IsSpellResist();
}

int32_t Stg_Shot_GetIntersectionEnable(const int32_t handle) {
  StgShotObject *shot = getStgShot(handle);
  return shot && shot->IsIntersectionEnable();
}

void Stg_Shot_SetDelay(const int32_t handle, const int32_t frames) {
  if (StgShotObject *shot = getStgShot(handle)) shot->SetDelay(frames);
}

int32_t Stg_Shot_GetDelay(const int32_t handle) {
  StgShotObject *shot = getStgShot(handle);
  return shot ? shot->GetDelay() : 0;
}

void Stg_Shot_SetGraphic(const int32_t handle, const int32_t shotDataId) {
  if (StgShotObject *shot = getStgShot(handle)) shot->SetShotDataID(shotDataId);
}

void Stg_Shot_SetOwnerType(const int32_t handle, const int32_t owner) {
  if (StgShotObject *shot = getStgShot(handle)) shot->SetOwnerType(owner);
}

void Stg_Shot_FadeDelete(const int32_t handle) {
  if (StgShotObject *shot = getStgShot(handle)) shot->SetFadeDelete();
}

void Stg_Shot_ToItem(const int32_t handle) {
  if (StgShotObject *shot = getStgShot(handle)) shot->ConvertToItem();
}

void Stg_Shot_SetFrameDeleteType(const int32_t handle, const int32_t effect) {
  StgShotObject *shot = getStgShot(handle);
  if (!shot) return;
  // The same translation as Stg_DeleteShotInCircle: scripts number the effects 0 / 1 / 2, the manager has its own constants
  int to = StgShotManager::TO_TYPE_IMMEDIATE;
  if (effect == 1) to = StgShotManager::TO_TYPE_FADE;
  else if (effect == 2) to = StgShotManager::TO_TYPE_ITEM;
  shot->SetAutoDeleteType(to);
}

void Stg_Shot_SetSpellFactor(const int32_t handle, const int32_t enable) {
  if (StgShotObject *shot = getStgShot(handle)) shot->SetSpellFactor(enable != 0);
}

void Stg_Shot_SetItemChange(const int32_t handle, const int32_t enable) {
  if (StgShotObject *shot = getStgShot(handle)) shot->SetItemChangeEnable(enable != 0);
}

void Stg_Shot_SetPositionRounding(const int32_t handle, const int32_t enable) {
  if (StgShotObject *shot = getStgShot(handle)) shot->SetPositionRounding(enable != 0);
}

void Stg_Shot_SetAngleRounding(const int32_t handle, const double degrees) {
  if (StgShotObject *shot = getStgShot(handle)) shot->SetAngleRounding(Math::DegreeToRadian(degrees));
}

void Stg_Shot_SetPenetrateShotEnable(const int32_t handle, const int32_t enable) {
  if (StgShotObject *shot = getStgShot(handle)) shot->SetPenetrateShotEnable(enable != 0);
}

void Stg_Shot_SetFixedAngle(const int32_t handle, const int32_t enable) {
  if (auto *shot = dynamic_cast<StgNormalShotObject *>(getStgShot(handle))) shot->SetFixedAngle(enable != 0);
}

void Stg_Shot_SetSpinAngularVelocity(const int32_t handle, const double degreesPerFrame) {
  if (auto *shot = dynamic_cast<StgNormalShotObject *>(getStgShot(handle))) {
    shot->SetGraphicAngularVelocity(Math::DegreeToRadian(degreesPerFrame));
  }
}

void Stg_Shot_SetHitboxScale(const int32_t handle, const float x, const float y) {
  if (StgShotObject *shot = getStgShot(handle)) {
    shot->SetHitboxScaleX(x);
    shot->SetHitboxScaleY(y);
  }
}

void Stg_Shot_SetGrazeInvalidFrame(const int32_t handle, const int32_t frames) {
  if (StgShotObject *shot = getStgShot(handle)) shot->SetGrazeInvalidFrame(frames);
}

void Stg_Shot_SetGrazeFrame(const int32_t handle, const int32_t frames) {
  if (StgShotObject *shot = getStgShot(handle)) shot->SetGrazeFrame(frames);
}

int32_t Stg_Shot_IsValidGraze(const int32_t handle) {
  StgShotObject *shot = getStgShot(handle);
  return shot && shot->IsValidGraze();
}

void Stg_Shot_SetEnemyIntersectionInvalidFrame(const int32_t handle, const int32_t frames) {
  if (StgShotObject *shot = getStgShot(handle)) shot->SetEnemyIntersectionInvalidFrame(static_cast<uint32_t>(std::max(frames, 0)));
}

void Stg_Shot_SetDelayMotionEnable(const int32_t handle, const int32_t enable) {
  if (StgShotObject *shot = getStgShot(handle)) shot->SetEnableDelayMotion(enable != 0);
}

void Stg_Shot_SetDelayAngularVelocity(const int32_t handle, const double degreesPerFrame) {
  if (StgShotObject *shot = getStgShot(handle)) {
    shot->SetDelayAngularVelocity(static_cast<float>(Math::DegreeToRadian(degreesPerFrame)));
  }
}

void Stg_Shot_SetDelayGraphic(const int32_t handle, const int32_t shotDataId) {
  if (StgShotObject *shot = getStgShot(handle)) shot->SetShotDataDelayID(shotDataId);
}

void Stg_Shot_SetDelayBlend(const int32_t handle, const int32_t blendMode) {
  if (StgShotObject *shot = getStgShot(handle)) shot->SetDelayBlendType(static_cast<BlendMode>(blendMode));
}

void Stg_Shot_SetDelayScale(const int32_t handle, const float endValue, const float startValue, const float rate) {
  if (StgShotObject *shot = getStgShot(handle)) shot->GetDelayParameter()->scale = vec3{endValue, startValue, rate};
}

void Stg_Shot_SetDelayAlpha(const int32_t handle, const float endValue, const float startValue, const float rate) {
  if (StgShotObject *shot = getStgShot(handle)) shot->GetDelayParameter()->alpha = vec3{endValue, startValue, rate};
}

void Stg_Shot_SetDelayMode(const int32_t handle, const int32_t mode, const int32_t scaleEasing, const int32_t alphaEasing) {
  StgShotObject *shot = getStgShot(handle);
  if (!shot) return;
  StgShotObject::DelayParameter *delay = shot->GetDelayParameter();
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
  if (StgShotObject *shot = getStgShot(handle)) shot->GetDelayParameter()->colorRep = argb;
}

void Stg_Shot_SetDelayColoring(const int32_t handle, const int32_t enable) {
  if (StgShotObject *shot = getStgShot(handle)) shot->GetDelayParameter()->colorMix = enable != 0;
}

void Stg_Shot_SetDelayScaling(const int32_t handle, const int32_t enable) {
  if (StgShotObject *shot = getStgShot(handle)) shot->GetDelayParameter()->scaleMix = enable != 0;
}

void Stg_Player_SetClip(const int32_t handle, const int32_t left, const int32_t top, const int32_t right, const int32_t bottom) {
  if (StgPlayerObject *player = getStgPlayer(handle)) player->SetClip(irect::fromLTRB(left, top, right, bottom));
}

void Stg_Player_SetRebirthLossFrame(const int32_t handle, const int32_t frame) {
  if (StgPlayerObject *player = getStgPlayer(handle)) player->SetRebirthLossFrame(frame);
}

void Stg_Laser_Configure(const int32_t handle, const int32_t length, const int32_t renderWidth, const int32_t hitWidth, const double angleDegrees) {
  StgStageController *stage = currentStage();
  if (!stage) return;
  auto *laser = dynamic_cast<StgLaserObject *>(stage->GetMainObjectManager()->GetObject(handle).get());
  if (!laser) return;
  laser->SetLength(length);
  laser->SetRenderWidth(renderWidth);
  laser->SetIntersectionWidth(hitWidth);
  laser->SetInvalidLength(0, 0);
  if (auto *straight = dynamic_cast<StgStraightLaserObject *>(laser)) straight->SetLaserAngle(Math::DegreeToRadian(angleDegrees));
}

namespace {
StgIntersectionObject *getIntersectionObject(const int32_t handle) {
  StgStageController *stage = currentStage();
  return stage ? dynamic_cast<StgIntersectionObject *>(stage->GetMainObjectManager()->GetObject(handle).get()) : nullptr;
}
} // namespace

int32_t Stg_Col_IsIntersected(const int32_t handle) {
  StgIntersectionObject *obj = getIntersectionObject(handle);
  return obj && obj->IsIntersected();
}

int32_t Stg_Col_GetIntersectedCount(const int32_t handle) {
  StgIntersectionObject *obj = getIntersectionObject(handle);
  return obj ? static_cast<int32_t>(obj->GetIntersectedCount()) : 0;
}

int32_t Stg_Col_GetIntersectedEnemies(const int32_t handle, int32_t *out, const int32_t max) {
  StgIntersectionObject *obj = getIntersectionObject(handle);
  if (!obj || !out || max <= 0) return 0;
  int32_t n = 0;
  for (const std::weak_ptr<StgIntersectionObject> &weak : obj->GetIntersectedIdList()) {
    const std::shared_ptr<StgIntersectionObject> other = weak.lock();
    if (!other || n >= max) continue;
    if (auto *enemy = dynamic_cast<StgEnemyObject *>(other.get())) out[n++] = enemy->GetObjectID();
  }
  return n;
}

int32_t Stg_Col_GetIntersectedShots(const int32_t handle, const int32_t owner, int32_t *out, const int32_t max) {
  StgIntersectionObject *obj = getIntersectionObject(handle);
  if (!obj || !out || max <= 0) return 0;
  const int typeOwner = owner == 0 ? StgShotObject::OWNER_PLAYER : StgShotObject::OWNER_ENEMY;
  int32_t n = 0;
  for (const std::weak_ptr<StgIntersectionObject> &weak : obj->GetIntersectedIdList()) {
    const std::shared_ptr<StgIntersectionObject> other = weak.lock();
    if (!other || n >= max) continue;
    if (auto *shot = dynamic_cast<StgShotObject *>(other.get())) {
      if (shot->GetOwnerType() == typeOwner) out[n++] = shot->GetObjectID();
    }
  }
  return n;
}

int32_t Stg_Col_AreIntersecting(const int32_t handleA, const int32_t handleB, const int32_t all) {
  StgIntersectionObject *a = getIntersectionObject(handleA);
  StgIntersectionObject *b = getIntersectionObject(handleB);
  if (!a || !b) return 0;

  // Only the hit areas that are switched on count. Shots say what theirs are; an object that does not (an enemy, the player) is
  // taken to have the areas it registered: for an enemy the one player shots hit this frame, and the circles that follow the object.
  using Targets = Vec<Rc<StgIntersectionTarget>>;
  const auto active = [](StgIntersectionObject *obj) {
    Targets targets;
    for (const auto &[enabled, target] : obj->GetIntersectionTargetList()) {
      if (enabled && target) targets.push_back(target);
    }
    if (targets.empty()) {
      if (auto *enemy = dynamic_cast<StgEnemyObject *>(obj)) {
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
    for (const Rc<StgIntersectionTarget> &ta : targetsA) {
      for (const Rc<StgIntersectionTarget> &tb : targetsB) {
        if (StgIntersectionManager::IsIntersected(ta.get(), tb.get())) return 1;
      }
    }
    return 0;
  }

  // Every hit area of both has to touch at least one of the other's
  Vec<bool> hitA(targetsA.size(), false), hitB(targetsB.size(), false);
  for (size_t i = 0; i < targetsA.size(); ++i) {
    for (size_t j = 0; j < targetsB.size(); ++j) {
      if (StgIntersectionManager::IsIntersected(targetsA[i].get(), targetsB[j].get())) hitA[i] = hitB[j] = true;
    }
  }
  return std::ranges::all_of(hitA, [](const bool hit) { return hit; }) && std::ranges::all_of(hitB, [](const bool hit) { return hit; });
}

namespace {
StgCurveLaserObject *getCurveLaser(const int32_t handle) {
  StgStageController *stage = currentStage();
  return stage ? dynamic_cast<StgCurveLaserObject *>(stage->GetMainObjectManager()->GetObject(handle).get()) : nullptr;
}

StgCurveLaserObject::LaserNode *getCurveNode(const int32_t handle, const int32_t index) {
  StgCurveLaserObject *laser = getCurveLaser(handle);
  return laser && index >= 0 ? laser->GetNodeAt(static_cast<size_t>(index)) : nullptr;
}

// The offset of a node's two corners from its point: perpendicular to the heading
void setNodeHeading(StgCurveLaserObject::LaserNode *node, const double heading) {
  const double angle = Math::DegreeToRadian(heading);
  const vec2 offset{-std::sin(angle), std::cos(angle)};
  node->vertOff[0] = offset;
  node->vertOff[1] = -offset;
}
} // namespace

int32_t Stg_CrLaser_GetNodeCount(const int32_t handle) {
  const StgCurveLaserObject *laser = getCurveLaser(handle);
  return laser ? static_cast<int32_t>(laser->GetNodeCount()) : 0;
}

int32_t Stg_CrLaser_GetNode(const int32_t handle, const int32_t index, double *out) {
  const StgCurveLaserObject::LaserNode *node = getCurveNode(handle, index);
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
  StgCurveLaserObject::LaserNode *node = getCurveNode(handle, index);
  if (!node) return;
  node->pos = vec2{x, y};
  setNodeHeading(node, heading);
  node->color = color;
  node->widthMul = widthFactor;
}

void Stg_CrLaser_SetNodePosition(const int32_t handle, const int32_t index, const float x, const float y) {
  if (StgCurveLaserObject::LaserNode *node = getCurveNode(handle, index)) node->pos = vec2{x, y};
}

void Stg_CrLaser_SetNodeAngle(const int32_t handle, const int32_t index, const double heading) {
  if (StgCurveLaserObject::LaserNode *node = getCurveNode(handle, index)) setNodeHeading(node, heading);
}

void Stg_CrLaser_SetNodeWidthFactor(const int32_t handle, const int32_t index, const float widthFactor) {
  if (StgCurveLaserObject::LaserNode *node = getCurveNode(handle, index)) node->widthMul = widthFactor;
}

void Stg_CrLaser_SetNodeColor(const int32_t handle, const int32_t index, const uint32_t color) {
  if (StgCurveLaserObject::LaserNode *node = getCurveNode(handle, index)) node->color = color;
}

void Stg_CrLaser_AddNode(
  const int32_t handle, const float x, const float y, const double heading, const uint32_t color, const float widthFactor
) {
  StgCurveLaserObject *laser = getCurveLaser(handle);
  if (!laser) return;
  const double angle = Math::DegreeToRadian(heading);
  laser->PushNode(laser->CreateNode(
    vec2{x, y}, vec2{static_cast<float>(-std::sin(angle)), static_cast<float>(std::cos(angle))}, widthFactor, color
  ));
}

void Stg_CrLaser_SetTipDecrement(const int32_t handle, const float decrement) {
  if (StgCurveLaserObject *laser = getCurveLaser(handle)) laser->SetTipDecrement(decrement);
}

void Stg_CrLaser_SetTipCapping(const int32_t handle, const int32_t enable) {
  if (StgCurveLaserObject *laser = getCurveLaser(handle)) laser->SetTipCapping(enable != 0);
}

void Stg_Player_SetSpeed(const int32_t handle, const double fast, const double slow) {
  if (StgPlayerObject *player = getStgPlayer(handle)) {
    player->SetFastSpeed(fast);
    player->SetSlowSpeed(slow);
  }
}

void Stg_Player_SetForbidShot(const int32_t handle, const int32_t forbid) {
  if (StgPlayerObject *player = getStgPlayer(handle)) player->SetForbidShot(forbid != 0);
}

void Stg_Player_SetForbidSpell(const int32_t handle, const int32_t forbid) {
  if (StgPlayerObject *player = getStgPlayer(handle)) player->SetForbidSpell(forbid != 0);
}

int32_t Stg_Player_IsPermitShot(const int32_t handle) {
  StgPlayerObject *player = getStgPlayer(handle);
  return player && player->IsPermitShot();
}

int32_t Stg_Player_IsPermitSpell(const int32_t handle) {
  StgPlayerObject *player = getStgPlayer(handle);
  return player && player->IsPermitSpell();
}

int32_t Stg_Player_IsWaitLastSpell(const int32_t handle) {
  StgPlayerObject *player = getStgPlayer(handle);
  return player && player->IsWaitLastSpell();
}

int32_t Stg_Player_IsSpellActive(const int32_t handle) {
  StgPlayerObject *player = getStgPlayer(handle);
  if (!player) return 0;
  const auto spell = player->GetSpellManageObject();
  return spell && !spell->IsDeleted();
}

void Stg_Player_SetItemScope(const int32_t handle, const double radius) {
  if (StgPlayerObject *player = getStgPlayer(handle)) player->SetItemIntersectionRadius(radius);
}

void Stg_Player_SetInvincibleGraze(const int32_t handle, const int32_t enable) {
  if (StgPlayerObject *player = getStgPlayer(handle)) player->SetEnableInvincibleGraze(enable != 0);
}

void Stg_Player_SetEraseShotOnHit(const int32_t handle, const int32_t enable) {
  if (StgPlayerObject *player = getStgPlayer(handle)) player->SetDeleteShotOnHit(enable != 0);
}

void Stg_Player_SetStateEndEnable(const int32_t handle, const int32_t enable) {
  if (StgPlayerObject *player = getStgPlayer(handle)) player->SetEnableStateEnd(enable != 0);
}

void Stg_Player_SetShootdownEventEnable(const int32_t handle, const int32_t enable) {
  if (StgPlayerObject *player = getStgPlayer(handle)) player->SetEnableShootdownEvent(enable != 0);
}

void Stg_Player_SetRebirthPosition(const int32_t handle, const double x, const double y) {
  if (StgPlayerObject *player = getStgPlayer(handle)) player->SetRebirthPosition(x, y);
}

void Stg_Player_Kill(const int32_t handle) {
  if (StgPlayerObject *player = getStgPlayer(handle)) player->KillSelf(ID_INVALID);
}

void Stg_Player_SetDownStateFrame(const int32_t handle, const int32_t frames) {
  if (StgPlayerObject *player = getStgPlayer(handle)) player->SetDownStateFrame(frames);
}

int32_t Stg_Player_GetItemCollectY(const int32_t handle) {
  StgPlayerObject *player = getStgPlayer(handle);
  return player ? player->GetAutoItemCollectY() : -1;
}

double Stg_Player_GetSpeed(const int32_t handle, const int32_t slow) {
  StgPlayerObject *player = getStgPlayer(handle);
  if (!player) return 0.0;
  return slow ? player->GetSlowSpeed() : player->GetFastSpeed();
}

int32_t Stg_Player_GetClip(const int32_t handle, const int32_t side) {
  StgPlayerObject *player = getStgPlayer(handle);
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
  if (StgStageController *stage = currentStage()) stage->GetItemManager()->CollectItemsAll();
}

void Stg_CollectItemsInCircle(const float x, const float y, const float radius) {
  if (StgStageController *stage = currentStage()) {
    stage->GetItemManager()->CollectItemsInCircle(DxCircle(x, y, radius));
  }
}

void Stg_CancelCollectItems() {
  if (StgStageController *stage = currentStage()) stage->GetItemManager()->CancelCollectItems();
}

void Stg_SetItemAutoDeleteClip(const int32_t left, const int32_t top, const int32_t right, const int32_t bottom) {
  if (StgStageController *stage = currentStage()) {
    stage->GetItemManager()->SetItemDeleteClip(irect::fromLTRB(-left, -top, right, bottom));
  }
}

void Stg_SetEnemyAutoDeleteClip(const int32_t left, const int32_t top, const int32_t right, const int32_t bottom) {
  if (StgStageController *stage = currentStage()) {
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
  StgStageController *stage = currentStage();
  if (!stage || !out || max <= 0) return 0;
  Vec<int> ids;
  for (const Rc<StgEnemyObject> &enemy : stage->GetEnemyManager()->GetEnemyList()) {
    if (!enemy->IsDeleted()) ids.push_back(enemy->GetObjectID());
  }
  return copyIds(ids, out, max);
}

int32_t Stg_GetAllShotId(const int32_t owner, int32_t *out, const int32_t max) {
  StgStageController *stage = currentStage();
  if (!stage || !out || max <= 0) return 0;
  const int typeOwner = owner == 0 ? StgShotObject::OWNER_PLAYER : owner == 1 ? StgShotObject::OWNER_ENEMY : StgShotObject::OWNER_NULL;
  return copyIds(stage->GetShotManager()->GetShotIdInCircle(typeOwner, 0, 0, std::nullopt), out, max);
}

int32_t Stg_GetAllItemId(int32_t *out, const int32_t max) {
  StgStageController *stage = currentStage();
  if (!stage || !out || max <= 0) return 0;
  return copyIds(stage->GetItemManager()->GetItemIdInCircle(0, 0, std::nullopt, std::nullopt), out, max);
}

int32_t Stg_GetItemIdInCircle(
  const float x, const float y, const float radius, const int32_t itemType, const int32_t hasType, int32_t *out, const int32_t max
) {
  StgStageController *stage = currentStage();
  if (!stage || !out || max <= 0) return 0;
  std::optional<ItemType> type;
  if (hasType) type = static_cast<ItemType>(itemType);
  return copyIds(stage->GetItemManager()->GetItemIdInCircle(static_cast<int>(x), static_cast<int>(y), static_cast<int>(radius), type), out, max);
}

void Stg_Enemy_SetDeleteFrame(const int32_t handle, const int32_t frames) {
  if (auto *enemy = dynamic_cast<StgEnemyObject *>(getStgObject(handle))) enemy->SetAutoDeleteFrame(frames);
}

void Stg_Enemy_SetMaximumDamage(const int32_t handle, const double damage) {
  if (auto *enemy = dynamic_cast<StgEnemyObject *>(getStgObject(handle))) enemy->SetMaximumDamage(damage);
}

void Stg_Enemy_AddLifeEx(const int32_t handle, const double delta) {
  if (auto *enemy = dynamic_cast<StgEnemyObject *>(getStgObject(handle))) enemy->AddLife2(delta);
}

void Stg_Enemy_SetDamageRateByShotData(const int32_t handle, const int32_t shotDataId, const double rate) {
  if (auto *enemy = dynamic_cast<StgEnemyObject *>(getStgObject(handle))) enemy->SetShotDamageRateByShotDataID(shotDataId, rate);
}

void Stg_Enemy_SetIntersectionPositionFetching(const int32_t handle, const int32_t enable) {
  if (auto *enemy = dynamic_cast<StgEnemyObject *>(getStgObject(handle))) enemy->SetEnableGetIntersectionPosition(enable != 0);
}

void Stg_Player_ClearIntersection(const int32_t handle) {
  if (StgPlayerObject *player = getStgPlayer(handle)) player->ClearIntersectionRelativeTarget();
}

void Stg_Player_SetRebirthFrame(const int32_t handle, const int32_t frame) {
  if (StgPlayerObject *player = getStgPlayer(handle)) player->SetRebirthFrame(frame);
}

void Stg_Player_SetItemCollectY(const int32_t handle, const int32_t y) {
  if (StgPlayerObject *player = getStgPlayer(handle)) player->SetAutoItemCollectY(y);
}

void Stg_Player_SetInvincibilityFrame(const int32_t handle, const int32_t frame) {
  if (StgPlayerObject *player = getStgPlayer(handle)) player->SetInvincibilityFrame(frame);
}

int32_t Stg_Input_GetVirtualKeyState(const int32_t key) {
  return static_cast<int32_t>(Input::instance().getVirtualKeyState(static_cast<VirtualKey>(key)));
}

int32_t Stg_LoadItemData(const char *pathUtf8) {
  StgStageController *stage = currentStage();
  if (!stage || !pathUtf8) return 0;

  return stage->GetItemManager()->LoadItemData(pathUtf8) ? 1 : 0;
}

int32_t Stg_CreateItemA1(const int32_t itemType, const float x, const float y, const int64_t score) {
  StgStageController *stage = currentStage();
  if (!stage) return -1;

  StgItemManager *itemManager = stage->GetItemManager();
  if (itemManager->GetItemCount() >= StgItemManager::ITEM_MAX) return -1;

  Rc<StgItemObject> obj = itemManager->CreateItem(static_cast<ItemType>(itemType));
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

  if (auto obj = std::dynamic_pointer_cast<StgItemObject_User>(currentStage()->GetMainObjectManager()->GetObject(id)))
    obj->SetToPosition(Math::DVec2{static_cast<double>(destX), static_cast<double>(destY)});
  return id;
}

void Stg_SetDefaultBonusItemEnable(const int32_t enable) {
  if (StgStageController *stage = currentStage()) stage->GetItemManager()->useDefaultBonusItem = enable != 0;
}

static StgItemObject *getStgItem(const int32_t handle) {
  StgStageController *stage = currentStage();
  if (!stage) return nullptr;
  return dynamic_cast<StgItemObject *>(stage->GetMainObjectManager()->GetObject(handle).get());
}

void Stg_Item_SetRenderScoreEnable(const int32_t handle, const int32_t enable) {
  if (StgItemObject *item = getStgItem(handle)) item->useDefaultScoreText = enable != 0;
}

void Stg_Item_SetScale(const int32_t handle, const float scale) {
  if (StgItemObject *item = getStgItem(handle)) item->SetScale(vec3{scale, scale, 1.f});
}

void Stg_Item_SetAngleZ(const int32_t handle, const float degrees) {
  if (StgItemObject *item = getStgItem(handle)) {
    vec3 angle = item->GetAngle();
    angle.z = glm::radians(degrees);
    item->SetAngle(angle);
  }
}

void Stg_Item_MoveToPlayer(const int32_t handle) {
  if (StgItemObject *item = getStgItem(handle)) item->SetMoveType(StgMovePattern_Item::ItemMoveType::ToPlayer);
}

int32_t Stg_CreateItemU1(const int32_t imageId, const float x, const float y, const int64_t score) {
  StgStageController *stage = currentStage();
  if (!stage) return -1;

  StgItemManager *itemManager = stage->GetItemManager();
  if (itemManager->GetItemCount() >= StgItemManager::ITEM_MAX) return -1;

  Rc<StgItemObject> baseObj = itemManager->CreateItem(ItemType::User);
  Rc<StgItemObject_User> obj = std::dynamic_pointer_cast<StgItemObject_User>(baseObj);
  const int id = stage->GetMainObjectManager()->AddObject(obj);
  if (id < 0) return -1;

  itemManager->AddItem(obj);

  obj->SetX(x);
  obj->SetY(y);
  obj->score = score;
  obj->SetToPosition(Math::DVec2{static_cast<double>(x), static_cast<double>(y) - 128});
  obj->SetImageID(imageId);
  obj->SetMoveType(StgMovePattern_Item::ItemMoveType::ToPosition);

  return id;
}

int32_t Stg_CreateItemScore(const int64_t score, const float x, const float y) {
  StgStageController *stage = currentStage();
  if (!stage) return -1;

  StgItemManager *itemManager = stage->GetItemManager();
  if (itemManager->GetItemCount() >= StgItemManager::ITEM_MAX) return -1;

  Rc<StgItemObject_ScoreText> obj(new StgItemObject_ScoreText(stage));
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
StgMovePattern_Angle *angleOf(StgMoveObject *obj) {
  if (auto *pattern = dynamic_cast<StgMovePattern_Angle *>(obj->GetPattern())) return pattern;
  obj->AddPattern(0, std::make_unique<StgMovePattern_Angle>(obj));
  return dynamic_cast<StgMovePattern_Angle *>(obj->GetPattern());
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
void setVelocityXY(StgMovePattern_XY *pattern, const double vx, const double vy) {
  if (auto *withAngle = dynamic_cast<StgMovePattern_XY_Angle *>(pattern)) {
    withAngle->SetSpeedXY(vx, vy);
  } else {
    pattern->SetSpeedX(vx);
    pattern->SetSpeedY(vy);
  }
}
} // namespace

void Stg_Object_SetSpeed(const int32_t handle, const double speed) {
  StgMoveObject *obj = getStgMoveObject(handle);
  if (!obj) return;
  if (auto *xy = dynamic_cast<StgMovePattern_XY *>(obj->GetPattern())) {
    double vx = xy->GetSpeedX(), vy = xy->GetSpeedY();
    resizeVector(vx, vy, speed, xy->GetDirectionAngle());
    setVelocityXY(xy, vx, vy);
    return;
  }
  angleOf(obj)->speed = speed;
}

void Stg_Object_SetDirectionAngle(const int32_t handle, const double angleDegrees) {
  StgMoveObject *obj = getStgMoveObject(handle);
  if (!obj) return;
  const double angle = Math::DegreeToRadian(angleDegrees);
  if (auto *xy = dynamic_cast<StgMovePattern_XY *>(obj->GetPattern())) {
    const double speed = xy->GetSpeed();
    setVelocityXY(xy, std::cos(angle) * speed, std::sin(angle) * speed);
    return;
  }
  angleOf(obj)->SetDirectionAngle(angle);
}

double Stg_Object_GetSpeed(const int32_t handle) {
  StgMoveObject *obj = getStgMoveObject(handle);
  return obj ? obj->GetSpeed() : 0.0;
}

int32_t Stg_CreateEnemy(const int32_t isBoss) {
  StgStageController *stage = currentStage();
  if (!stage) return -1;

  Rc<StgEnemyObject> obj =
    isBoss ? Rc<StgEnemyObject>(new StgEnemyBossObject(stage)) : Rc<StgEnemyObject>(new StgEnemyObject(stage));
  const int id = stage->GetMainObjectManager()->AddObject(obj);
  if (id < 0) return -1;

  stage->GetEnemyManager()->AddEnemy(obj);

  return id;
}

namespace {
// 0 = both sides, 1 = the player's shots and spells only, 2 = the player only; anything else is taken as both
StgIntersectionObject::HitRoute hitRoute(const int32_t route) {
  switch (route) {
  case 1:
    return StgIntersectionObject::HitRoute::ToShot;
  case 2:
    return StgIntersectionObject::HitRoute::ToPlayer;
  default:
    return StgIntersectionObject::HitRoute::Both;
  }
}

void addEnemyRelativeBox(const int32_t handle, const int32_t route, const DxRoundedBox &box) {
  StgEnemyObject *obj = getStgEnemy(handle);
  if (!obj) return;
  if (auto target = boxTarget(StgIntersectionTarget::TYPE_ENEMY, obj->GetOwnObject(), box))
    obj->AddIntersectionRelativeTarget(target, hitRoute(route));
}
} // namespace

void Stg_Enemy_AddIntersectionRect(const int32_t handle, const float offsetX, const float offsetY, const float width,
                                   const float height, const float angle, const float cornerRadius) {
  Stg_Enemy_AddColliderRect(handle, 0, offsetX, offsetY, width, height, angle, cornerRadius);
}

void Stg_Enemy_AddIntersectionCapsule(const int32_t handle, const float x1, const float y1, const float x2, const float y2,
                                      const float radius) {
  Stg_Enemy_AddColliderCapsule(handle, 0, x1, y1, x2, y2, radius);
}

void Stg_Enemy_AddIntersectionCircle(
  const int32_t handle, const float offsetX, const float offsetY, const float radius
) {
  Stg_Enemy_AddColliderCircle(handle, 0, offsetX, offsetY, radius);
}

void Stg_Enemy_AddColliderCircle(const int32_t handle, const int32_t route, const float offsetX, const float offsetY,
                                 const float radius) {
  StgEnemyObject *obj = getStgEnemy(handle);
  if (!obj) return;

  Rc<StgIntersectionTarget_Circle> target(new StgIntersectionTarget_Circle());
  target->SetTargetType(StgIntersectionTarget::TYPE_ENEMY);
  target->SetObject(obj->GetOwnObject());
  target->SetCircle(DxCircle(offsetX, offsetY, radius));
  obj->AddIntersectionRelativeTarget(target, hitRoute(route));
}

void Stg_Enemy_AddColliderRect(const int32_t handle, const int32_t route, const float offsetX, const float offsetY,
                               const float width, const float height, const float angle, const float cornerRadius) {
  addEnemyRelativeBox(handle, route, rectShape(offsetX, offsetY, width, height, angle, cornerRadius));
}

void Stg_Enemy_AddColliderCapsule(const int32_t handle, const int32_t route, const float x1, const float y1, const float x2,
                                  const float y2, const float radius) {
  addEnemyRelativeBox(handle, route, DxRoundedBox::Capsule(x1, y1, x2, y2, radius));
}

void Stg_Enemy_ClearColliders(const int32_t handle) {
  if (StgEnemyObject *obj = getStgEnemy(handle)) obj->ClearIntersectionRelativeTarget();
}

double Stg_Enemy_GetLife(const int32_t handle) {
  StgEnemyObject *obj = getStgEnemy(handle);
  return obj ? obj->GetLife() : 0.0;
}

void Stg_Enemy_SetLife(const int32_t handle, const double life) {
  if (StgEnemyObject *obj = getStgEnemy(handle)) obj->SetLife(life);
}

void Stg_Enemy_AddLife(const int32_t handle, const double delta) {
  if (StgEnemyObject *obj = getStgEnemy(handle)) obj->AddLife(delta);
}

double Stg_Enemy_GetLifeDelta(const int32_t handle) {
  StgEnemyObject *obj = getStgEnemy(handle);
  return obj ? obj->GetLifeDelta() : 0.0;
}

void Stg_Enemy_SetAutoDelete(const int32_t handle, const int32_t enable) {
  if (StgEnemyObject *obj = getStgEnemy(handle)) obj->SetAutoDelete(enable != 0);
}

//****************************************************************************
// Stage queries, movement patterns, enemy/player collision
//****************************************************************************
int32_t Stg_GetPlayerObjectID() {
  StgStageController *stage = currentStage();
  return stage ? stage->GetMainObjectManager()->GetPlayerObjectID() : -1;
}

void Stg_GetStgFrame(int32_t *out4) {
  StgStageController *stage = currentStage();
  if (!stage || !out4) return;

  const irect *rc = stage->GetStageInformation()->GetStgFrameRect();
  out4[0] = rc->left();
  out4[1] = rc->top();
  out4[2] = rc->right();
  out4[3] = rc->bottom();
}

uint32_t Stg_Rand_GetSeed() {
  StgStageController *stage = currentStage();
  return stage ? stage->GetStageInformation()->GetRandProvider()->getSeed() : 0;
}

void Stg_Rand_SetSeed(const uint32_t seed) {
  if (StgStageController *stage = currentStage()) {
    stage->GetStageInformation()->GetRandProvider()->initialize(seed);
  }
}

void Stg_Replay_Start(const int32_t mode, const uint32_t *frames, const int32_t count) {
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

int32_t Stg_Replay_IsExhausted() { return Input::instance().replayExhausted() ? 1 : 0; }

void Stg_ResetStage() { engine().scriptWorld().reset(); }

void Stg_SetStgFrame(const int32_t left, const int32_t top, const int32_t right, const int32_t bottom) {
  StgStageController *stage = currentStage();
  if (stage) stage->GetStageInformation()->SetStgFrameRect(irect::fromLTRB(left, top, right, bottom));
}

int32_t Stg_Object_IsDeleted(const int32_t handle) {
  DxScriptRenderObject *obj = getStgObject(handle);
  return !obj || obj->IsDeleted() ? 1 : 0;
}

double Stg_Object_GetDirectionAngle(const int32_t handle) {
  StgMoveObject *obj = getStgMoveObject(handle);
  return obj ? Math::RadianToDegree(obj->GetDirectionAngle()) : 0.0;
}

double Stg_Rand(const double min, const double max) {
  StgStageController *stage = currentStage();
  if (!stage) return min;
  return stage->GetStageInformation()->GetRandProvider()->getReal(min, max);
}

int32_t Stg_RandInt(const int32_t min, const int32_t max) {
  StgStageController *stage = currentStage();
  if (!stage) return min;
  return static_cast<int32_t>(
    stage->GetStageInformation()->GetRandProvider()->getReal(static_cast<double>(min), max + 0.9999999)
  );
}

void Stg_Move_SetDestAtFrame(
  const int32_t handle, const double x, const double y, const int32_t frames, const int32_t lerpType
) {
  StgMoveObject *obj = getStgMoveObject(handle);
  if (!obj) return;

  const auto type = static_cast<Math::Lerp::Type>(std::max(0, lerpType));
  auto pattern = std::make_unique<StgMovePattern_Line_Frame>(obj);
  pattern->SetAtFrame(x, y, frames, Math::Lerp::GetFunc<double, double>(type), Math::Lerp::GetFuncDifferential<double>(type));
  obj->SetPattern(MOVE(pattern));
}

void Stg_Move_AddPatternA1(const int32_t handle, const int32_t frame, const double speed, const double angle) {
  StgMoveObject *obj = getStgMoveObject(handle);
  if (!obj) return;

  auto pattern = std::make_unique<StgMovePattern_Angle>(obj);
  pattern->AddCommand(StgMovePattern_Angle::SET_ZERO, 0);
  pattern->AddCommandChecked(StgMovePattern_Angle::SET_SPEED, speed);
  pattern->AddCommandChecked(StgMovePattern_Angle::SET_ANGLE, angle, Math::DegreeToRadian(angle));
  obj->AddPattern(frame, MOVE(pattern));
}

void Stg_Move_AddPattern(
  const int32_t handle, const int32_t frame, const double speed, const double angle, const double accel,
  const double maxSpeed, const double angularVelocity, const double angularAccel, const double angularMax,
  const int32_t shotDataId, const int32_t relativeHandle
) {
  StgMoveObject *obj = getStgMoveObject(handle);
  if (!obj) return;

  auto pattern = std::make_unique<StgMovePattern_Angle>(obj);
  pattern->AddCommandChecked(StgMovePattern_Angle::SET_SPEED, speed);
  pattern->AddCommandChecked(StgMovePattern_Angle::SET_ANGLE, angle, Math::DegreeToRadian(angle));
  pattern->AddCommandChecked(StgMovePattern_Angle::SET_ACCEL, accel);
  pattern->AddCommandChecked(StgMovePattern_Angle::SET_SPMAX, maxSpeed);
  pattern->AddCommandChecked(StgMovePattern_Angle::SET_AGVEL, angularVelocity, Math::DegreeToRadian(angularVelocity));
  pattern->AddCommandChecked(StgMovePattern_Angle::SET_AGACC, angularAccel, Math::DegreeToRadian(angularAccel));
  pattern->AddCommandChecked(StgMovePattern_Angle::SET_AGMAX, angularMax, Math::DegreeToRadian(angularMax));

  if (shotDataId != static_cast<int32_t>(StgMovePattern::NO_CHANGE)) pattern->shotDataId = shotDataId;
  if (relativeHandle >= 0) pattern->SetRelativeObject(relativeHandle);

  obj->AddPattern(frame, MOVE(pattern));
}

void Stg_Move_SetAcceleration(const int32_t handle, const double acceleration) {
  StgMoveObject *obj = getStgMoveObject(handle);
  if (!obj) return;
  if (auto *xy = dynamic_cast<StgMovePattern_XY *>(obj->GetPattern())) {
    resizeVector(xy->accelerationX, xy->accelerationY, acceleration, xy->GetDirectionAngle());
    return;
  }
  angleOf(obj)->acceleration = acceleration;
}

void Stg_Move_SetMaxSpeed(const int32_t handle, const double maxSpeed) {
  StgMoveObject *obj = getStgMoveObject(handle);
  if (!obj) return;
  if (auto *xy = dynamic_cast<StgMovePattern_XY *>(obj->GetPattern())) {
    resizeVector(xy->maxSpeedX, xy->maxSpeedY, maxSpeed, xy->GetDirectionAngle());
    return;
  }
  angleOf(obj)->maxSpeed = maxSpeed;
}

void Stg_Move_SetAngularVelocity(const int32_t handle, const double degrees) {
  StgMoveObject *obj = getStgMoveObject(handle);
  if (!obj) return;
  if (auto *withAngle = dynamic_cast<StgMovePattern_XY_Angle *>(obj->GetPattern())) {
    withAngle->angOffsetVelocity = Math::DegreeToRadian(degrees);
    return;
  }
  angleOf(obj)->angularVelocity = Math::DegreeToRadian(degrees);
}

void Stg_Move_SetAngularAcceleration(const int32_t handle, const double degrees) {
  StgMoveObject *obj = getStgMoveObject(handle);
  if (!obj) return;
  if (auto *withAngle = dynamic_cast<StgMovePattern_XY_Angle *>(obj->GetPattern())) {
    withAngle->angOffsetAcceleration = Math::DegreeToRadian(degrees);
    return;
  }
  angleOf(obj)->angularAcceleration = Math::DegreeToRadian(degrees);
}

void Stg_Move_SetAngularMaxVelocity(const int32_t handle, const double degrees) {
  StgMoveObject *obj = getStgMoveObject(handle);
  if (!obj) return;
  if (auto *withAngle = dynamic_cast<StgMovePattern_XY_Angle *>(obj->GetPattern())) {
    withAngle->angOffsetMaxVelocity = Math::DegreeToRadian(degrees);
    return;
  }
  angleOf(obj)->angularMaxVelocity = Math::DegreeToRadian(degrees);
}

namespace {
// ObjMove_SetSpeedX / SetSpeedY / SetSpeedXY: the new velocity along the axes (vx / vy set; the other one stays) on whatever pattern
// the object moves by. An angle pattern takes the velocity as a speed and a heading, a pattern with no kind that holds axis velocities
// is replaced by a fresh XY pattern.
void setAxisSpeed(StgMoveObject *obj, const std::optional<double> speedX, const std::optional<double> speedY) {
  StgMovePattern *pattern = obj->GetPattern();
  if (auto *angle = dynamic_cast<StgMovePattern_Angle *>(pattern)) {
    const double vx = speedX ? *speedX : angle->GetSpeedX();
    const double vy = speedY ? *speedY : angle->GetSpeedY();
    angle->SetDirectionAngle(std::atan2(vy, vx));
    angle->speed = std::hypot(vx, vy);
  } else if (auto *xy = dynamic_cast<StgMovePattern_XY *>(pattern)) {
    setVelocityXY(xy, speedX ? *speedX : xy->GetSpeedX(), speedY ? *speedY : xy->GetSpeedY());
  } else {
    if (speedX) obj->SetSpeedX(*speedX);
    if (speedY) obj->SetSpeedY(*speedY);
  }
}
} // namespace

void Stg_Move_SetSpeedX(const int32_t handle, const double speedX) {
  if (StgMoveObject *obj = getStgMoveObject(handle)) setAxisSpeed(obj, speedX, std::nullopt);
}

void Stg_Move_SetSpeedY(const int32_t handle, const double speedY) {
  if (StgMoveObject *obj = getStgMoveObject(handle)) setAxisSpeed(obj, std::nullopt, speedY);
}

void Stg_Move_SetSpeedXY(const int32_t handle, const double speedX, const double speedY) {
  if (StgMoveObject *obj = getStgMoveObject(handle)) setAxisSpeed(obj, speedX, speedY);
}

double Stg_Move_GetSpeedX(const int32_t handle) {
  StgMoveObject *obj = getStgMoveObject(handle);
  return obj && obj->GetPattern() ? obj->GetPattern()->GetSpeedX() : 0.0;
}

double Stg_Move_GetSpeedY(const int32_t handle) {
  StgMoveObject *obj = getStgMoveObject(handle);
  return obj && obj->GetPattern() ? obj->GetPattern()->GetSpeedY() : 0.0;
}

void Stg_Move_SetDestAtSpeed(const int32_t handle, const double x, const double y, const double speed) {
  StgMoveObject *obj = getStgMoveObject(handle);
  if (!obj) return;
  auto pattern = std::make_unique<StgMovePattern_Line_Speed>(obj);
  pattern->SetAtSpeed(x, y, speed);
  obj->SetPattern(MOVE(pattern));
}

void Stg_Move_SetDestAtWeight(const int32_t handle, const double x, const double y, const double weight, const double maxSpeed) {
  StgMoveObject *obj = getStgMoveObject(handle);
  if (!obj) return;
  auto pattern = std::make_unique<StgMovePattern_Line_Weight>(obj);
  pattern->SetAtWeight(x, y, weight, maxSpeed);
  obj->SetPattern(MOVE(pattern));
}

void Stg_Move_AddPatternXY(
  const int32_t handle, const int32_t frame, const int32_t reset, const double speedX, const double speedY, const double accelX,
  const double accelY, const double maxX, const double maxY, const int32_t shotDataId
) {
  StgMoveObject *obj = getStgMoveObject(handle);
  if (!obj) return;

  auto pattern = std::make_unique<StgMovePattern_XY>(obj);
  if (reset) pattern->AddCommand(StgMovePattern_XY::SET_ZERO, 0);
  pattern->AddCommandChecked(StgMovePattern_XY::SET_S_X, speedX);
  pattern->AddCommandChecked(StgMovePattern_XY::SET_S_Y, speedY);
  pattern->AddCommandChecked(StgMovePattern_XY::SET_A_X, accelX);
  pattern->AddCommandChecked(StgMovePattern_XY::SET_A_Y, accelY);
  pattern->AddCommandChecked(StgMovePattern_XY::SET_M_X, maxX);
  pattern->AddCommandChecked(StgMovePattern_XY::SET_M_Y, maxY);
  if (shotDataId != static_cast<int32_t>(StgMovePattern::NO_CHANGE)) pattern->shotDataId = shotDataId;
  obj->AddPattern(static_cast<uint32_t>(std::max(frame, 0)), MOVE(pattern));
}

void Stg_Move_AddPatternXYAngle(
  const int32_t handle, const int32_t frame, const int32_t reset, const double speedX, const double speedY, const double accelX,
  const double accelY, const double maxX, const double maxY, const double angleOffset, const double angularVelocity,
  const double angularAccel, const double angularMax, const int32_t shotDataId
) {
  StgMoveObject *obj = getStgMoveObject(handle);
  if (!obj) return;

  auto pattern = std::make_unique<StgMovePattern_XY_Angle>(obj);
  if (reset) pattern->AddCommand(StgMovePattern_XY_Angle::SET_ZERO, 0);
  pattern->AddCommandChecked(StgMovePattern_XY_Angle::SET_S_X, speedX);
  pattern->AddCommandChecked(StgMovePattern_XY_Angle::SET_S_Y, speedY);
  pattern->AddCommandChecked(StgMovePattern_XY_Angle::SET_A_X, accelX);
  pattern->AddCommandChecked(StgMovePattern_XY_Angle::SET_A_Y, accelY);
  pattern->AddCommandChecked(StgMovePattern_XY_Angle::SET_M_X, maxX);
  pattern->AddCommandChecked(StgMovePattern_XY_Angle::SET_M_Y, maxY);
  pattern->AddCommandChecked(StgMovePattern_XY_Angle::SET_ANGLE, angleOffset, Math::DegreeToRadian(angleOffset));
  pattern->AddCommandChecked(StgMovePattern_XY_Angle::SET_AGVEL, angularVelocity, Math::DegreeToRadian(angularVelocity));
  pattern->AddCommandChecked(StgMovePattern_XY_Angle::SET_AGACC, angularAccel, Math::DegreeToRadian(angularAccel));
  pattern->AddCommandChecked(StgMovePattern_XY_Angle::SET_AGMAX, angularMax, Math::DegreeToRadian(angularMax));
  if (shotDataId != static_cast<int32_t>(StgMovePattern::NO_CHANGE)) pattern->shotDataId = shotDataId;
  obj->AddPattern(static_cast<uint32_t>(std::max(frame, 0)), MOVE(pattern));
}

void Stg_Move_AddPatternLineSpeed(const int32_t handle, const int32_t frame, const double x, const double y, const double speed) {
  StgMoveObject *obj = getStgMoveObject(handle);
  if (!obj) return;
  auto pattern = std::make_unique<StgMovePattern_Line_Speed>(obj);
  pattern->AddCommandChecked(StgMovePattern_Line::SET_DX, x);
  pattern->AddCommandChecked(StgMovePattern_Line::SET_DY, y);
  pattern->AddCommandChecked(StgMovePattern_Line::SET_SP, speed);
  obj->AddPattern(static_cast<uint32_t>(std::max(frame, 0)), MOVE(pattern));
}

void Stg_Move_AddPatternLineFrame(
  const int32_t handle, const int32_t frame, const double x, const double y, const int32_t frames, const int32_t lerpType
) {
  StgMoveObject *obj = getStgMoveObject(handle);
  if (!obj) return;
  auto pattern = std::make_unique<StgMovePattern_Line_Frame>(obj);
  pattern->AddCommandChecked(StgMovePattern_Line::SET_DX, x);
  pattern->AddCommandChecked(StgMovePattern_Line::SET_DY, y);
  pattern->AddCommand(StgMovePattern_Line::SET_FR, frames);
  pattern->AddCommand(StgMovePattern_Line::SET_LP, std::max(0, lerpType));
  obj->AddPattern(static_cast<uint32_t>(std::max(frame, 0)), MOVE(pattern));
}

void Stg_Move_AddPatternLineWeight(
  const int32_t handle, const int32_t frame, const double x, const double y, const double weight, const double maxSpeed
) {
  StgMoveObject *obj = getStgMoveObject(handle);
  if (!obj) return;
  auto pattern = std::make_unique<StgMovePattern_Line_Weight>(obj);
  pattern->AddCommandChecked(StgMovePattern_Line::SET_DX, x);
  pattern->AddCommandChecked(StgMovePattern_Line::SET_DY, y);
  pattern->AddCommandChecked(StgMovePattern_Line::SET_WG, weight);
  pattern->AddCommandChecked(StgMovePattern_Line::SET_MS, maxSpeed);
  obj->AddPattern(static_cast<uint32_t>(std::max(frame, 0)), MOVE(pattern));
}

int32_t Stg_Move_GetMoveFrame(const int32_t handle) {
  StgMoveObject *obj = getStgMoveObject(handle);
  return obj ? obj->GetMoveFrame() : 0;
}

int32_t Stg_Move_GetMovementType(const int32_t handle) {
  StgMoveObject *obj = getStgMoveObject(handle);
  return obj && obj->GetPattern() ? static_cast<int32_t>(obj->GetPattern()->GetType()) : 0;
}

void Stg_Move_SetProcessMovement(const int32_t handle, const int32_t enable) {
  if (StgMoveObject *obj = getStgMoveObject(handle)) obj->enableMovement = enable != 0;
}

int32_t Stg_Move_GetProcessMovement(const int32_t handle) {
  StgMoveObject *obj = getStgMoveObject(handle);
  return obj ? obj->enableMovement : 1;
}

void Stg_Move_Cancel(const int32_t handle) {
  if (StgMoveObject *obj = getStgMoveObject(handle)) obj->SetPattern(nullptr);
}

namespace {
Rc<StgEnemyObject> getStgEnemyShared(const int32_t handle) {
  StgStageController *stage = currentStage();
  if (!stage) return nullptr;
  return std::dynamic_pointer_cast<StgEnemyObject>(stage->GetMainObjectManager()->GetObject(handle));
}
} // namespace

namespace {
// An enemy hit area for this frame: what player shots hit, or (toShot false) what hurts the player on contact
void setEnemyBox(const int32_t handle, const DxRoundedBox &box, const bool toShot) {
  StgStageController *stage = currentStage();
  const Rc<StgEnemyObject> obj = getStgEnemyShared(handle);
  if (!stage || !obj) return;
  const auto target = boxTarget(StgIntersectionTarget::TYPE_ENEMY, obj, box);
  if (!target) return;
  if (toShot) {
    stage->GetIntersectionManager()->AddEnemyTargetToShot(target);
    obj->AddReferenceToShotIntersection(target);
  } else {
    stage->GetIntersectionManager()->AddEnemyTargetToPlayer(target);
    obj->AddReferenceToPlayerIntersection(target);
  }
}
} // namespace

void Stg_Enemy_SetIntersectionRectToShot(const int32_t handle, const float x, const float y, const float width,
                                         const float height, const float angle, const float cornerRadius) {
  setEnemyBox(handle, rectShape(x, y, width, height, angle, cornerRadius), true);
}

void Stg_Enemy_SetIntersectionRectToPlayer(const int32_t handle, const float x, const float y, const float width,
                                           const float height, const float angle, const float cornerRadius) {
  setEnemyBox(handle, rectShape(x, y, width, height, angle, cornerRadius), false);
}

void Stg_Enemy_SetIntersectionCapsuleToShot(const int32_t handle, const float x1, const float y1, const float x2,
                                            const float y2, const float radius) {
  setEnemyBox(handle, DxRoundedBox::Capsule(x1, y1, x2, y2, radius), true);
}

void Stg_Enemy_SetIntersectionCapsuleToPlayer(const int32_t handle, const float x1, const float y1, const float x2,
                                              const float y2, const float radius) {
  setEnemyBox(handle, DxRoundedBox::Capsule(x1, y1, x2, y2, radius), false);
}

void Stg_Enemy_SetIntersectionCircleToShot(const int32_t handle, const float x, const float y, const float radius) {
  StgStageController *stage = currentStage();
  const Rc<StgEnemyObject> obj = getStgEnemyShared(handle);
  if (!stage || !obj) return;

  Rc<StgIntersectionTarget_Circle> target(new StgIntersectionTarget_Circle());
  target->SetTargetType(StgIntersectionTarget::TYPE_ENEMY);
  target->SetObject(obj);
  target->SetCircle(DxCircle(x, y, radius));
  stage->GetIntersectionManager()->AddEnemyTargetToShot(target);
  obj->AddReferenceToShotIntersection(target);
}

void Stg_Enemy_SetIntersectionCircleToPlayer(const int32_t handle, const float x, const float y, const float radius) {
  StgStageController *stage = currentStage();
  const Rc<StgEnemyObject> obj = getStgEnemyShared(handle);
  if (!stage || !obj) return;

  Rc<StgIntersectionTarget_Circle> target(new StgIntersectionTarget_Circle());
  target->SetTargetType(StgIntersectionTarget::TYPE_ENEMY);
  target->SetObject(obj);
  target->SetCircle(DxCircle(x, y, radius));
  stage->GetIntersectionManager()->AddEnemyTargetToPlayer(target);
  obj->AddReferenceToPlayerIntersection(target);
}

void Stg_Enemy_SetDamageRate(const int32_t handle, const double rateShot, const double rateSpell) {
  if (StgEnemyObject *obj = getStgEnemy(handle)) obj->SetDamageRate(rateShot, rateSpell);
}

void Stg_Player_AddIntersectionCircle(
  const int32_t handle, const float offsetX, const float offsetY, const float hitRadius, const float grazeRadius
) {
  StgStageController *stage = currentStage();
  if (!stage) return;
  const Rc<StgPlayerObject> obj = std::dynamic_pointer_cast<StgPlayerObject>(stage->GetMainObjectManager()->GetObject(handle));
  if (!obj) return;

  DxCircle circle(offsetX, offsetY, hitRadius);

  Rc<StgIntersectionTarget_Player> target(new StgIntersectionTarget_Player(false));
  target->SetObject(obj);
  target->SetCircle(circle);
  obj->AddIntersectionRelativeTarget(target);

  circle.SetR(hitRadius + grazeRadius);

  target.reset(new StgIntersectionTarget_Player(true));
  target->SetObject(obj);
  target->SetCircle(circle);
  obj->AddIntersectionRelativeTarget(target);
}

int32_t Stg_CreatePlayerShotA1(
  const float x, const float y, const double speed, const double angle, const double damage, const double life,
  const int32_t idShot
) {
  StgStageController *stage = currentStage();
  if (!stage || !stage->GetPlayerObject()) return -1;

  StgShotManager *shotManager = stage->GetShotManager();
  if (shotManager->GetShotCountAll() >= StgShotManager::SHOT_MAX) return -1;

  Rc<StgNormalShotObject> obj(new StgNormalShotObject(stage));
  const int id = stage->GetMainObjectManager()->AddObject(obj);
  if (id < 0) return -1;

  shotManager->AddShot(obj);

  obj->SetOwnerType(StgShotObject::OWNER_PLAYER);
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
StgShotPatternGeneratorObject *getPatternShot(const int32_t handle) {
  StgStageController *stage = currentStage();
  if (!stage) return nullptr;
  return dynamic_cast<StgShotPatternGeneratorObject *>(stage->GetMainObjectManager()->GetObjectPointer(handle));
}

StgShotPatternTransform makeTransform(const int32_t type, const double *params, const int32_t count) {
  StgShotPatternTransform transform;
  transform.act = static_cast<uint8_t>(type);
  for (int32_t i = 0; params && i < count && i < 8; ++i) transform.param[i] = params[i];
  return transform;
}
} // namespace

int32_t Stg_PatternShot_Create(const int32_t ownerType) {
  StgStageController *stage = currentStage();
  if (!stage) return -1;

  Rc<StgShotPatternGeneratorObject> obj(new StgShotPatternGeneratorObject(stage));
  obj->SetTypeOwner(ownerType);
  return stage->GetMainObjectManager()->AddObject(obj);
}

int32_t Stg_PatternShot_Clone(const int32_t handle) {
  StgStageController *stage = currentStage();
  StgShotPatternGeneratorObject *src = getPatternShot(handle);
  if (!stage || !src) return -1;

  Rc<StgShotPatternGeneratorObject> obj(new StgShotPatternGeneratorObject(stage));
  obj->Clone(src);
  return stage->GetMainObjectManager()->AddObject(obj);
}

void Stg_PatternShot_SetParent(const int32_t handle, const int32_t parentHandle) {
  StgStageController *stage = currentStage();
  StgShotPatternGeneratorObject *obj = getPatternShot(handle);
  if (!stage || !obj) return;

  if (auto parent = std::dynamic_pointer_cast<StgMoveObject>(stage->GetMainObjectManager()->GetObject(parentHandle))) {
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
    const float rad = Math::DegreeToRadian(angle);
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
    StgShotPatternTransform transform = makeTransform(type, params, count);
    obj->AddTransformation(transform);
  }
}

void Stg_PatternShot_SetTransform(
  const int32_t handle, const int32_t slot, const int32_t type, const double *params, const int32_t count
) {
  if (auto *obj = getPatternShot(handle)) {
    StgShotPatternTransform transform = makeTransform(type, params, count);
    obj->SetTransformation(static_cast<size_t>(std::max(0, slot)), transform);
  }
}

int32_t Stg_PatternShot_Fire(const int32_t handle, int32_t *idsOut, const int32_t capacity) {
  StgStageController *stage = currentStage();
  auto *obj = getPatternShot(handle);
  if (!stage || !obj) return 0;

  Vec<int> ids;
  obj->FireSet(nullptr, stage, &ids);

  const auto fired = static_cast<int32_t>(ids.size());
  for (int32_t i = 0; idsOut && i < capacity && i < fired; ++i) idsOut[i] = ids[static_cast<size_t>(i)];
  return fired;
}

namespace {
Rc<StgStageInformation> stageInfo() {
  StgStageController *stage = currentStage();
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

int32_t Stg_DrainEvents(StgEvent *buffer, const int32_t capacity) {
  StgStageController *stage = currentStage();
  if (!stage || !buffer || capacity <= 0) return 0;
  return static_cast<int32_t>(stage->GetEvents().drain(buffer, static_cast<size_t>(capacity)));
}

//****************************************************************************
// More of the ph3sx API (lasers, shot data, enemy hit areas, frame timing)
//****************************************************************************
namespace {
StgStraightLaserObject *getStraightLaser(const int32_t handle) {
  return dynamic_cast<StgStraightLaserObject *>(getStgObject(handle));
}

D3DTEXTUREFILTERTYPE toFilter(const int32_t value) { return static_cast<D3DTEXTUREFILTERTYPE>(std::clamp(value, 0, 3)); }

StgShotData *getShotData(const int32_t shotDataId, const int32_t player) {
  StgStageController *stage = currentStage();
  if (!stage) return nullptr;
  StgShotManager *shots = stage->GetShotManager();
  StgShotDataList *list = player != 0 ? shots->GetPlayerShotDataList() : shots->GetEnemyShotDataList();
  return list ? list->GetData(shotDataId) : nullptr;
}

// The circles among an enemy's hit areas of this frame, as x, y, radius triples
int32_t copyCircles(const Vec<std::weak_ptr<StgIntersectionTarget>> &targets, float *out, const int32_t max) {
  if (!out || max <= 0) return 0;
  int32_t count = 0;
  for (const auto &weak : targets) {
    if (count >= max) break;
    const Rc<StgIntersectionTarget> target = weak.lock();
    if (!target || target->GetShape() != StgIntersectionTarget::Shape::SHAPE_CIRCLE) continue;
    const DxCircle &circle = static_cast<StgIntersectionTarget_Circle *>(target.get())->GetCircle();
    out[count * 3] = circle.GetX();
    out[count * 3 + 1] = circle.GetY();
    out[count * 3 + 2] = circle.GetR();
    ++count;
  }
  return count;
}
} // namespace

void Stg_Laser_SetItemDistance(const int32_t handle, const float distance) {
  if (auto *laser = dynamic_cast<StgLaserObject *>(getStgObject(handle))) laser->SetItemDistance(distance);
}

void Stg_StLaser_SetEndEnable(const int32_t handle, const int32_t enable) {
  if (StgStraightLaserObject *laser = getStraightLaser(handle)) laser->SetEndEnable(enable != 0);
}

void Stg_StLaser_SetEndGraphic(const int32_t handle, const int32_t shotDataId) {
  if (StgStraightLaserObject *laser = getStraightLaser(handle)) laser->SetEndGraphic(shotDataId);
}

void Stg_StLaser_SetDelayScale(const int32_t handle, const float sourceScale, const float endScale) {
  if (StgStraightLaserObject *laser = getStraightLaser(handle)) laser->SetSourceEndScale(vec2{sourceScale, endScale});
}

void Stg_StLaser_SetPermitExpand(const int32_t handle, const int32_t enable) {
  if (StgStraightLaserObject *laser = getStraightLaser(handle)) laser->SetLaserExpand(enable != 0);
}

int32_t Stg_StLaser_GetPermitExpand(const int32_t handle) {
  StgStraightLaserObject *laser = getStraightLaser(handle);
  return laser && laser->GetLaserExpand() ? 1 : 0;
}

double Stg_StLaser_GetAngle(const int32_t handle) {
  StgStraightLaserObject *laser = getStraightLaser(handle);
  return laser ? Math::RadianToDegree(laser->GetLaserAngle()) : 0.0;
}

void Stg_SetShotDeleteEventEnable(const int32_t kind, const int32_t enable) {
  StgStageController *stage = currentStage();
  if (!stage || kind < 0 || kind >= static_cast<int32_t>(StgShotManager::TypeDelete::_Max)) return;
  stage->GetShotManager()->SetDeleteEventEnable(static_cast<StgShotManager::TypeDelete>(kind), enable != 0);
}

void Stg_SetShotTextureFilter(const int32_t minFilter, const int32_t magFilter) {
  if (StgStageController *stage = currentStage()) stage->GetShotManager()->SetTextureFilter(toFilter(minFilter), toFilter(magFilter));
}

void Stg_SetItemTextureFilter(const int32_t minFilter, const int32_t magFilter) {
  if (StgStageController *stage = currentStage()) stage->GetItemManager()->SetTextureFilter(toFilter(minFilter), toFilter(magFilter));
}

int32_t Stg_GetShotDataInfo(const int32_t shotDataId, const int32_t player, double *out) {
  StgShotData *data = getShotData(shotDataId, player);
  if (!data || !out) return 0;
  const StgShotDataFrame *frame = data->GetFrameCount() > 0 ? data->GetFrame(0) : nullptr;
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
  StgShotData *data = getShotData(shotDataId, player);
  if (!data || !out || max <= 0) return 0;
  int32_t count = 0;
  for (const DxCircle &circle : data->GetIntersectionCircleList()) {
    if (count >= max) break;
    out[count * 3] = circle.GetX();
    out[count * 3 + 1] = circle.GetY();
    out[count * 3 + 2] = circle.GetR();
    ++count;
  }
  return count;
}

int32_t Stg_Enemy_GetCirclesToShot(const int32_t handle, float *out, const int32_t max) {
  StgEnemyObject *enemy = getStgEnemy(handle);
  return enemy ? copyCircles(*enemy->GetIntersectionListShot(), out, max) : 0;
}

int32_t Stg_Enemy_GetCirclesToPlayer(const int32_t handle, float *out, const int32_t max) {
  StgEnemyObject *enemy = getStgEnemy(handle);
  return enemy ? copyCircles(*enemy->GetIntersectionListPlayer(), out, max) : 0;
}

int32_t Stg_Enemy_GetHitPositions(
  const int32_t handle, const float x, const float y, const int32_t sorted, float *out, const int32_t max
) {
  StgStageController *stage = currentStage();
  if (!stage || !out || max <= 0) return 0;

  Vec<std::pair<int64_t, ivec2>> found;
  for (StgIntersectionTargetPoint &point : *stage->GetIntersectionManager()->GetAllEnemyTargetPoint()) {
    const Rc<StgEnemyObject> obj = point.GetObjectRef().lock();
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
  StgEnemyObject *enemy = getStgEnemy(handle);
  return enemy ? enemy->GetShotDamageRate() : 0.0;
}

double Stg_Enemy_GetDamageRateSpell(const int32_t handle) {
  StgEnemyObject *enemy = getStgEnemy(handle);
  return enemy ? enemy->GetSpellDamageRate() : 0.0;
}

int32_t Stg_Enemy_GetShotHitCount(const int32_t handle) {
  StgEnemyObject *enemy = getStgEnemy(handle);
  return enemy ? static_cast<int32_t>(enemy->GetIntersectedPlayerShotCount()) : 0;
}

void Stg_Item_SetImageId(const int32_t handle, const int32_t imageId) {
  if (auto *item = dynamic_cast<StgItemObject_User *>(getStgItem(handle))) item->SetImageID(imageId);
}

int32_t Stg_Item_GetImageId(const int32_t handle) {
  StgItemObject *item = getStgItem(handle);
  if (!item) return 0;
  if (const auto *user = dynamic_cast<StgItemObject_User *>(item)) return user->GetImageID();
  return static_cast<int32_t>(item->itemType);
}

void Stg_Item_SetMoveType(const int32_t handle, const int32_t moveType) {
  using MoveType = StgMovePattern_Item::ItemMoveType;
  if (moveType < 0 || moveType > static_cast<int32_t>(MoveType::ScoreText)) return;
  if (StgItemObject *item = getStgItem(handle)) item->SetMoveType(static_cast<MoveType>(moveType));
}

int32_t Stg_Item_GetMoveType(const int32_t handle) {
  StgItemObject *item = getStgItem(handle);
  return item ? static_cast<int32_t>(item->GetMoveType()) : 0;
}

void Stg_Item_SetAutoCollectFlags(const int32_t handle, const int32_t flags) {
  if (StgItemObject *item = getStgItem(handle)) item->moveToPlayerFlags = flags & StgItemObject::MoveToPlayerFlag_All;
}

void Stg_Item_SetIntersectionRadius(const int32_t handle, const int32_t radius) {
  // kept squared, as the pickup test compares squared distances
  const auto r = static_cast<uint32_t>(std::max(radius, 0));
  if (StgItemObject *item = getStgItem(handle)) item->itemIntersectRadius = r * r;
}

void Stg_Item_SetIntersectionEnable(const int32_t handle, const int32_t enable) {
  if (StgItemObject *item = getStgItem(handle)) item->isIntersectEnable = enable != 0;
}

int32_t Stg_Item_GetIntersectionEnable(const int32_t handle) {
  StgItemObject *item = getStgItem(handle);
  return item && item->isIntersectEnable ? 1 : 0;
}

void Stg_Item_SetMoveToPlayer(const int32_t handle, const int32_t enable) {
  StgItemObject *item = getStgItem(handle);
  if (!item || item->isMovingToPlayer == (enable != 0)) return;
  item->isMovingToPlayer = enable != 0;
  if (item->isMovingToPlayer) {
    item->NotifyItemCollectEvent(StgItemObject::CollectType::Single, 0);
  } else {
    item->NotifyItemCancelEvent(StgItemObject::CancelType::Single);
  }
}

int32_t Stg_Item_IsMoveToPlayer(const int32_t handle) {
  StgItemObject *item = getStgItem(handle);
  return item && item->isMovingToPlayer ? 1 : 0;
}

void Stg_Item_Collect(const int32_t handle) {
  StgItemObject *item = getStgItem(handle);
  if (item && !item->IsDeleted()) item->Intersect(nullptr, nullptr);
}

void Stg_Item_SetAutoDelete(const int32_t handle, const int32_t enable) {
  if (StgItemObject *item = getStgItem(handle)) item->canAutoDelete = enable != 0;
}

void Stg_Item_SetDefaultCollectMovement(const int32_t handle, const int32_t enable) {
  if (StgItemObject *item = getStgItem(handle)) item->isDefaultCollectionMove = enable != 0;
}

void Stg_Item_SetPositionRounding(const int32_t handle, const int32_t enable) {
  if (StgItemObject *item = getStgItem(handle)) item->isRoundingPosition = enable != 0;
}

namespace {
// The stage object `handle` if it can be drawn with a shader of its own. The built-in items cannot: they are drawn together through
// the item manager's one sprite list.
DxScriptRenderObject *shadableStgObject(const int32_t handle) {
  DxScriptRenderObject *obj = getStgObject(handle);
  const auto *item = dynamic_cast<StgItemObject *>(obj);
  if (item && !dynamic_cast<const StgItemObject_User *>(item)) return nullptr;
  return obj;
}
} // namespace

int32_t Stg_Object_SetShader(const int32_t handle, const char *pathUtf8) {
  DxScriptRenderObject *obj = shadableStgObject(handle);
  if (!obj) return 0;
  const Rc<Program> shader = objectShader(pathUtf8);
  if (!shader) return 0;
  obj->SetShader(shader);
  return 1;
}

int32_t Stg_Object_SetMaterial(const int32_t handle, const int32_t material) {
  DxScriptRenderObject *obj = shadableStgObject(handle);
  Rc<Program> program = scriptMaterial(material);
  if (!obj || !program) return 0;
  obj->SetShader(MOVE(program));
  return 1;
}

void Stg_Object_ResetShader(const int32_t handle) {
  if (DxScriptRenderObject *obj = getStgObject(handle)) obj->SetShader(nullptr);
}

double Stg_GetLastFrameUpdateMs() { return engine().fps().lastUpdateMs(); }

double Stg_GetLastFrameRenderMs() { return engine().fps().lastRenderMs(); }
