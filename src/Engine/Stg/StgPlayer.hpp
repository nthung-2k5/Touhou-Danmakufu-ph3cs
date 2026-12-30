#pragma once

#include "Objects/ScriptObject.hpp"
#include "Stg/StgCommon.hpp"
#include "Stg/StgEvents.hpp"
#include "Stg/StgIntersection.hpp"

// DxScript*-family types (Objects/ScriptObject.hpp) live in namespace danmakufu - needed unqualified
// below (StgPlayerObject's base class list etc.), same fix as StgShot/StgItem/StgEnemy.hpp.
using namespace danmakufu;

class StgPlayerObject;
class StgPlayerInformation;
class StgPlayerSpellManageObject;
class StgPlayerSpellObject;

//*******************************************************************
// StgPlayerObject
//*******************************************************************
class StgPlayerInformation {
  friend StgPlayerObject;

private:
  double life_;
  double countBomb_;
  double power_;
  int frameRebirth_;

public:
  StgPlayerInformation() {}

  virtual ~StgPlayerInformation() {}

  double GetLife() { return life_; }

  void SetLife(double life) { life_ = life; }

  double GetSpell() { return countBomb_; }

  void SetSpell(double spell) { countBomb_ = spell; }

  double GetPower() { return power_; }

  void SetPower(double power) { power_ = power; }

  int GetRebirthFrame() { return frameRebirth_; }

  void SetRebirthFrame(int frame) { frameRebirth_ = frame; }
};

class StgPlayerObject : public script::SpriteObject2D, public StgMoveObject, public StgIntersectionObject {
public:
  enum {
    STATE_NORMAL,
    STATE_HIT,
    STATE_DOWN,
    STATE_END,
  };
  static constexpr int REBIRTH_DEFAULT = -99999; // the rebirth position's "not set", compared with doubles

protected:

  Rc<StgPlayerInformation> infoPlayer_;
  Rc<StgPlayerSpellManageObject> objSpell_;

  double speedFast_;
  double speedSlow_;
  irect rcClip_;

  int state_;
  int frameState_;
  int frameRebirthMax_;  // Maximum deathbomb frame
  int frameRebirthDiff_; // Deathbomb frame reduction per hit
  int frameStateDown_;

  std::list<std::weak_ptr<StgIntersectionObject>> listGrazedShot_;
  int hitObjectID_;

  double itemCircle_;
  int frameInvincibility_;
  bool bForbidShot_;
  bool bForbidSpell_;
  int yAutoItemCollect_;

  bool enableStateEnd_;
  bool enableGrazeInvincible_;
  bool enableShootdownEvent_;
  bool enableDeleteShotOnHit_;

  double rebirthX_;
  double rebirthY_;

  bool deciding_[PlayerDecision::KIND_COUNT]{}; // the scripts are being asked about this right now

  void _InitializeRebirth();
  void _Move();
  void _AddIntersection();
  bool _IsValidSpell();

public:
  StgPlayerObject(StgStageController *stageController);
  virtual ~StgPlayerObject();

  void Clone(script::ObjectBase *src) override;

  void Clear() { ClearIntersectionRelativeTarget(); }

  void Work() override;
  void Move();
  void Intersect(StgIntersectionTarget *ownTarget, StgIntersectionTarget *otherTarget) override;
  // The bomb key's effect: uses up a bomb from the stock and starts the spell (the PlayerSpell event), as pressing the key does.
  // False when it cannot be called now: bombing is forbidden, the player is not in play (or not yet within the deathbomb window),
  // a spell is already active, or there is no bomb left.
  bool CallSpell();
  void KillSelf(int hitObj);

  void SendGrazeEvent();

private:
  // Asks the scripts about something that is about to happen: what it costs, or PlayerDecision::CANCELLED. The scripts may do
  // anything to the player meanwhile, so check its state again afterwards. A script that causes the same thing while it is asked
  // about it (kills the player in a PlayerHitting listener) is not asked again: that one is cancelled.
  double _Decide(PlayerDecision::Kind kind, double cost, int hitObj = script::ID_INVALID);
  // Queues an event at the player's position (see StgEvents.hpp).
  void _PushEvent(StgEventType type, int objectId = script::ID_INVALID, int a = 0, int b = 0, uint16_t hitType = 0);

public:

  // Was `SetX(double)`/`SetY(double)` with no `override` - a genuine pre-existing bug: since the
  // base script::DrawableObject::SetX/SetY take `float`, a `double` parameter doesn't actually
  // override them (no `override` keyword means this silently compiled anyway, as an unrelated
  // hiding declaration). Calling SetX/SetY through a script::DrawableObject* (as the interop layer
  // does, Scripting/Interop/StgInterop.cpp's Stg_Object_SetX/SetY) would then only reach the base's
  // position_ (render position) and never update position (movement position), desyncing the two
  // the moment _Move() next ran. Retyped to `float` + `override` so both stay in sync regardless
  // of which pointer type the call comes through.
  void SetX(float x) override {
    position[0] = x;
    script::DrawableObject::SetX(x);
  }

  void SetY(float y) override {
    position[1] = y;
    script::DrawableObject::SetY(y);
  }

  Rc<StgPlayerInformation> GetPlayerInformation() { return infoPlayer_; }

  void SetPlayerInformation(Rc<StgPlayerInformation> info) { infoPlayer_ = info; }

  Rc<StgPlayerSpellManageObject> GetSpellManageObject() { return objSpell_; }

  // The bomb is over: the manage object goes away, which lets the next one start.
  void EndSpell();

  Rc<StgPlayerObject> GetOwnObject();

  double GetX() { return position[0]; }

  double GetY() { return position[1]; }

  double GetFastSpeed() { return speedFast_; }

  void SetFastSpeed(double speed) { speedFast_ = speed; }

  double GetSlowSpeed() { return speedSlow_; }

  void SetSlowSpeed(double speed) { speedSlow_ = speed; }

  irect *GetClip() { return &rcClip_; }

  void SetClip(const irect &rect) { rcClip_ = rect; }

  int GetState() { return state_; }

  int GetDownStateFrame() { return frameStateDown_; }

  void SetDownStateFrame(int frame) { frameStateDown_ = frame; }

  int GetRebirthFrame() { return infoPlayer_->GetRebirthFrame(); }

  void SetRebirthFrameMax(int frame) { frameRebirthMax_ = frame; }

  void SetRebirthFrame(int frame) { infoPlayer_->SetRebirthFrame(frame); }

  void SetRebirthLossFrame(int frame) { frameRebirthDiff_ = frame; }

  double GetItemIntersectionRadius() { return itemCircle_; }

  void SetItemIntersectionRadius(double r) { itemCircle_ = r; }

  double GetLife() { return infoPlayer_->GetLife(); }

  void SetLife(double life) { infoPlayer_->SetLife(life); }

  double GetSpell() { return infoPlayer_->GetSpell(); }

  void SetSpell(double spell) { infoPlayer_->SetSpell(spell); }

  double GetPower() { return infoPlayer_->GetPower(); }

  void SetPower(double power) { infoPlayer_->SetPower(power); }

  int GetInvincibilityFrame() { return frameInvincibility_; }

  void SetInvincibilityFrame(int frame) { frameInvincibility_ = frame; }

  int GetAutoItemCollectY() { return yAutoItemCollect_; }

  void SetAutoItemCollectY(int y) { yAutoItemCollect_ = y; }

  void SetRebirthPosition(double x, double y) {
    rebirthX_ = x;
    rebirthY_ = y;
  }

  // Not forbidden, and in play
  bool IsPermitShot();

  void SetForbidShot(bool bForbid) { bForbidShot_ = bForbid; }

  // Not forbidden, and in play or within the deathbomb window. Says nothing of the stock or a spell already active.
  bool IsPermitSpell();

  void SetForbidSpell(bool bForbid) { bForbidSpell_ = bForbid; }

  bool IsWaitLastSpell();

  void SetEnableInvincibleGraze(bool bEnable) { enableGrazeInvincible_ = bEnable; }

  void SetDeleteShotOnHit(bool bEnable) { enableDeleteShotOnHit_ = bEnable; }

  void SetEnableStateEnd(bool bEnable) { enableStateEnd_ = bEnable; }

  // A continue: the player gets `life` lives and, if it was out (STATE_END), comes back as at the end of STATE_DOWN, with the
  // PlayerRebirth event.
  void Continue(double life);

  void SetEnableShootdownEvent(bool bEnable) { enableShootdownEvent_ = bEnable; }
};

class StgIntersectionTarget_Player : public StgIntersectionTarget_Circle {
  bool bGraze_;

public:
  StgIntersectionTarget_Player(bool bGraze) {
    typeTarget_ = TYPE_PLAYER;
    bGraze_ = bGraze;
  }

  bool IsGraze() { return bGraze_; }
};

//*******************************************************************
// StgPlayerSpellManageObject
//*******************************************************************
class StgPlayerSpellManageObject : public script::ObjectBase, public StgObjectBase {
public:
  StgPlayerSpellManageObject(StgStageController *stageController) : StgObjectBase(stageController) {
    bVisible_ = false;
  }

  virtual void Render() {}

  virtual void SetRenderState() {}
};

//*******************************************************************
// StgPlayerSpellObject
//*******************************************************************
class StgPlayerSpellObject : public script::PrimitiveObject2D, public StgObjectBase, public StgIntersectionObject {
protected:
  double damage_;
  bool bEraseShot_;
  double life_;

public:
  StgPlayerSpellObject(StgStageController *stageController);

  virtual void Clone(script::ObjectBase *src);

  virtual void Work();
  virtual void Intersect(StgIntersectionTarget *ownTarget, StgIntersectionTarget *otherTarget);

  double GetDamage() { return damage_; }

  void SetDamage(double damage) { damage_ = damage; }

  bool IsEraseShot() { return bEraseShot_; }

  void SetEraseShot(bool b) { bEraseShot_ = b; }

  double GetLife() { return life_; }

  void SetLife(double life) { life_ = life; }
};