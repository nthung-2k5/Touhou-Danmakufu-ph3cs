
#include "danmakufu/script/ColorMath.hpp"
#include "danmakufu/configuration/DnhConfiguration.hpp"
#include "danmakufu/core/Exception.hpp"
#include "danmakufu/core/Log.hpp"
#include "danmakufu/stage/Enemy.hpp"
#include "danmakufu/stage/shot/ShotObject.hpp"
#include "danmakufu/stage/StageController.hpp"

using namespace danmakufu;
using namespace danmakufu::stage;

//*******************************************************************
// EnemyManager
//*******************************************************************
EnemyManager::EnemyManager(StageController *stageController) {
  bLoadThreadCancel_ = false;
  countLoad_ = 0;

  stageController_ = stageController;

  rcDeleteClip_ = irect::fromLTRB(-64, -64, 64, 64);
}

EnemyManager::~EnemyManager() {
  for (Rc<EnemyObject> &obj : listEnemy_) {
    if (obj) obj->ClearEnemyObject();
  }
}

void EnemyManager::Work() {
  for (auto itr = listEnemy_.begin(); itr != listEnemy_.end();) {
    Rc<EnemyObject> &obj = (*itr);
    if (obj->IsDeleted()) {
      obj->ClearEnemyObject();
      itr = listEnemy_.erase(itr);
    } else
      ++itr;
  }
}

void EnemyManager::RegistIntersectionTarget() {
  for (Rc<EnemyObject> &obj : listEnemy_) {
    if (!obj->IsDeleted()) {
      obj->ClearIntersectedIdList();
      obj->RegistIntersectionTarget();
    }
  }
}

//*******************************************************************
// EnemyObject
//*******************************************************************
EnemyObject::EnemyObject(StageController *stageController) : MoveObject(stageController) {
  typeObject_ = TypeObject::Enemy;

  SetRenderLayer(RenderLayer::World);
  SetRenderSubLayer(40);

  script::SpriteObject2D::SetAlpha(0); // the placeholder sprite, until a texture comes

  life_ = 0;
  lifePrev_ = 0;
  rateDamageShot_ = 1;
  rateDamageSpell_ = 1;

  maximumDamage_ = 256 * 256 * 256;
  damageAccumFrame_ = 0;

  intersectedPlayerShotCount_ = 0U;

  bAutoDelete_ = false;
  frameAutoDelete_ = INT_MAX;

  bEnableGetIntersectionPositionFetch_ = true;
}

EnemyObject::~EnemyObject() {}

void EnemyObject::Clone(script::ObjectBase *_src) {
  script::SpriteObject2D::Clone(_src);

  auto src = (EnemyObject *)_src;
  MoveObject::Copy((MoveObject *)src);
  IntersectionObject::Copy((IntersectionObject *)src);

  life_ = src->life_;
  lifePrev_ = src->lifePrev_;
  lifeDelta_ = src->lifeDelta_;

  rateDamageShot_ = src->rateDamageShot_;
  rateDamageSpell_ = src->rateDamageSpell_;
  maximumDamage_ = src->maximumDamage_;
  damageAccumFrame_ = src->damageAccumFrame_;
  intersectedPlayerShotCount_ = src->intersectedPlayerShotCount_;

  bAutoDelete_ = src->bAutoDelete_;
  frameAutoDelete_ = src->frameAutoDelete_;

  bEnableGetIntersectionPositionFetch_ = src->bEnableGetIntersectionPositionFetch_;
  ptrIntersectionToShot_ = src->ptrIntersectionToShot_;
  ptrIntersectionToPlayer_ = src->ptrIntersectionToPlayer_;
  mapShotDamageRate_ = src->mapShotDamageRate_;
}

void EnemyObject::Work() {
  ClearIntersected();
  intersectedPlayerShotCount_ = 0U;

  ptrIntersectionToShot_.clear();
  ptrIntersectionToPlayer_.clear();

  lifeDelta_ = lifePrev_ - life_;
  lifePrev_ = life_;
  damageAccumFrame_ = 0;

  _Move();

  _DeleteInAutoClip();
  _DeleteInAutoDeleteFrame();
}

void EnemyObject::_DeleteInAutoClip() {
  if (!bAutoDelete_ || IsDeleted()) return;

  irect *const rcStgFrame = stageController_->GetStageInformation()->GetStgFrameRect();
  irect *const rcClipBase = stageController_->GetEnemyManager()->GetEnemyDeleteClip();
  irect rcDeleteClip = script::ColorMath::ComputeAutoDeleteClip(*rcStgFrame, *rcClipBase);

  if (!rcDeleteClip.contains(ivec2{static_cast<int>(position[0]), static_cast<int>(position[1])})) {
    stageController_->GetMainObjectManager()->DeleteObject(this);
  }
}

void EnemyObject::_DeleteInAutoDeleteFrame() {
  if (IsDeleted()) return;

  if (frameAutoDelete_ <= 0)
    stageController_->GetMainObjectManager()->DeleteObject(this);
  else
    --frameAutoDelete_;
}

void EnemyObject::_Move() {
  MoveObject::_Move();
  SetX(static_cast<float>(position[0]));
  SetY(static_cast<float>(position[1]));
}

void EnemyObject::_AddRelativeIntersection() {
  IntersectionManager *intersectionManager = stageController_->GetIntersectionManager();

  UpdateIntersectionRelativeTarget(static_cast<float>(position[0]), static_cast<float>(position[1]), 0);
  RegistIntersectionRelativeTarget(intersectionManager);
}

void EnemyObject::Activate() {}

void EnemyObject::Intersect(IntersectionTarget *ownTarget, IntersectionTarget *otherTarget) {
  double damage = 0;
  if (auto ptrObj = otherTarget->GetObject().lock()) {
    if (otherTarget->GetTargetType() == IntersectionTarget::TYPE_PLAYER_SHOT) {
      if (ShotObject *shot = dynamic_cast<ShotObject *>(ptrObj.get())) {
        if (auto self = std::dynamic_pointer_cast<EnemyObject>(ownTarget->GetObject().lock())) {
          // Register intersection only if the enemy is off hit cooldown
          if (!shot->CheckEnemyHitCooldownExists(self)) {
            damage = shot->GetDamage() * (shot->IsSpellFactor() ? rateDamageSpell_ : rateDamageShot_) *
                     GetShotDamageRateByShotDataID(shot->GetShotDataID());
            if (shot->ConsumeStaleHit()) damage *= 2; // the shot's last life: ph3 lets it hurt once more (see ConsumeStaleHit)
            ++intersectedPlayerShotCount_;

            uint32_t frame = shot->GetEnemyIntersectionInvalidFrame();
            if (frame > 0) shot->AddEnemyHitCooldown(self, frame);
          }
        }
      }
    } else if (otherTarget->GetTargetType() == IntersectionTarget::TYPE_PLAYER_SPELL) {
      if (PlayerSpellObject *spell = dynamic_cast<PlayerSpellObject *>(ptrObj.get()))
        damage = spell->GetDamage() * rateDamageSpell_;
    }
  }
  AddLife2(-damage);
}

void EnemyObject::RegistIntersectionTarget() { _AddRelativeIntersection(); }

Rc<EnemyObject> EnemyObject::GetOwnObject() {
  return std::dynamic_pointer_cast<EnemyObject>(stageController_->GetMainRenderObject(idObject_));
}

void EnemyObject::AddLife(double inc) { life_ = std::max(life_ + inc, 0.0); }

void EnemyObject::AddLife2(double inc) {
  if (damageAccumFrame_ - inc > maximumDamage_) inc = -(maximumDamage_ - damageAccumFrame_);
  damageAccumFrame_ -= inc;
  AddLife(inc);
}

void EnemyObject::AddReferenceToShotIntersection(Rc<IntersectionTarget> target) {
  ptrIntersectionToShot_.push_back(target);
}

void EnemyObject::AddReferenceToPlayerIntersection(Rc<IntersectionTarget> target) {
  ptrIntersectionToPlayer_.push_back(target);
}

//*******************************************************************
// EnemyBossObject
//*******************************************************************
EnemyBossObject::EnemyBossObject(StageController *stageController) : EnemyObject(stageController) {
  typeObject_ = TypeObject::EnemyBoss;
}

void EnemyBossObject::Clone(script::ObjectBase *_src) {
  EnemyObject::Clone(_src);

  auto src = (EnemyBossObject *)_src;

  throw Exception("Object cannot be cloned: ObjEnemyBoss");
}
