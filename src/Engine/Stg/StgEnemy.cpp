
#include "Objects/ColorMath.hpp"
#include "Configuration/DnhConfiguration.hpp"
#include "Core/Exception.hpp"
#include "Core/Log.hpp"
#include "Stg/StgEnemy.hpp"
#include "Stg/StgStageController.hpp"

//*******************************************************************
// StgEnemyManager
//*******************************************************************
StgEnemyManager::StgEnemyManager(StgStageController *stageController) {
  bLoadThreadCancel_ = false;
  countLoad_ = 0;

  stageController_ = stageController;

  rcDeleteClip_ = irect::fromLTRB(-64, -64, 64, 64);
}

StgEnemyManager::~StgEnemyManager() {
  for (Rc<StgEnemyObject> &obj : listEnemy_) {
    if (obj) obj->ClearEnemyObject();
  }
}

void StgEnemyManager::Work() {
  for (auto itr = listEnemy_.begin(); itr != listEnemy_.end();) {
    Rc<StgEnemyObject> &obj = (*itr);
    if (obj->IsDeleted()) {
      obj->ClearEnemyObject();
      itr = listEnemy_.erase(itr);
    } else
      ++itr;
  }
}

void StgEnemyManager::RegistIntersectionTarget() {
  for (Rc<StgEnemyObject> &obj : listEnemy_) {
    if (!obj->IsDeleted()) {
      obj->ClearIntersectedIdList();
      obj->RegistIntersectionTarget();
    }
  }
}

//*******************************************************************
// StgEnemyObject
//*******************************************************************
StgEnemyObject::StgEnemyObject(StgStageController *stageController) : StgMoveObject(stageController) {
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

StgEnemyObject::~StgEnemyObject() {}

void StgEnemyObject::Clone(script::ObjectBase *_src) {
  script::SpriteObject2D::Clone(_src);

  auto src = (StgEnemyObject *)_src;
  StgMoveObject::Copy((StgMoveObject *)src);
  StgIntersectionObject::Copy((StgIntersectionObject *)src);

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

void StgEnemyObject::Work() {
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

void StgEnemyObject::_DeleteInAutoClip() {
  if (!bAutoDelete_ || IsDeleted()) return;

  irect *const rcStgFrame = stageController_->GetStageInformation()->GetStgFrameRect();
  irect *const rcClipBase = stageController_->GetEnemyManager()->GetEnemyDeleteClip();
  irect rcDeleteClip = script::ColorMath::ComputeAutoDeleteClip(*rcStgFrame, *rcClipBase);

  if (!rcDeleteClip.contains(ivec2{static_cast<int>(position[0]), static_cast<int>(position[1])})) {
    stageController_->GetMainObjectManager()->DeleteObject(this);
  }
}

void StgEnemyObject::_DeleteInAutoDeleteFrame() {
  if (IsDeleted()) return;

  if (frameAutoDelete_ <= 0)
    stageController_->GetMainObjectManager()->DeleteObject(this);
  else
    --frameAutoDelete_;
}

void StgEnemyObject::_Move() {
  StgMoveObject::_Move();
  SetX(static_cast<float>(position[0]));
  SetY(static_cast<float>(position[1]));
}

void StgEnemyObject::_AddRelativeIntersection() {
  StgIntersectionManager *intersectionManager = stageController_->GetIntersectionManager();

  UpdateIntersectionRelativeTarget(static_cast<float>(position[0]), static_cast<float>(position[1]), 0);
  RegistIntersectionRelativeTarget(intersectionManager);
}

void StgEnemyObject::Activate() {}

void StgEnemyObject::Intersect(StgIntersectionTarget *ownTarget, StgIntersectionTarget *otherTarget) {
  double damage = 0;
  if (auto ptrObj = otherTarget->GetObject().lock()) {
    if (otherTarget->GetTargetType() == StgIntersectionTarget::TYPE_PLAYER_SHOT) {
      if (StgShotObject *shot = dynamic_cast<StgShotObject *>(ptrObj.get())) {
        if (auto self = std::dynamic_pointer_cast<StgEnemyObject>(ownTarget->GetObject().lock())) {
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
    } else if (otherTarget->GetTargetType() == StgIntersectionTarget::TYPE_PLAYER_SPELL) {
      if (StgPlayerSpellObject *spell = dynamic_cast<StgPlayerSpellObject *>(ptrObj.get()))
        damage = spell->GetDamage() * rateDamageSpell_;
    }
  }
  AddLife2(-damage);
}

void StgEnemyObject::RegistIntersectionTarget() { _AddRelativeIntersection(); }

Rc<StgEnemyObject> StgEnemyObject::GetOwnObject() {
  return std::dynamic_pointer_cast<StgEnemyObject>(stageController_->GetMainRenderObject(idObject_));
}

void StgEnemyObject::AddLife(double inc) { life_ = std::max(life_ + inc, 0.0); }

void StgEnemyObject::AddLife2(double inc) {
  if (damageAccumFrame_ - inc > maximumDamage_) inc = -(maximumDamage_ - damageAccumFrame_);
  damageAccumFrame_ -= inc;
  AddLife(inc);
}

void StgEnemyObject::AddReferenceToShotIntersection(Rc<StgIntersectionTarget> target) {
  ptrIntersectionToShot_.push_back(target);
}

void StgEnemyObject::AddReferenceToPlayerIntersection(Rc<StgIntersectionTarget> target) {
  ptrIntersectionToPlayer_.push_back(target);
}

//*******************************************************************
// StgEnemyBossObject
//*******************************************************************
StgEnemyBossObject::StgEnemyBossObject(StgStageController *stageController) : StgEnemyObject(stageController) {
  typeObject_ = TypeObject::EnemyBoss;
}

void StgEnemyBossObject::Clone(script::ObjectBase *_src) {
  StgEnemyObject::Clone(_src);

  auto src = (StgEnemyBossObject *)_src;

  throw Exception("Object cannot be cloned: ObjEnemyBoss");
}
