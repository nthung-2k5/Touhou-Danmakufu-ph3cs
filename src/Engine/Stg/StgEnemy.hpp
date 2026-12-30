#pragma once

#include "Core/Sync.hpp"
#include "Stg/StgCommon.hpp"
#include "Stg/StgIntersection.hpp"

// DxScript*-family types (Objects/ScriptObject.hpp) live in namespace danmakufu - needed unqualified
// below (StgEnemyObject's base class list etc.), same fix as StgShot/StgItem/StgPlayer.hpp.
using namespace danmakufu;

class StgEnemyObject;

//*******************************************************************
// StgEnemyManager
//*******************************************************************
//*******************************************************************
// StgEnemyManager
//*******************************************************************
class StgEnemyManager {
private:
  Mutex lock_;
  std::atomic<bool> bLoadThreadCancel_;
  std::atomic<int> countLoad_;

  StgStageController *stageController_;

  std::list<Rc<StgEnemyObject>> listEnemy_;

protected:
  irect rcDeleteClip_;

public:
  StgEnemyManager(StgStageController *stageController);
  virtual ~StgEnemyManager();

  virtual void CancelLoad() { bLoadThreadCancel_ = true; }

  virtual bool CancelLoadComplete() { return countLoad_ <= 0; }

  Mutex &GetLock() { return lock_; }

  void Work();
  void RegistIntersectionTarget();

  void AddEnemy(Rc<StgEnemyObject> obj) { listEnemy_.push_back(obj); }

  size_t GetEnemyCount() { return listEnemy_.size(); }

  void SetEnemyDeleteClip(const irect &clip) { rcDeleteClip_ = clip; }

  irect *GetEnemyDeleteClip() { return &rcDeleteClip_; }

  std::list<Rc<StgEnemyObject>> &GetEnemyList() { return listEnemy_; }
};

//*******************************************************************
// StgEnemyObject
//*******************************************************************
class StgEnemyObject : public script::SpriteObject2D, public StgMoveObject, public StgIntersectionObject {
protected:
  double life_;
  double lifePrev_;
  double lifeDelta_;
  double rateDamageShot_;
  double rateDamageSpell_;

  double maximumDamage_;
  double damageAccumFrame_;

  size_t intersectedPlayerShotCount_;

  bool bAutoDelete_;
  int frameAutoDelete_;

  bool bEnableGetIntersectionPositionFetch_;

  // A new enemy has no picture yet, and its placeholder sprite must not show for a frame: it starts fully transparent and becomes
  // opaque when the script gives it a texture, unless the script set an alpha of its own first.
  bool bPlaceholderAlpha_ = true;

  Vec<std::weak_ptr<StgIntersectionTarget>> ptrIntersectionToShot_;
  Vec<std::weak_ptr<StgIntersectionTarget>> ptrIntersectionToPlayer_;

  HashMap<int, double> mapShotDamageRate_;

  void _DeleteInAutoClip();
  void _DeleteInAutoDeleteFrame();
  virtual void _Move();
  virtual void _AddRelativeIntersection();

public:
  StgEnemyObject(StgStageController *stageController);
  virtual ~StgEnemyObject();

  void Clone(script::ObjectBase *src) override;

  void Work() override;
  virtual void Activate();

  void SetAlpha(int alpha) override {
    bPlaceholderAlpha_ = false;
    script::SpriteObject2D::SetAlpha(alpha);
  }
  // The script gave the enemy a texture: the placeholder's transparency ends
  void OnTextureSet() {
    if (!bPlaceholderAlpha_) return;
    bPlaceholderAlpha_ = false;
    script::SpriteObject2D::SetAlpha(255);
  }
  void Intersect(StgIntersectionTarget *ownTarget, StgIntersectionTarget *otherTarget) override;

  virtual void ClearEnemyObject() { ClearIntersectionRelativeTarget(); }

  virtual void RegistIntersectionTarget();

  // Was `SetX(double)`/`SetY(double)` with no `override` - same genuine pre-existing bug as
  // StgPlayerObject's equivalent (see its class comment, Stg/StgPlayer.hpp): a `double`
  // parameter doesn't actually override the base script::DrawableObject::SetX/SetY (which take
  // `float`), so calling through a base pointer - as Scripting/Interop/StgInterop.cpp's generic
  // Stg_Object_SetX/SetY does - would silently desync position (movement) from position_
  // (render). Retyped to `float` + `override`.
  void SetX(float x) override {
    position[0] = x;
    script::DrawableObject::SetX(x);
  }

  void SetY(float y) override {
    position[1] = y;
    script::DrawableObject::SetY(y);
  }

  Rc<StgEnemyObject> GetOwnObject();

  void SetAutoDelete(bool b) { bAutoDelete_ = b; }

  void SetAutoDeleteFrame(int frame) { frameAutoDelete_ = frame; }

  double GetLife() { return life_; }

  double GetLifeDelta() { return lifeDelta_; }

  void SetLife(double life) { life_ = lifePrev_ = life; }

  void AddLife(double inc);
  void AddLife2(double inc);

  void SetDamageRate(double rateShot, double rateSpell) {
    rateDamageShot_ = rateShot;
    rateDamageSpell_ = rateSpell;
  }

  double GetShotDamageRate() { return rateDamageShot_; }

  double GetSpellDamageRate() { return rateDamageSpell_; }

  void SetShotDamageRateByShotDataID(int id, double rate) { mapShotDamageRate_[id] = rate; }

  double GetShotDamageRateByShotDataID(int id) {
    return mapShotDamageRate_.size() > 0 ? (mapShotDamageRate_.count(id) > 0 ? mapShotDamageRate_[id] : 1) : 1;
  }

  void SetMaximumDamage(double dmg) { maximumDamage_ = dmg; }

  double GetMaximumDamage() { return maximumDamage_; }

  size_t GetIntersectedPlayerShotCount() { return intersectedPlayerShotCount_; }

  void SetEnableGetIntersectionPosition(bool flg) { bEnableGetIntersectionPositionFetch_ = flg; }

  bool GetEnableGetIntersectionPosition() { return bEnableGetIntersectionPositionFetch_; }

  void AddReferenceToShotIntersection(Rc<StgIntersectionTarget> target);
  void AddReferenceToPlayerIntersection(Rc<StgIntersectionTarget> target);

  Vec<std::weak_ptr<StgIntersectionTarget>> *GetIntersectionListShot() { return &ptrIntersectionToShot_; }

  Vec<std::weak_ptr<StgIntersectionTarget>> *GetIntersectionListPlayer() { return &ptrIntersectionToPlayer_; }
};

//*******************************************************************
// StgEnemyBossObject
//*******************************************************************
class StgEnemyBossObject : public StgEnemyObject {
private:
  int timeSpellCard_;

public:
  StgEnemyBossObject(StgStageController *stageController);

  virtual void Clone(script::ObjectBase *src);
};
