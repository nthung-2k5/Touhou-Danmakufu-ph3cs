#include <numbers>
#include "Input/Input.hpp"
#include "StgPlayer.hpp"
#include "StgStageController.hpp"

#include "Core/Exception.hpp"
#include "Engine.hpp"
#include "Scripting/ScriptHost.hpp"
#include "Scripting/ScriptWorld.hpp"

//*******************************************************************
// StgPlayerObject
//*******************************************************************
StgPlayerObject::StgPlayerObject(StgStageController *stageController) : StgMoveObject(stageController) {
  typeObject_ = TypeObject::Player;

  infoPlayer_.reset(new StgPlayerInformation());

  SetRenderLayer(RenderLayer::World);
  SetRenderSubLayer(30);
  speedFast_ = 4;
  speedSlow_ = 1.6;
  {
    irect *rcStgFrame = stageController_->GetStageInformation()->GetStgFrameRect();
    int stgWidth = rcStgFrame->right() - rcStgFrame->left();
    int stgHeight = rcStgFrame->bottom() - rcStgFrame->top();
    rcClip_ = irect::fromLTRB(0, 0, stgWidth, stgHeight);
  }

  state_ = STATE_NORMAL;
  frameStateDown_ = 120;
  frameRebirthMax_ = 15;
  infoPlayer_->frameRebirth_ = frameRebirthMax_;
  frameRebirthDiff_ = 0;

  infoPlayer_->life_ = 2;
  infoPlayer_->countBomb_ = 3;
  infoPlayer_->power_ = 1.0;

  itemCircle_ = 24;
  frameInvincibility_ = 0;
  bForbidShot_ = false;
  bForbidSpell_ = false;
  yAutoItemCollect_ = -256 * 256;

  enableGrazeInvincible_ = true;
  enableStateEnd_ = true;
  enableShootdownEvent_ = true;
  enableDeleteShotOnHit_ = true;

  rebirthX_ = REBIRTH_DEFAULT;
  rebirthY_ = REBIRTH_DEFAULT;

  hitObjectID_ = ID_INVALID;

  _InitializeRebirth();
}

StgPlayerObject::~StgPlayerObject() {}

void StgPlayerObject::Clone(DxScriptObjectBase *_src) {
  DxScriptSpriteObject2D::Clone(_src);

  auto src = (StgPlayerObject *)_src;
  StgMoveObject::Copy((StgMoveObject *)src);
  StgIntersectionObject::Copy((StgIntersectionObject *)src);

  throw Exception("Object cannot be cloned: ObjPlayer");
}

void StgPlayerObject::_InitializeRebirth() {
  irect *rcStgFrame = stageController_->GetStageInformation()->GetStgFrameRect();

  SetX(static_cast<float>((rebirthX_ == REBIRTH_DEFAULT) ? (rcStgFrame->right() - rcStgFrame->left()) / 2.0 : rebirthX_));
  SetY(static_cast<float>((rebirthY_ == REBIRTH_DEFAULT) ? rcStgFrame->bottom() - 48 : rebirthY_));
}

void StgPlayerObject::Continue(const double life) {
  infoPlayer_->life_ = life;
  if (state_ != STATE_END) return;
  bVisible_ = true;
  frameState_ = 0;
  _InitializeRebirth();
  state_ = STATE_NORMAL;
  _PushEvent(StgEventType::PlayerRebirth);
}

void StgPlayerObject::Work() {
  Input &input = Input::instance();

  // Refresh player intersection: what touched it is this frame's only, as for enemies and shots
  ClearIntersected();
  ClearIntersectedIdList();

  switch (state_) {
  case STATE_NORMAL: {
    //_Move();
    if (input.getVirtualKeyState(VirtualKey::KEY_BOMB) == KeyState::KEY_PUSH) CallSpell();

    _AddIntersection();
    break;
  }
  case STATE_HIT:
    // Check deathbomb
    if (input.getVirtualKeyState(VirtualKey::KEY_BOMB) == KeyState::KEY_PUSH) CallSpell();

    frameState_--;
    if (frameState_ < 0) {
      const double cost = _Decide(PlayerDecision::Kind::Missing, 1);
      if (state_ != STATE_HIT) break;
      if (cost < 0) {
        // Saved by a script: back in play where it is, as after a deathbomb
        frameState_ = 0;
        state_ = STATE_NORMAL;
        break;
      }

      // Player is killed
      infoPlayer_->life_ -= cost;

      // Reset deathbomb frame
      infoPlayer_->frameRebirth_ = frameRebirthMax_;
      if (enableShootdownEvent_) _PushEvent(StgEventType::PlayerShootdown);

      if (infoPlayer_->life_ >= 0 || !enableStateEnd_) {
        bVisible_ = false;
        state_ = STATE_DOWN;
        frameState_ = frameStateDown_;
      } else {
        state_ = STATE_END;
      }

      // Also prevents STATE_END and STATE_DOWN
      if (!enableShootdownEvent_) {
        frameState_ = 0;
        bVisible_ = true;
        _InitializeRebirth();
        state_ = STATE_NORMAL;
      }
    }
    break;
  case STATE_DOWN:
    frameState_--;
    if (frameState_ <= 0) {
      bVisible_ = true;
      _InitializeRebirth();
      state_ = STATE_NORMAL;
      _PushEvent(StgEventType::PlayerRebirth);
    }
    break;
  case STATE_END:
    bVisible_ = false;
    break;
  }

  --frameInvincibility_;
  frameInvincibility_ = std::max(frameInvincibility_, 0);
  hitObjectID_ = ID_INVALID;
}

void StgPlayerObject::Move() {
  if (state_ == STATE_NORMAL && enableMovement) {
    ++frameMove_;
    _Move();
  } else {
    SetSpeed(0);
  }
}

void StgPlayerObject::_Move() {
  Input &input = Input::instance();
  KeyState keyLeft = input.getVirtualKeyState(VirtualKey::KEY_LEFT);
  KeyState keyRight = input.getVirtualKeyState(VirtualKey::KEY_RIGHT);
  KeyState keyUp = input.getVirtualKeyState(VirtualKey::KEY_UP);
  KeyState keyDown = input.getVirtualKeyState(VirtualKey::KEY_DOWN);
  KeyState keySlow = input.getVirtualKeyState(VirtualKey::KEY_SLOWMOVE);

  double sx = 0;
  double sy = 0;
  double speed = keySlow == KeyState::KEY_PUSH || keySlow == KeyState::KEY_HOLD ? speedSlow_ : speedFast_;

  bool bKeyLeft = keyLeft == KeyState::KEY_PUSH || keyLeft == KeyState::KEY_HOLD;
  bool bKeyRight = keyRight == KeyState::KEY_PUSH || keyRight == KeyState::KEY_HOLD;
  bool bKeyUp = keyUp == KeyState::KEY_PUSH || keyUp == KeyState::KEY_HOLD;
  bool bKeyDown = keyDown == KeyState::KEY_PUSH || keyDown == KeyState::KEY_HOLD;
  if (bKeyLeft && !bKeyRight) sx -= speed;
  if (!bKeyLeft && bKeyRight) sx += speed;
  if (bKeyUp && !bKeyDown) sy -= speed;
  if (!bKeyUp && bKeyDown) sy += speed;

  SetSpeed(speed);
  if (sx != 0 && sy != 0) {
    constexpr double diagFactor = 1.0 / std::numbers::sqrt2;
    sx *= diagFactor;
    sy *= diagFactor;
    if (sx > 0)
      SetDirectionAngle(sy > 0 ? Math::DegreeToRadian(45) : Math::DegreeToRadian(315));
    else
      SetDirectionAngle(sy > 0 ? Math::DegreeToRadian(135) : Math::DegreeToRadian(225));
  } else if (sx != 0 || sy != 0) {
    if (sx != 0)
      SetDirectionAngle(sx > 0 ? Math::DegreeToRadian(0) : Math::DegreeToRadian(180));
    else if (sy != 0)
      SetDirectionAngle(sy > 0 ? Math::DegreeToRadian(90) : Math::DegreeToRadian(270));
  } else {
    SetSpeed(0);
  }

  // Add and clip player position
  {
    double px = position[0] + sx;
    double py = position[1] + sy;
    SetX(static_cast<float>(std::clamp<double>(px, rcClip_.left(), rcClip_.right())));
    SetY(static_cast<float>(std::clamp<double>(py, rcClip_.top(), rcClip_.bottom())));
  }
}

void StgPlayerObject::_AddIntersection() {
  StgIntersectionManager *intersectionManager = stageController_->GetIntersectionManager();

  UpdateIntersectionRelativeTarget(static_cast<float>(position[0]), static_cast<float>(position[1]), 0);
  RegistIntersectionRelativeTarget(intersectionManager);
}

bool StgPlayerObject::_IsValidSpell() {
  bool res = true;
  res &= (state_ == STATE_NORMAL) || (state_ == STATE_HIT && frameState_ > 0); // Normal or deathbombing -> yes
  res &= (objSpell_ == nullptr) || (objSpell_->IsDeleted());                   // A spell is already active -> no
  return res;
}

bool StgPlayerObject::CallSpell() {
  if (!_IsValidSpell()) return false;
  if (!IsPermitSpell()) return false;

  // Asked before the stock is looked at: a script may make the bomb free
  const double cost = _Decide(PlayerDecision::Kind::Bombing, 1);
  if (cost < 0 || !_IsValidSpell() || !IsPermitSpell()) return false;

  auto objectManager = stageController_->GetMainObjectManager();

  // A bomb in stock is used up here; the managed player script performs it when it sees the PlayerSpell event.
  if (cost > 0 && GetSpell() < cost) return false;
  SetSpell(GetSpell() - cost);

  objSpell_.reset(new StgPlayerSpellManageObject(stageController_));
  objectManager->AddObject(objSpell_);

  // Restore state from deathbombing to normal
  if (state_ == STATE_HIT) {
    state_ = STATE_NORMAL;
    infoPlayer_->frameRebirth_ = std::max(infoPlayer_->frameRebirth_ - frameRebirthDiff_, 0);
  }

  _PushEvent(StgEventType::PlayerSpell);
  return true;
}

void StgPlayerObject::EndSpell() {
  if (!objSpell_) return;
  stageController_->GetMainObjectManager()->DeleteObject(objSpell_);
  objSpell_ = nullptr;
}

void StgPlayerObject::KillSelf(int hitObj) {
  const auto canBeHit = [this] { return state_ == STATE_NORMAL && frameInvincibility_ <= 0; };
  // (canBeHit again: a script that was asked may have made the player invincible)
  if (canBeHit() && _Decide(PlayerDecision::Kind::Hitting, 0, hitObj) >= 0 && canBeHit()) {
    state_ = STATE_HIT;
    frameState_ = infoPlayer_->frameRebirth_;

    _PushEvent(StgEventType::PlayerHit, ID_INVALID, 0, hitObj, stageController_->GetEventObjectType(hitObj));
  }
}

void StgPlayerObject::SendGrazeEvent() {
  if (listGrazedShot_.size() == 0U) return;

  stageController_->GetStageInformation()->AddGraze(listGrazedShot_.size());

  for (auto &wObj : listGrazedShot_) {
    // listGrazedShot_ only ever holds shots
    auto shot = wObj.lock();
    StgShotObject *objShot = dynamic_cast<StgShotObject *>(shot.get());
    if (objShot == nullptr || objShot->IsDeleted()) continue;

    stageController_->GetEvents().push(StgEvent{
      .type = StgEventType::Graze,
      .objectId = objShot->GetObjectID(),
      .x = static_cast<float>(objShot->position[0]),
      .y = static_cast<float>(objShot->position[1]),
    });
  }
  listGrazedShot_.clear();
}

double StgPlayerObject::_Decide(const PlayerDecision::Kind kind, const double cost, const int hitObj) {
  bool &deciding = deciding_[static_cast<size_t>(kind)];
  if (deciding) return PlayerDecision::CANCELLED;

  // What the scripts make here is the stage's, though this may run outside their tick
  const ScriptWorld::ScopedOwner stageScope(engine().scriptWorld(), ResourceScope::Stage);
  deciding = true;
  const double answer = engine().scriptHost().decidePlayer({
    .kind = kind,
    .hitObject = hitObj,
    .hitType = hitObj == ID_INVALID ? uint16_t{0} : stageController_->GetEventObjectType(hitObj),
    .cost = cost,
  });
  deciding = false;
  return answer;
}

void StgPlayerObject::_PushEvent(
  const StgEventType type, const int objectId, const int a, const int b, const uint16_t hitType
) {
  stageController_->GetEvents().push(StgEvent{
    .type = type,
    .hitType = hitType,
    .objectId = objectId,
    .a = a,
    .b = b,
    .x = static_cast<float>(position[0]),
    .y = static_cast<float>(position[1]),
  });
}

void StgPlayerObject::Intersect(StgIntersectionTarget *ownTarget, StgIntersectionTarget *otherTarget) {
  StgIntersectionTarget_Player *tPlayer = dynamic_cast<StgIntersectionTarget_Player *>(ownTarget);
  if (tPlayer == nullptr) return;

  auto wObj = otherTarget->GetObject();
  switch (otherTarget->GetTargetType()) {
  case StgIntersectionTarget::TYPE_ENEMY_SHOT: {
    auto objShot = dynamic_cast<StgShotObject *>(wObj.lock().get());
    if (!tPlayer->IsGraze()) {
      int hitID = objShot ? objShot->GetObjectID() : ID_INVALID;
      KillSelf(hitID);

      if (objShot) {
        if (enableDeleteShotOnHit_ && !objShot->IsSpellResist() && objShot->GetObjectType() == TypeObject::Shot)
          objShot->DeleteImmediate();
      }
    } else if (enableGrazeInvincible_ || frameInvincibility_ <= 0) {
      if (objShot != nullptr && objShot->IsValidGraze()) {
        objShot->NotifyGrazed();
        listGrazedShot_.push_back(wObj);
      }
    }
    break;
  }
  case StgIntersectionTarget::TYPE_ENEMY: {
    if (!tPlayer->IsGraze()) {
      if (auto objEnemy = dynamic_cast<StgEnemyObject *>(wObj.lock().get())) KillSelf(objEnemy->GetObjectID());
    }
    break;
  }
  default: // the player's own objects do not hurt it
    break;
  }
}

Rc<StgPlayerObject> StgPlayerObject::GetOwnObject() {
  return std::dynamic_pointer_cast<StgPlayerObject>(stageController_->GetMainRenderObject(idObject_));
}

bool StgPlayerObject::IsPermitShot() { return !bForbidShot_; }

bool StgPlayerObject::IsPermitSpell() {
  return !bForbidSpell_;
}

bool StgPlayerObject::IsWaitLastSpell() {
  bool res = IsPermitSpell() && state_ == STATE_HIT;
  return res;
}

//*******************************************************************
// StgPlayerSpellObject
//*******************************************************************
StgPlayerSpellObject::StgPlayerSpellObject(StgStageController *stageController) : StgObjectBase(stageController) {
  damage_ = 0;
  bEraseShot_ = true;
  life_ = 256 * 256 * 256;
}

void StgPlayerSpellObject::Clone(DxScriptObjectBase *_src) {
  DxScriptPrimitiveObject2D::Clone(_src);

  auto src = (StgPlayerSpellObject *)_src;
  StgIntersectionObject::Copy((StgIntersectionObject *)src);

  damage_ = src->damage_;
  bEraseShot_ = src->bEraseShot_;
  life_ = src->life_;
}

void StgPlayerSpellObject::Work() {
  if (IsDeleted()) return;
  // what touched the area is this frame's only, as for the player, enemies and shots
  ClearIntersected();
  ClearIntersectedIdList();
  if (life_ <= 0) {
    auto objectManager = stageController_->GetMainObjectManager();
    objectManager->DeleteObject(this);
  }
}

void StgPlayerSpellObject::Intersect(StgIntersectionTarget *ownTarget, StgIntersectionTarget *otherTarget) {
  double damage = 0;
  StgIntersectionTarget::Type otherType = otherTarget->GetTargetType();
  switch (otherType) {
  case StgIntersectionTarget::TYPE_ENEMY:
  case StgIntersectionTarget::TYPE_ENEMY_SHOT: {
    damage = 1;
    break;
  }
  default: // only enemies and their bullets wear a spell down
    break;
  }
  life_ -= damage;
  life_ = std::max(life_, 0.0);
}
