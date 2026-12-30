#pragma once

#include "danmakufu/core/Sync.hpp"
#include "danmakufu/script/ScriptObject.hpp"
#include "danmakufu/script/PrimitiveObjects.hpp"
#include "danmakufu/stage/Movement.hpp"
#include "danmakufu/stage/Intersection.hpp"

namespace danmakufu::stage {
class EnemyObject;

//*******************************************************************
// EnemyManager
//*******************************************************************
//*******************************************************************
// EnemyManager
//*******************************************************************
class EnemyManager {
private:
  Mutex lock_;
  std::atomic<bool> bLoadThreadCancel_;
  std::atomic<int> countLoad_;

  StageController *stageController_;

  std::list<Rc<EnemyObject>> listEnemy_;

protected:
  irect rcDeleteClip_;

public:
  EnemyManager(StageController *stageController);
  virtual ~EnemyManager();

  virtual void CancelLoad() { bLoadThreadCancel_ = true; }

  virtual bool CancelLoadComplete() { return countLoad_ <= 0; }

  Mutex &GetLock() { return lock_; }

  void Work();
  void RegistIntersectionTarget();

  void AddEnemy(Rc<EnemyObject> obj) { listEnemy_.push_back(obj); }

  size_t GetEnemyCount() { return listEnemy_.size(); }

  void SetEnemyDeleteClip(const irect &clip) { rcDeleteClip_ = clip; }

  irect *GetEnemyDeleteClip() { return &rcDeleteClip_; }

  std::list<Rc<EnemyObject>> &GetEnemyList() { return listEnemy_; }
};

//*******************************************************************
// EnemyObject
//*******************************************************************
class EnemyObject : public script::SpriteObject2D, public MoveObject, public IntersectionObject {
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

  Vec<std::weak_ptr<IntersectionTarget>> ptrIntersectionToShot_;
  Vec<std::weak_ptr<IntersectionTarget>> ptrIntersectionToPlayer_;

  HashMap<int, double> mapShotDamageRate_;

  void _DeleteInAutoClip();
  void _DeleteInAutoDeleteFrame();
  virtual void _Move();
  virtual void _AddRelativeIntersection();

public:
  EnemyObject(StageController *stageController);
  virtual ~EnemyObject();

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
  void Intersect(IntersectionTarget *ownTarget, IntersectionTarget *otherTarget) override;

  virtual void ClearEnemyObject() { ClearIntersectionRelativeTarget(); }

  virtual void RegistIntersectionTarget();

  // Was `SetX(double)`/`SetY(double)` with no `override` - same genuine pre-existing bug as
  // PlayerObject's equivalent (see its class comment, stage/Player.hpp): a `double`
  // parameter doesn't actually override the base script::DrawableObject::SetX/SetY (which take
  // `float`), so calling through a base pointer - as interop/MovementInterop.cpp's generic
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

  Rc<EnemyObject> GetOwnObject();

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

  void AddReferenceToShotIntersection(Rc<IntersectionTarget> target);
  void AddReferenceToPlayerIntersection(Rc<IntersectionTarget> target);

  Vec<std::weak_ptr<IntersectionTarget>> *GetIntersectionListShot() { return &ptrIntersectionToShot_; }

  Vec<std::weak_ptr<IntersectionTarget>> *GetIntersectionListPlayer() { return &ptrIntersectionToPlayer_; }
};

//*******************************************************************
// EnemyBossObject
//*******************************************************************
class EnemyBossObject : public EnemyObject {
private:
  int timeSpellCard_;

public:
  EnemyBossObject(StageController *stageController);

  virtual void Clone(script::ObjectBase *src);
};
} // namespace danmakufu::stage
