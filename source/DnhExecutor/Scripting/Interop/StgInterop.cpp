#include "StgInterop.hpp"
#include "../../Audio/Audio.hpp"
#include "../../Common/StgHarness.hpp"
#include "AudioInterop.hpp"
#include "DxScriptInterop.hpp"

#include "../../Graphics/Texture.hpp"
#include "Input/Input.hpp"
#include "../../Common/StgEnemy.hpp"
#include "../../Common/StgItem.hpp"
#include "../../Common/StgPlayer.hpp"
#include "../../Common/StgShot.hpp"

namespace {
DxScriptRenderObject *getStgObject(const int32_t handle) {
  StgStageController *stage = StgHarness::instance().stage();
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
  StgStageController *stage = StgHarness::instance().stage();
  if (!stage) return nullptr;

  return dynamic_cast<StgMoveObject *>(stage->GetMainObjectManager()->GetObjectPointer(handle));
}

StgEnemyObject *getStgEnemy(const int32_t handle) { return dynamic_cast<StgEnemyObject *>(getStgObject(handle)); }
} // namespace

int32_t Stg_LoadEnemyShotData(const char *pathUtf8) {
  StgStageController *stage = StgHarness::instance().stage();
  if (!stage || !pathUtf8) return 0;

  return stage->GetShotManager()->LoadEnemyShotData(pathUtf8) ? 1 : 0;
}

int32_t Stg_LoadPlayerShotData(const char *pathUtf8) {
  StgStageController *stage = StgHarness::instance().stage();
  if (!stage || !pathUtf8) return 0;

  return stage->GetShotManager()->LoadPlayerShotData(pathUtf8) ? 1 : 0;
}

int32_t Stg_CreateShotA1(
  const float x, const float y, const float speed, const float angle, const int32_t idShot, const int32_t delay,
  const int32_t ownerType
) {
  StgStageController *stage = StgHarness::instance().stage();
  if (!stage) return -1;

  StgShotManager *shotManager = stage->GetShotManager();
  if (shotManager->GetShotCountAll() >= StgShotManager::SHOT_MAX) return -1;

  Rc<StgNormalShotObject> obj(new StgNormalShotObject(stage));
  const int id = stage->GetMainObjectManager()->AddObject(obj);
  if (id < 0) return -1;

  shotManager->AddShot(obj);

  obj->SetX(x);
  obj->SetY(y);
  obj->SetSpeed(speed);
  obj->SetDirectionAngle(Math::DegreeToRadian(angle));
  obj->SetShotDataID(idShot);
  obj->SetDelay(delay);
  obj->SetOwnerType(ownerType);

  return id;
}

int32_t Stg_CreateShotA2(
  const float x, const float y, const float speed, const float angle, const float accel, const float maxSpeed,
  const float angularVelocity, const int32_t idShot, const int32_t delay, const int32_t ownerType
) {
  StgStageController *stage = StgHarness::instance().stage();
  if (!stage) return -1;

  StgShotManager *shotManager = stage->GetShotManager();
  if (shotManager->GetShotCountAll() >= StgShotManager::SHOT_MAX) return -1;

  Rc<StgNormalShotObject> obj(new StgNormalShotObject(stage));
  const int id = stage->GetMainObjectManager()->AddObject(obj);
  if (id < 0) return -1;

  shotManager->AddShot(obj);

  obj->SetX(x);
  obj->SetY(y);
  obj->SetSpeed(speed);
  obj->SetDirectionAngle(Math::DegreeToRadian(angle));
  obj->SetShotDataID(idShot);
  obj->SetDelay(delay);
  obj->SetOwnerType(ownerType);

  if (auto *pattern = dynamic_cast<StgMovePattern_Angle *>(obj->GetPattern())) {
    pattern->acceleration = accel;
    pattern->angularVelocity = Math::DegreeToRadian(angularVelocity);
    pattern->maxSpeed = maxSpeed;
  }

  return id;
}

int32_t Stg_CreateShotB1(
  const float x, const float y, const float speedX, const float speedY, const int32_t idShot, const int32_t delay,
  const int32_t ownerType
) {
  StgStageController *stage = StgHarness::instance().stage();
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
  StgStageController *stage = StgHarness::instance().stage();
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
  StgStageController *stage = StgHarness::instance().stage();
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
  obj->SetAutoDeleteFrame(deleteFrame);
  obj->SetShotDataID(idShot);
  obj->SetDelay(delay);
  obj->SetOwnerType(ownerType);

  return id;
}

int32_t Stg_CreateCurveLaserA1(
  const float x, const float y, const float speed, const float angle, const int32_t length, const int32_t width,
  const int32_t idShot, const int32_t delay, const int32_t ownerType
) {
  StgStageController *stage = StgHarness::instance().stage();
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
  StgStageController *stage = StgHarness::instance().stage();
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
  StgStageController *stage = StgHarness::instance().stage();
  return stage ? static_cast<int32_t>(stage->GetShotManager()->GetShotCountAll()) : 0;
}

void Stg_DeleteShotInCircle(
  const int32_t typeDelete, const int32_t typeTo, const int32_t ownerType, const float cx, const float cy,
  const float radius, const int32_t hasRadius
) {
  StgStageController *stage = StgHarness::instance().stage();
  if (!stage) return;

  std::optional<int> radiusArg;
  if (hasRadius) radiusArg = static_cast<int>(radius);

  stage->GetShotManager()->DeleteInCircle(
    typeDelete, typeTo, ownerType, static_cast<int>(cx), static_cast<int>(cy), radiusArg
  );
}

void Stg_Object_SetTexture(const int32_t handle, const char *pathUtf8) {
  DxScriptPrimitiveObject *obj = getStgPrimitive(handle);
  if (!obj || !pathUtf8) return;

  const Rc<Texture> texture = TextureManager::instance().createFromFile(pathUtf8, true);
  if (texture && texture->state() != AssetState::Error) obj->SetTexture(texture);
}

int32_t Stg_CreatePlayer() {
  StgStageController *stage = StgHarness::instance().stage();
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
  StgStageController *stage = StgHarness::instance().stage();
  return stage ? std::dynamic_pointer_cast<StgPlayerSpellObject>(stage->GetMainRenderObject(handle)) : nullptr;
}
} // namespace

int32_t Stg_Spell_Create() {
  StgStageController *stage = StgHarness::instance().stage();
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

void Stg_Spell_SetIntersectionCircle(const int32_t handle, const float x, const float y, const float radius) {
  StgStageController *stage = StgHarness::instance().stage();
  auto spell = getStgSpell(handle);
  if (!stage || !spell) return;

  Rc<StgIntersectionTarget_Circle> target(new StgIntersectionTarget_Circle());
  target->SetTargetType(StgIntersectionTarget::TYPE_PLAYER_SPELL);
  target->SetObject(spell);
  target->SetCircle(DxCircle(x, y, radius));
  stage->GetIntersectionManager()->AddTarget(target);
}

int32_t Stg_GetEnemyIntersectionPosition(const float x, const float y, float *out2) {
  StgStageController *stage = StgHarness::instance().stage();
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

void Stg_SetWorldShake(const float x, const float y) { Graphics::instance().worldShake(vec2{x, y}); }

void Stg_Player_SetInvincibilityFrame(const int32_t handle, const int32_t frame) {
  if (StgPlayerObject *player = getStgPlayer(handle)) player->SetInvincibilityFrame(frame);
}

int32_t Stg_Input_GetVirtualKeyState(const int32_t key) {
  return static_cast<int32_t>(Input::instance().getVirtualKeyState(static_cast<VirtualKey>(key)));
}

int32_t Stg_LoadItemData(const char *pathUtf8) {
  StgStageController *stage = StgHarness::instance().stage();
  if (!stage || !pathUtf8) return 0;

  return stage->GetItemManager()->LoadItemData(pathUtf8) ? 1 : 0;
}

int32_t Stg_CreateItemA1(const int32_t itemType, const float x, const float y, const int64_t score) {
  StgStageController *stage = StgHarness::instance().stage();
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

int32_t Stg_CreateItemU1(const int32_t imageId, const float x, const float y, const int64_t score) {
  StgStageController *stage = StgHarness::instance().stage();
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
  StgStageController *stage = StgHarness::instance().stage();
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

void Stg_Object_SetSpeed(const int32_t handle, const double speed) {
  if (StgMoveObject *obj = getStgMoveObject(handle)) obj->SetSpeed(speed);
}

void Stg_Object_SetDirectionAngle(const int32_t handle, const double angleDegrees) {
  if (StgMoveObject *obj = getStgMoveObject(handle)) obj->SetDirectionAngle(Math::DegreeToRadian(angleDegrees));
}

double Stg_Object_GetSpeed(const int32_t handle) {
  StgMoveObject *obj = getStgMoveObject(handle);
  return obj ? obj->GetSpeed() : 0.0;
}

int32_t Stg_CreateEnemy(const int32_t isBoss) {
  StgStageController *stage = StgHarness::instance().stage();
  if (!stage) return -1;

  Rc<StgEnemyObject> obj =
    isBoss ? Rc<StgEnemyObject>(new StgEnemyBossObject(stage)) : Rc<StgEnemyObject>(new StgEnemyObject(stage));
  const int id = stage->GetMainObjectManager()->AddObject(obj);
  if (id < 0) return -1;

  stage->GetEnemyManager()->AddEnemy(obj);

  return id;
}

void Stg_Enemy_AddIntersectionCircle(
  const int32_t handle, const float offsetX, const float offsetY, const float radius
) {
  StgEnemyObject *obj = getStgEnemy(handle);
  if (!obj) return;

  Rc<StgIntersectionTarget_Circle> target(new StgIntersectionTarget_Circle());
  target->SetTargetType(StgIntersectionTarget::TYPE_ENEMY);
  target->SetObject(obj->GetOwnObject());
  target->SetCircle(DxCircle(offsetX, offsetY, radius));
  obj->AddIntersectionRelativeTarget(target);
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
// Stage queries, movement patterns, enemy/player collision (plan M10)
//****************************************************************************
int32_t Stg_GetPlayerObjectID() {
  StgStageController *stage = StgHarness::instance().stage();
  return stage ? stage->GetMainObjectManager()->GetPlayerObjectID() : -1;
}

void Stg_GetStgFrame(int32_t *out4) {
  StgStageController *stage = StgHarness::instance().stage();
  if (!stage || !out4) return;

  const irect *rc = stage->GetStageInformation()->GetStgFrameRect();
  out4[0] = rc->left();
  out4[1] = rc->top();
  out4[2] = rc->right();
  out4[3] = rc->bottom();
}

uint32_t Stg_Rand_GetSeed() {
  StgStageController *stage = StgHarness::instance().stage();
  return stage ? stage->GetStageInformation()->GetRandProvider()->getSeed() : 0;
}

void Stg_Rand_SetSeed(const uint32_t seed) {
  if (StgStageController *stage = StgHarness::instance().stage()) {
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

void Stg_ResetStage() {
  ScriptObjectRegistry::instance().clear();
  Dnh_ClearSubLayerVisibility();
  Dnh_ResetCameraAndFog();
  AudioManager::instance().stopAll();
  SoundRegistry::instance().clear();
  StgHarness::instance().shutdown();
  StgHarness::instance().initialize();
}

void Stg_SetStgFrame(const int32_t left, const int32_t top, const int32_t right, const int32_t bottom) {
  StgStageController *stage = StgHarness::instance().stage();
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
  StgStageController *stage = StgHarness::instance().stage();
  if (!stage) return min;
  return stage->GetStageInformation()->GetRandProvider()->getReal(min, max);
}

int32_t Stg_RandInt(const int32_t min, const int32_t max) {
  StgStageController *stage = StgHarness::instance().stage();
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

namespace {
Rc<StgEnemyObject> getStgEnemyShared(const int32_t handle) {
  StgStageController *stage = StgHarness::instance().stage();
  if (!stage) return nullptr;
  return std::dynamic_pointer_cast<StgEnemyObject>(stage->GetMainObjectManager()->GetObject(handle));
}
} // namespace

void Stg_Enemy_SetIntersectionCircleToShot(const int32_t handle, const float x, const float y, const float radius) {
  StgStageController *stage = StgHarness::instance().stage();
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
  StgStageController *stage = StgHarness::instance().stage();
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
  StgStageController *stage = StgHarness::instance().stage();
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
  StgStageController *stage = StgHarness::instance().stage();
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
  StgStageController *stage = StgHarness::instance().stage();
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
  StgStageController *stage = StgHarness::instance().stage();
  if (!stage) return -1;

  Rc<StgShotPatternGeneratorObject> obj(new StgShotPatternGeneratorObject(stage));
  obj->SetTypeOwner(ownerType);
  return stage->GetMainObjectManager()->AddObject(obj);
}

int32_t Stg_PatternShot_Clone(const int32_t handle) {
  StgStageController *stage = StgHarness::instance().stage();
  StgShotPatternGeneratorObject *src = getPatternShot(handle);
  if (!stage || !src) return -1;

  Rc<StgShotPatternGeneratorObject> obj(new StgShotPatternGeneratorObject(stage));
  obj->Clone(src);
  return stage->GetMainObjectManager()->AddObject(obj);
}

void Stg_PatternShot_SetParent(const int32_t handle, const int32_t parentHandle) {
  StgStageController *stage = StgHarness::instance().stage();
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
  StgStageController *stage = StgHarness::instance().stage();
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
  StgStageController *stage = StgHarness::instance().stage();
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
  StgStageController *stage = StgHarness::instance().stage();
  if (!stage || !buffer || capacity <= 0) return 0;
  return static_cast<int32_t>(stage->GetEvents().drain(buffer, static_cast<size_t>(capacity)));
}
