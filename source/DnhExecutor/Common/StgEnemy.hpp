#pragma once

#include "StgCommon.hpp"
#include "StgIntersection.hpp"

// DxScript*-family types (GcLib/DxObject.hpp) live in namespace danmakufu - needed unqualified
// below (StgEnemyObject's base class list etc.), same fix as StgShot/StgItem/StgPlayer.hpp.
using namespace danmakufu;

class StgEnemyObject;
class StgEnemyBossSceneObject;
class StgEnemyBossSceneData;

//*******************************************************************
// StgEnemyManager
//*******************************************************************
// FileManager::LoadThreadListener (the old FileManager's generic background-load-completion
// callback interface - AddLoadThreadListener/LoadObject/LoadThreadEvent) doesn't exist on the
// new danmakufu::FileManager (File/FileManager.hpp, a plain synchronous getFileStream() API) -
// StgEnemyManager no longer inherits it. Only used by LoadBossSceneScriptsInThread/
// CallFromLoadThread below (boss-scene sub-script background preloading, itself old-VM-script-
// loading-dependent regardless of the threading mechanism) - stubbed together, not ported.
class StgEnemyManager {
private:
  Mutex lock_;
  std::atomic<bool> bLoadThreadCancel_;
  std::atomic<int> countLoad_;

  StgStageController *stageController_;

  std::list<Rc<StgEnemyObject>> listEnemy_;

  Rc<StgEnemyBossSceneObject> objBossScene_;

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

  void SetBossSceneObject(Rc<StgEnemyBossSceneObject> obj);
  Rc<StgEnemyBossSceneObject> GetBossSceneObject();

  std::list<Rc<StgEnemyObject>> &GetEnemyList() { return listEnemy_; }

  // Stubbed - see the class comment above. Was: queue listStepData for background loading via
  // FileManager::LoadThreadListener, resumed in the now-deleted CallFromLoadThread() override.
  void LoadBossSceneScriptsInThread(Vec<Rc<StgEnemyBossSceneData>> *listStepData) {}
};

//*******************************************************************
// StgEnemyObject
//*******************************************************************
class StgEnemyObject : public DxScriptSpriteObject2D, public StgMoveObject, public StgIntersectionObject {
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

  virtual void Clone(DxScriptObjectBase *src);

  virtual void Work();
  virtual void Activate();
  virtual void Intersect(StgIntersectionTarget *ownTarget, StgIntersectionTarget *otherTarget);

  virtual void ClearEnemyObject() { ClearIntersectionRelativeTarget(); }

  virtual void RegistIntersectionTarget();

  // Was `SetX(double)`/`SetY(double)` with no `override` - same genuine pre-existing bug as
  // StgPlayerObject's equivalent (see its class comment, Common/StgPlayer.hpp): a `double`
  // parameter doesn't actually override the base DxScriptRenderObject::SetX/SetY (which take
  // `float`), so calling through a base pointer - as Common/StgInterop.cpp's generic
  // Stg_Object_SetX/SetY does - would silently desync position (movement) from position_
  // (render). Retyped to `float` + `override`.
  void SetX(float x) override {
    position[0] = x;
    DxScriptRenderObject::SetX(x);
  }

  void SetY(float y) override {
    position[1] = y;
    DxScriptRenderObject::SetY(y);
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

  virtual void Clone(DxScriptObjectBase *src);
};

//*******************************************************************
// StgEnemyBossSceneObject
//*******************************************************************
class StgEnemyBossSceneObject : public DxScriptObjectBase, public StgObjectBase {
private:
  bool bScriptsLoaded_;
  bool bEnableUnloadCache_;

  int dataStep_;
  int dataIndex_;
  Rc<StgEnemyBossSceneData> activeData_;
  Vec<Vec<Rc<StgEnemyBossSceneData>>> listData_;

  void _WaitForStepLoad(int iStep);
  bool _NextScript();

public:
  StgEnemyBossSceneObject(StgStageController *stageController);
  ~StgEnemyBossSceneObject();

  virtual void Clone(DxScriptObjectBase *src);

  virtual void Work();
  virtual void Activate();

  virtual void Render() {}

  virtual void SetRenderState() {}

  void AddData(int step, Rc<StgEnemyBossSceneData> data);

  Rc<StgEnemyBossSceneData> GetActiveData() { return activeData_; }

  void LoadAllScriptInThread();

  void SetUnloadCache(bool b) { bEnableUnloadCache_ = b; }

  size_t GetRemainStepCount();
  size_t GetActiveStepLifeCount();
  double GetActiveStepTotalMaxLife();
  double GetActiveStepTotalLife();
  double GetActiveStepLife(size_t index);
  Vec<double> GetActiveStepLifeRateList();

  int GetDataStep() { return dataStep_; }

  int GetDataIndex() { return dataIndex_; }

  void AddPlayerShootDownCount();
  void AddPlayerSpellCount();
};

class StgEnemyBossSceneData {
  friend StgEnemyManager;

private:
  std::atomic<bool> bLoad_;

  String path_;
  Weak<ManagedScript> ptrScript_;

  std::weak_ptr<StgEnemyBossSceneObject> objBossSceneParent_;

  Vec<double> listLife_;
  Vec<Rc<StgEnemyBossObject>> listEnemyObject_;
  int countCreate_; // The maximum amount of bosses allowed in listEnemyObject_
  bool bReadyNext_;

  int64_t scoreSpell_;

  bool bSpell_;              // Currently a spell?
  bool bLastSpell_;          // Last spell? (th8-style)
  bool bDurable_;            // Survival spell
  bool bRequireAllShotdown_; // End the step only when all boss objects are dead?

  int timerSpellOrg_;        // Original timer
  int timerSpell_;           // Current timer
  int countPlayerShootDown_; // Player death count
  int countPlayerSpell_;     // Player bomb count

public:
  StgEnemyBossSceneData();

  virtual ~StgEnemyBossSceneData() {}

  void LoadSceneEvents(StgStageController *stageController);

  bool IsLoad() { return bLoad_; }

  String &GetPath() { return path_; }

  void SetPath(const String &path) { path_ = path; }

  void SetParent(Rc<StgEnemyBossSceneObject> parent) { objBossSceneParent_ = parent; }

  Weak<ManagedScript> GetScriptPointer() { return ptrScript_; }

  void SetScriptPointer(Weak<ManagedScript> id) { ptrScript_ = id; }

  Vec<double> &GetLifeList() { return listLife_; }

  void SetLifeList(Vec<double> &list) { listLife_ = list; }

  Vec<Rc<StgEnemyBossObject>> &GetEnemyObjectList() { return listEnemyObject_; }

  void SetEnemyObjectList(Vec<Rc<StgEnemyBossObject>> &list) { listEnemyObject_ = list; }

  int GetEnemyBossIdInCreate();

  bool IsReadyNext() { return bReadyNext_; }

  void SetReadyNext() { bReadyNext_ = true; }

  int64_t GetCurrentSpellScore();

  int64_t GetSpellScore() { return scoreSpell_; }

  void SetSpellScore(int64_t score) { scoreSpell_ = score; }

  int GetSpellTimer() { return timerSpell_; }

  void SetSpellTimer(int timer) { timerSpell_ = timer; }

  int GetOriginalSpellTimer() { return timerSpellOrg_; }

  void SetOriginalSpellTimer(int timer) {
    timerSpellOrg_ = timer;
    timerSpell_ = timer;
  }

  bool IsSpellCard() { return bSpell_; }

  void SetSpellCard(bool b) { bSpell_ = b; }

  bool IsLastSpell() { return bLastSpell_; }

  void SetLastSpell(bool b) { bLastSpell_ = b; }

  bool IsDurable() { return bDurable_; }

  void SetDurable(bool b) { bDurable_ = b; }

  bool IsRequireAllDown() { return bRequireAllShotdown_; }

  void SetRequireAllDown(bool b) { bRequireAllShotdown_ = b; }

  void AddPlayerShootDownCount() { countPlayerShootDown_++; }

  int GetPlayerShootDownCount() { return countPlayerShootDown_; }

  void AddPlayerSpellCount() { countPlayerSpell_++; }

  int GetPlayerSpellCount() { return countPlayerSpell_; }
};