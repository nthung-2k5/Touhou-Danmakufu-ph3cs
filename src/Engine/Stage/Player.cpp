#include <numbers>
#include "Input/Input.hpp"
#include "Stage/Player.hpp"
#include "Stage/Shot/ShotObject.hpp"
#include "Stage/StageController.hpp"

#include "Core/Exception.hpp"
#include "Engine.hpp"
#include "Scripting/ScriptHost.hpp"
#include "Scripting/ScriptWorld.hpp"

using namespace danmakufu;
using namespace danmakufu::stage;

//*******************************************************************
// PlayerObject
//*******************************************************************
PlayerObject::PlayerObject(StageController *stageController) : MoveObject(stageController) {
  typeObject_ = TypeObject::Player;

  infoPlayer_.reset(new PlayerInfo());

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

  hitObjectID_ = script::ID_INVALID;

  _InitializeRebirth();
}

PlayerObject::~PlayerObject() {}

void PlayerObject::Clone(script::ObjectBase *_src) {
  script::SpriteObject2D::Clone(_src);

  auto src = (PlayerObject *)_src;
  MoveObject::Copy((MoveObject *)src);
  IntersectionObject::Copy((IntersectionObject *)src);

  throw Exception("Object cannot be cloned: ObjPlayer");
}

void PlayerObject::_InitializeRebirth() {
  irect *rcStgFrame = stageController_->GetStageInformation()->GetStgFrameRect();

  SetX(static_cast<float>((rebirthX_ == REBIRTH_DEFAULT) ? (rcStgFrame->right() - rcStgFrame->left()) / 2.0 : rebirthX_));
  SetY(static_cast<float>((rebirthY_ == REBIRTH_DEFAULT) ? rcStgFrame->bottom() - 48 : rebirthY_));
}

void PlayerObject::Continue(const double life) {
  infoPlayer_->life_ = life;
  if (state_ != STATE_END) return;
  bVisible_ = true;
  frameState_ = 0;
  _InitializeRebirth();
  state_ = STATE_NORMAL;
  _PushEvent(EventType::PlayerRebirth);
}

void PlayerObject::Work() {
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
      if (enableShootdownEvent_) _PushEvent(EventType::PlayerShootdown);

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
      _PushEvent(EventType::PlayerRebirth);
    }
    break;
  case STATE_END:
    bVisible_ = false;
    break;
  }

  --frameInvincibility_;
  frameInvincibility_ = std::max(frameInvincibility_, 0);
  hitObjectID_ = script::ID_INVALID;
}

void PlayerObject::Move() {
  if (state_ == STATE_NORMAL && enableMovement) {
    ++frameMove_;
    _Move();
  } else {
    SetSpeed(0);
  }
}

void PlayerObject::_Move() {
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

void PlayerObject::_AddIntersection() {
  IntersectionManager *intersectionManager = stageController_->GetIntersectionManager();

  UpdateIntersectionRelativeTarget(static_cast<float>(position[0]), static_cast<float>(position[1]), 0);
  RegistIntersectionRelativeTarget(intersectionManager);
}

bool PlayerObject::_IsValidSpell() {
  return IsPermitSpell() && (objSpell_ == nullptr || objSpell_->IsDeleted()); // A spell is already active -> no
}

bool PlayerObject::CallSpell() {
  if (!_IsValidSpell()) return false;

  // Asked before the stock is looked at: a script may make the bomb free
  const double cost = _Decide(PlayerDecision::Kind::Bombing, 1);
  if (cost < 0 || !_IsValidSpell()) return false;

  auto objectManager = stageController_->GetMainObjectManager();

  // A bomb in stock is used up here; the managed player script performs it when it sees the PlayerSpell event.
  if (cost > 0 && GetSpell() < cost) return false;
  SetSpell(GetSpell() - cost);

  objSpell_.reset(new PlayerSpellManager(stageController_));
  objectManager->AddObject(objSpell_);

  // Restore state from deathbombing to normal
  if (state_ == STATE_HIT) {
    state_ = STATE_NORMAL;
    infoPlayer_->frameRebirth_ = std::max(infoPlayer_->frameRebirth_ - frameRebirthDiff_, 0);
  }

  _PushEvent(EventType::PlayerSpell);
  return true;
}

void PlayerObject::EndSpell() {
  if (!objSpell_) return;
  stageController_->GetMainObjectManager()->DeleteObject(objSpell_);
  objSpell_ = nullptr;
}

void PlayerObject::KillSelf(int hitObj) {
  const auto canBeHit = [this] { return state_ == STATE_NORMAL && frameInvincibility_ <= 0; };
  // (canBeHit again: a script that was asked may have made the player invincible)
  if (canBeHit() && _Decide(PlayerDecision::Kind::Hitting, 0, hitObj) >= 0 && canBeHit()) {
    state_ = STATE_HIT;
    frameState_ = infoPlayer_->frameRebirth_;

    _PushEvent(EventType::PlayerHit, script::ID_INVALID, 0, hitObj, stageController_->GetEventObjectType(hitObj));
  }
}

void PlayerObject::SendGrazeEvent() {
  if (listGrazedShot_.size() == 0U) return;

  stageController_->GetStageInformation()->AddGraze(listGrazedShot_.size());

  for (auto &wObj : listGrazedShot_) {
    // listGrazedShot_ only ever holds shots
    auto shot = wObj.lock();
    ShotObject *objShot = dynamic_cast<ShotObject *>(shot.get());
    if (objShot == nullptr || objShot->IsDeleted()) continue;

    stageController_->GetEvents().push(Event{
      .type = EventType::Graze,
      .objectId = objShot->GetObjectID(),
      .x = static_cast<float>(objShot->position[0]),
      .y = static_cast<float>(objShot->position[1]),
    });
  }
  listGrazedShot_.clear();
}

double PlayerObject::_Decide(const PlayerDecision::Kind kind, const double cost, const int hitObj) {
  bool &deciding = deciding_[static_cast<size_t>(kind)];
  if (deciding) return PlayerDecision::CANCELLED;

  // What the scripts make here is the stage's, though this may run outside their tick
  const ScriptWorld::ScopedOwner stageScope(engine().scriptWorld(), ResourceScope::Stage);
  deciding = true;
  const double answer = engine().scriptHost().decidePlayer({
    .kind = kind,
    .hitObject = hitObj,
    .hitType = hitObj == script::ID_INVALID ? uint16_t{0} : stageController_->GetEventObjectType(hitObj),
    .cost = cost,
  });
  deciding = false;
  return answer;
}

void PlayerObject::_PushEvent(
  const EventType type, const int objectId, const int a, const int b, const uint16_t hitType
) {
  stageController_->GetEvents().push(Event{
    .type = type,
    .hitType = hitType,
    .objectId = objectId,
    .a = a,
    .b = b,
    .x = static_cast<float>(position[0]),
    .y = static_cast<float>(position[1]),
  });
}

void PlayerObject::Intersect(IntersectionTarget *ownTarget, IntersectionTarget *otherTarget) {
  PlayerTarget *tPlayer = dynamic_cast<PlayerTarget *>(ownTarget);
  if (tPlayer == nullptr) return;

  auto wObj = otherTarget->GetObject();
  switch (otherTarget->GetTargetType()) {
  case IntersectionTarget::TYPE_ENEMY_SHOT: {
    auto objShot = dynamic_cast<ShotObject *>(wObj.lock().get());
    if (!tPlayer->IsGraze()) {
      int hitID = objShot ? objShot->GetObjectID() : script::ID_INVALID;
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
  case IntersectionTarget::TYPE_ENEMY: {
    if (!tPlayer->IsGraze()) {
      if (auto objEnemy = dynamic_cast<EnemyObject *>(wObj.lock().get())) KillSelf(objEnemy->GetObjectID());
    }
    break;
  }
  default: // the player's own objects do not hurt it
    break;
  }
}

Rc<PlayerObject> PlayerObject::GetOwnObject() {
  return std::dynamic_pointer_cast<PlayerObject>(stageController_->GetMainRenderObject(idObject_));
}

bool PlayerObject::IsPermitShot() { return !bForbidShot_ && state_ == STATE_NORMAL; }

bool PlayerObject::IsPermitSpell() {
  if (bForbidSpell_) return false;
  return state_ == STATE_NORMAL || (state_ == STATE_HIT && frameState_ > 0); // Normal or deathbombing -> yes
}

bool PlayerObject::IsWaitLastSpell() {
  bool res = IsPermitSpell() && state_ == STATE_HIT;
  return res;
}

//*******************************************************************
// PlayerSpellObject
//*******************************************************************
PlayerSpellObject::PlayerSpellObject(StageController *stageController) : StageObject(stageController) {
  damage_ = 0;
  bEraseShot_ = true;
  life_ = 256 * 256 * 256;
}

void PlayerSpellObject::Clone(script::ObjectBase *_src) {
  script::PrimitiveObject2D::Clone(_src);

  auto src = (PlayerSpellObject *)_src;
  IntersectionObject::Copy((IntersectionObject *)src);

  damage_ = src->damage_;
  bEraseShot_ = src->bEraseShot_;
  life_ = src->life_;
}

void PlayerSpellObject::Work() {
  if (IsDeleted()) return;
  // what touched the area is this frame's only, as for the player, enemies and shots
  ClearIntersected();
  ClearIntersectedIdList();
  if (life_ <= 0) {
    auto objectManager = stageController_->GetMainObjectManager();
    objectManager->DeleteObject(this);
  }
}

void PlayerSpellObject::Intersect(IntersectionTarget *ownTarget, IntersectionTarget *otherTarget) {
  double damage = 0;
  IntersectionTarget::Type otherType = otherTarget->GetTargetType();
  switch (otherType) {
  case IntersectionTarget::TYPE_ENEMY:
  case IntersectionTarget::TYPE_ENEMY_SHOT: {
    damage = 1;
    break;
  }
  default: // only enemies and their bullets wear a spell down
    break;
  }
  life_ -= damage;
  life_ = std::max(life_, 0.0);
}
