#include "danmakufu/interop/StageInterop.hpp"

#include "danmakufu/core/Log.hpp"
#include "danmakufu/core/Math.hpp"
#include "danmakufu/Engine.hpp"
#include "danmakufu/geometry/Shapes.hpp"
#include "danmakufu/graphics/Graphics.hpp"
#include "danmakufu/graphics/RenderObject.hpp"
#include "danmakufu/script/PrimitiveObjects.hpp"
#include "danmakufu/interop/StageSupport.hpp"
#include "danmakufu/scripting/ScriptWorld.hpp"
#include "danmakufu/stage/Enemy.hpp"
#include "danmakufu/stage/Events.hpp"
#include "danmakufu/stage/Intersection.hpp"
#include "danmakufu/stage/item/ItemObject.hpp"
#include "danmakufu/stage/Player.hpp"
#include "danmakufu/stage/shot/Laser.hpp"
#include "danmakufu/stage/shot/NormalShot.hpp"
#include "danmakufu/stage/shot/ShotObject.hpp"
#include "danmakufu/stage/StageController.hpp"

using namespace danmakufu;
using namespace danmakufu::interop;
using namespace danmakufu::stage;

namespace {
script::SpriteObject2D *getStgSprite2D(const int32_t handle) {
  return dynamic_cast<script::SpriteObject2D *>(getStgObject(handle));
}

PlayerObject *getStgPlayer(const int32_t handle) { return dynamic_cast<PlayerObject *>(getStgObject(handle)); }

EnemyObject *getStgEnemy(const int32_t handle) { return dynamic_cast<EnemyObject *>(getStgObject(handle)); }
} // namespace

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

void Stg_SetPaused(const int32_t paused) { engine().scriptWorld().harness().setPaused(paused != 0); }

int32_t Stg_GetStageFrame() {
  StageController *stage = currentStage();
  return stage ? static_cast<int32_t>(stage->GetStageInformation()->GetCurrentFrame()) : 0;
}

int32_t Stg_GetPaused() { return engine().scriptWorld().harness().isPaused() ? 1 : 0; }

void Stg_Player_SetClip(const int32_t handle, const int32_t left, const int32_t top, const int32_t right, const int32_t bottom) {
  if (PlayerObject *player = getStgPlayer(handle)) player->SetClip(irect::fromLTRB(left, top, right, bottom));
}

void Stg_Player_SetRebirthLossFrame(const int32_t handle, const int32_t frame) {
  if (PlayerObject *player = getStgPlayer(handle)) player->SetRebirthLossFrame(frame);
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

void Stg_SetEnemyAutoDeleteClip(const int32_t left, const int32_t top, const int32_t right, const int32_t bottom) {
  if (StageController *stage = currentStage()) {
    stage->GetEnemyManager()->SetEnemyDeleteClip(irect::fromLTRB(-left, -top, right, bottom));
  }
}

int32_t Stg_GetAllEnemyId(int32_t *out, const int32_t max) {
  StageController *stage = currentStage();
  if (!stage || !out || max <= 0) return 0;
  Vec<int> ids;
  for (const Rc<EnemyObject> &enemy : stage->GetEnemyManager()->GetEnemyList()) {
    if (!enemy->IsDeleted()) ids.push_back(enemy->GetObjectID());
  }
  return copyIds(ids, out, max);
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

void Stg_ResetStage() { engine().scriptWorld().resetStage(); }

void Stg_SetStgFrame(const int32_t left, const int32_t top, const int32_t right, const int32_t bottom) {
  StageController *stage = currentStage();
  if (stage) stage->GetStageInformation()->SetStgFrameRect(irect::fromLTRB(left, top, right, bottom));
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
