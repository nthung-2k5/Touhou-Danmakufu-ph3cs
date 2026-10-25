
#include "Input/Input.hpp"
#include "StgPlayer.hpp"
#include "StgSystem.hpp"

#include "Core/Exception.hpp"

//*******************************************************************
// StgPlayerObject
//*******************************************************************
StgPlayerObject::StgPlayerObject(StgStageController *stageController) : StgMoveObject(stageController) {
  typeObject_ = TypeObject::Player;

  // Was left uninitialized (a genuine pre-existing bug, found while adding StgHarness/plan M4,
  // which never calls SetScript()) - the old VM path always called SetScript() immediately after
  // construction (StgStageController::Initialize()), so this garbage value was never read there,
  // but CallSpell()/SendGrazeEvent() now guard against null too (see above) since a player can
  // legitimately have no script at all.
  script_ = nullptr;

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

  hitObjectID_ = DxScript::ID_INVALID;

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

  SetX((rebirthX_ == REBIRTH_DEFAULT) ? (rcStgFrame->right() - rcStgFrame->left()) / 2.0 : rebirthX_);
  SetY((rebirthY_ == REBIRTH_DEFAULT) ? rcStgFrame->bottom() - 48 : rebirthY_);
}

void StgPlayerObject::Work() {
  Input &input = Input::instance();
  auto scriptManager = stageController_->GetScriptManager();
  StgEnemyManager *enemyManager = stageController_->GetEnemyManager();

  // Refresh player intersection
  ClearIntersected();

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
      // Player is killed

      bool bEnemyLastSpell = false;

      Rc<StgEnemyBossSceneObject> objBossScene = enemyManager->GetBossSceneObject();
      if (objBossScene) {
        objBossScene->AddPlayerShootDownCount();
        if (objBossScene->GetActiveData()->IsLastSpell()) bEnemyLastSpell = true;
      }
      if (!bEnemyLastSpell) infoPlayer_->life_--;

      // Reset deathbomb frame
      infoPlayer_->frameRebirth_ = frameRebirthMax_;
      if (enableShootdownEvent_) scriptManager->RequestEventAll(StgStagePlayerScript::EV_PLAYER_SHOOTDOWN);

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
      scriptManager->RequestEventAll(StgStageScript::EV_PLAYER_REBIRTH);
    }
    break;
  case STATE_END:
    bVisible_ = false;
    break;
  }

  --frameInvincibility_;
  frameInvincibility_ = std::max(frameInvincibility_, 0);
  hitObjectID_ = DxScript::ID_INVALID;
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
    constexpr double diagFactor = 1.0 / GM_SQRT2;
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
    SetX(std::clamp<double>(px, rcClip_.left(), rcClip_.right()));
    SetY(std::clamp<double>(py, rcClip_.top(), rcClip_.bottom()));
  }
}

void StgPlayerObject::_AddIntersection() {
  StgIntersectionManager *intersectionManager = stageController_->GetIntersectionManager();

  UpdateIntersectionRelativeTarget(position[0], position[1], 0);
  RegistIntersectionRelativeTarget(intersectionManager);
}

bool StgPlayerObject::_IsValidSpell() {
  bool res = true;
  res &= (state_ == STATE_NORMAL) || (state_ == STATE_HIT && frameState_ > 0); // Normal or deathbombing -> yes
  res &= (objSpell_ == nullptr) || (objSpell_->IsDeleted());                   // A spell is already active -> no
  return res;
}

void StgPlayerObject::CallSpell() {
  if (!_IsValidSpell()) return;
  if (!IsPermitSpell()) return;

  auto objectManager = stageController_->GetMainObjectManager();

  if (!script_) {
    // No player script attached (StgHarness, plan M4): EV_REQUEST_SPELL has no one to ask, so decide here what the
    // default player script did - a bomb in stock is used up - and let the C# default player perform it.
    if (GetSpell() < 1) return;
    SetSpell(GetSpell() - 1);

    objSpell_.reset(new StgPlayerSpellManageObject(stageController_));
    objectManager->AddObject(objSpell_);
    bSpellRequested_ = true;
  } else {
    objSpell_.reset(new StgPlayerSpellManageObject(stageController_));
    objectManager->AddObject(objSpell_);

    gstd::value vUse = script_->RequestEvent(StgStagePlayerScript::EV_REQUEST_SPELL);
    if (!StgStagePlayerScript::IsBooleanValue(vUse))
      throw Exception("@Event(EV_REQUEST_SPELL) must return a boolean value.");
    else if (!vUse.as_boolean()) {
      objectManager->DeleteObject(objSpell_);
      objSpell_ = nullptr;
      return;
    }
  }

  // Restore state from deathbombing to normal
  if (state_ == STATE_HIT) {
    state_ = STATE_NORMAL;
    infoPlayer_->frameRebirth_ = std::max(infoPlayer_->frameRebirth_ - frameRebirthDiff_, 0);
  }

  StgEnemyManager *enemyManager = stageController_->GetEnemyManager();
  Rc<StgEnemyBossSceneObject> objBossScene = enemyManager->GetBossSceneObject();
  if (objBossScene) objBossScene->AddPlayerSpellCount();

  auto scriptManager = stageController_->GetScriptManager();
  scriptManager->RequestEventAll(StgStageScript::EV_PLAYER_SPELL);
}

void StgPlayerObject::EndSpell() {
  if (!objSpell_) return;
  stageController_->GetMainObjectManager()->DeleteObject(objSpell_);
  objSpell_ = nullptr;
}

void StgPlayerObject::KillSelf(int hitObj) {
  if (state_ == STATE_NORMAL && frameInvincibility_ <= 0) {
    state_ = STATE_HIT;
    frameState_ = infoPlayer_->frameRebirth_;

    // No player script attached (e.g. StgHarness, plan M4) - the state transition above still
    // applies (real hit-reaction behavior), but there's no script to notify of EV_HIT.
    if (script_) {
      gstd::value valueHitObjectID = script_->CreateIntValue(hitObj);
      script_->RequestEvent(StgStagePlayerScript::EV_HIT, &valueHitObjectID, 1);
    }
  }
}

void StgPlayerObject::SendGrazeEvent() {
  if (listGrazedShot_.size() == 0U) return;

  stageController_->GetStageInformation()->AddGraze(listGrazedShot_.size());

  if (!script_) {
    // No player script attached (e.g. StgHarness, plan M4 - a script-free stage) - the graze
    // count above still applies, but there's nothing to notify.
    listGrazedShot_.clear();
    return;
  }

  Vec<value> listValPos;
  Vec<int> listShotID;

  size_t iValidGraze = 0;
  for (auto &wObj : listGrazedShot_) {
    if (wObj.expired()) continue;

    // No need to check for a nullptr, listGrazedShot_ only contains StgShotObject* anyway
    StgShotObject *objShot = dynamic_cast<StgShotObject *>(wObj.lock().get());
    if (!objShot->IsDeleted()) {
      auto listShotPos = objShot->position.data();

      listValPos.push_back(script_->CreateFloatArrayValue(listShotPos, 2U));

      listShotID.push_back(objShot->GetObjectID());

      ++iValidGraze;
    }
  }
  listGrazedShot_.clear();

  if (iValidGraze == 0) return;

  value listScriptValue[3];
  listScriptValue[0] = script_->CreateIntValue(iValidGraze);
  listScriptValue[1] = script_->CreateIntArrayValue(listShotID);
  listScriptValue[2] = script_->CreateValueArrayValue(listValPos);
  script_->RequestEvent(StgStagePlayerScript::EV_GRAZE, listScriptValue, 3);

  auto stageScriptManager = stageController_->GetScriptManager();
  if (auto itemScript = (stageScriptManager->GetItemScript()).lock())
  itemScript->RequestEvent(StgStagePlayerScript::EV_GRAZE, listScriptValue, 3);
}

void StgPlayerObject::Intersect(StgIntersectionTarget *ownTarget, StgIntersectionTarget *otherTarget) {
  StgIntersectionTarget_Player *tPlayer = dynamic_cast<StgIntersectionTarget_Player *>(ownTarget);
  if (tPlayer == nullptr) return;

  auto wObj = otherTarget->GetObject();
  switch (otherTarget->GetTargetType()) {
  case StgIntersectionTarget::TYPE_ENEMY_SHOT: {
    auto objShot = dynamic_cast<StgShotObject *>(wObj.lock().get());
    if (!tPlayer->IsGraze()) {
      int hitID = objShot ? objShot->GetObjectID() : DxScript::ID_INVALID;
      KillSelf(hitID);

      if (objShot) {
        if (enableDeleteShotOnHit_ && !objShot->IsSpellResist() && objShot->GetObjectType() == TypeObject::Shot)
          objShot->DeleteImmediate();
      }
    } else if (enableGrazeInvincible_ || frameInvincibility_ <= 0) {
      if (objShot != nullptr && objShot->IsValidGraze()) {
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
  }
}

Rc<StgPlayerObject> StgPlayerObject::GetOwnObject() {
  return std::dynamic_pointer_cast<StgPlayerObject>(stageController_->GetMainRenderObject(idObject_));
}

bool StgPlayerObject::IsPermitShot() { return !bForbidShot_; }

bool StgPlayerObject::IsPermitSpell() {
  StgEnemyManager *enemyManager = stageController_->GetEnemyManager();
  bool bEnemyLastSpell = false;
  Rc<StgEnemyBossSceneObject> objBossScene = enemyManager->GetBossSceneObject();
  if (objBossScene) {
    Rc<StgEnemyBossSceneData> data = objBossScene->GetActiveData();
    if (data != nullptr && data->IsLastSpell()) bEnemyLastSpell = true;
  }

  return !bEnemyLastSpell && !bForbidSpell_;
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
  }
  life_ -= damage;
  life_ = std::max(life_, 0.0);
}
