#pragma once

#include "StgCommon.hpp"
#include "StgEnemy.hpp"
#include "StgIntersection.hpp"
#include "StgItem.hpp"
#include "StgPlayer.hpp"
#include "StgShot.hpp"
#include "StgStageScript.hpp"
#include "StgUserExtendScene.hpp"

class StgStageInformation;
struct StgStageStartData;
class PseudoSlowInformation;

//*******************************************************************
// StgStageController
//*******************************************************************
class StgStageController {
private:
  StgSystemController *systemController_;
  Rc<StgSystemInformation> infoSystem_;

  Rc<StgStageInformation> infoStage_;
  PseudoSlowInformation *infoSlow_;
  // Owns what infoSlow_ points to - EFpsController (the old central per-frame FPS-throttle
  // ticker that used to own this) doesn't exist post-migration, and the only reader
  // (GetSlowInformation(), via StgStageScript's pseudo-slow-motion script bindings) doesn't need
  // central ticking, so direct ownership is enough. See Initialize().
  Box<PseudoSlowInformation> slowStorage_;

  Rc<StgPauseScene> pauseManager_;
  // KeyReplayManager (input-recording for stage replays) is gone - referenced throughout this
  // file and StgControlScript.cpp, but the class itself is declared nowhere in the repo (a
  // genuinely missing type, not just a dead call site - grepped, zero hits). Replay recording is
  // an entire, separately-scoped missing subsystem; stubbed out here rather than guessed at.
  Rc<StgStageScriptObjectManager> objectManagerMain_;
  Rc<StgStageScriptManager> scriptManager_;

  Box<StgEnemyManager> enemyManager_;
  Box<StgShotManager> shotManager_;
  Box<StgItemManager> itemManager_;
  Box<StgIntersectionManager> intersectionManager_;

  void _SetupReplayTargetCommonDataArea(Rc<ManagedScript> pScript);

public:
  StgStageController(StgSystemController *systemController);
  virtual ~StgStageController();

  // bLoadScripts=false skips loading/starting the system/player/main/background old-VM scripts
  // (StgStageScriptManager::LoadScript/StartScript) - every manager (enemy/shot/item/
  // intersection) is still constructed either way. Used by the VM-free harness (Common/
  // StgHarness.hpp) so shots/enemies/items/player can be driven directly via the new .NET
  // interop instead.
  void Initialize(Rc<StgStageStartData> startData, bool bLoadScripts = true);
  void CloseScene();

  void Work();
  // VM-free per-frame tick for the harness (Common/StgHarness.hpp) - runs the same object-
  // lifecycle/movement/collision work Work() does, minus the input/pause/retry/replay/old-VM-
  // script handling that's meaningless without a real SystemController driving scenes/scripts.
  void WorkMinimal();
  void Render();

  void RenderToTransitionTexture();

  StgSystemController *GetSystemController() { return systemController_; }

  Rc<StgSystemInformation> GetSystemInformation() { return infoSystem_; }

  Rc<StgStageInformation> GetStageInformation() { return infoStage_; }

  PseudoSlowInformation *GetSlowInformation() { return infoSlow_; }

  Rc<StgPauseScene> GetPauseManager() { return pauseManager_; }

  Rc<StgStageScriptObjectManager> GetMainObjectManager() { return objectManagerMain_; }

  Rc<StgStageScriptManager> GetScriptManager() { return scriptManager_; }

  StgEnemyManager *GetEnemyManager() { return enemyManager_.get(); }

  StgShotManager *GetShotManager() { return shotManager_.get(); }

  StgItemManager *GetItemManager() { return itemManager_.get(); }

  StgIntersectionManager *GetIntersectionManager() { return intersectionManager_.get(); }

  Rc<DxScriptObjectBase> GetMainRenderObject(int idObject) { return objectManagerMain_->GetObject(idObject); }

  Rc<StgPlayerObject> GetPlayerObject() { return objectManagerMain_->GetPlayerObject(); }
};

//*******************************************************************
// StgStageInformation
//*******************************************************************
class StgStageInformation {
public:
  enum {
    RESULT_UNKNOWN,
    RESULT_BREAK_OFF,
    RESULT_PLAYER_DOWN,
    RESULT_CLEARED,
  };

private:
  bool bEndStg_;
  bool bPause_;
  bool bReplay_;
  uint32_t frame_;
  int stageIndex_;

  Rc<ScriptInformation> infoMainScript_;
  Rc<ScriptInformation> infoPlayerScript_;
  Rc<StgPlayerInformation> infoPlayerObject_;
  Rc<ReplayInformation::StageData> replayStageData_;
  irect rcStgFrame_;
  // priMinStgFrame_/priMaxStgFrame_/priCameraFocusPermit_ are gone: RenderLayer::World IS the
  // STG-frame band now (no more numeric range to track), and RenderLayer::Stage already ignores
  // the 2D camera by construction, subsuming what priCameraFocusPermit_ used to gate.
  u16 subLayerShotObject_;
  u16 subLayerItemObject_;
  irect rcShotAutoDeleteClipOffset_;
  irect rcShotAutoDeleteClip_;

  Rc<RandProvider> rand_;
  int64_t score_;
  int64_t graze_;
  int64_t point_;

  int result_;

  uint64_t timeStart_;

public:
  StgStageInformation();
  virtual ~StgStageInformation();

  bool IsEnd() { return bEndStg_; }

  void SetEnd() { bEndStg_ = true; }

  bool IsPause() { return bPause_; }

  void SetPause(bool bPause) { bPause_ = bPause; }

  bool IsReplay() { return bReplay_; }

  void SetReplay(bool bReplay) { bReplay_ = bReplay; }

  uint32_t GetCurrentFrame() { return frame_; }

  void AdvanceFrame() { frame_++; }

  int GetStageIndex() { return stageIndex_; }

  void SetStageIndex(int index) { stageIndex_ = index; }

  Rc<ScriptInformation> GetMainScriptInformation() { return infoMainScript_; }

  void SetMainScriptInformation(Rc<ScriptInformation> info) { infoMainScript_ = info; }

  Rc<ScriptInformation> GetPlayerScriptInformation() { return infoPlayerScript_; }

  void SetPlayerScriptInformation(Rc<ScriptInformation> info) { infoPlayerScript_ = info; }

  Rc<StgPlayerInformation> GetPlayerObjectInformation() { return infoPlayerObject_; }

  void SetPlayerObjectInformation(Rc<StgPlayerInformation> info) { infoPlayerObject_ = info; }

  Rc<ReplayInformation::StageData> GetReplayData() { return replayStageData_; }

  void SetReplayData(Rc<ReplayInformation::StageData> data) { replayStageData_ = data; }

  irect *GetStgFrameRect() { return &rcStgFrame_; }

  void SetStgFrameRect(const irect &rect, bool bUpdateFocusResetValue = true);

  u16 GetShotObjectSubLayer() { return subLayerShotObject_; }

  void SetShotObjectSubLayer(u16 subLayer) { subLayerShotObject_ = subLayer; }

  u16 GetItemObjectSubLayer() { return subLayerItemObject_; }

  void SetItemObjectSubLayer(u16 subLayer) { subLayerItemObject_ = subLayer; }

  Rc<RandProvider> GetRandProvider() { return rand_; }

  // void SetRandProviderSeed(int seed) { rand_->Initialize(seed); }
  int64_t GetScore() { return score_; }

  void SetScore(int64_t score) { score_ = score; }

  void AddScore(int64_t inc) { score_ += inc; }

  int64_t GetGraze() { return graze_; }

  void SetGraze(int64_t graze) { graze_ = graze; }

  void AddGraze(int64_t inc) { graze_ += inc; }

  int64_t GetPoint() { return point_; }

  void SetPoint(int64_t point) { point_ = point; }

  void AddPoint(int64_t inc) { point_ += inc; }

  int GetResult() { return result_; }

  void SetResult(int result) { result_ = result; }

  uint64_t GetStageStartTime() { return timeStart_; }

  void SetStageStartTime(uint64_t time) { timeStart_ = time; }
};

//*******************************************************************
// StgStageStartData
//*******************************************************************
struct StgStageStartData {
  Rc<StgStageInformation> infoStage_;
  Rc<ReplayInformation::StageData> replayStageData_;
  Rc<StgStageInformation> prevStageInfo_;
  Rc<StgPlayerInformation> prevPlayerInfo_;
};

//*******************************************************************
// PseudoSlowInformation
//*******************************************************************
class PseudoSlowInformation {
public:
  struct SlowData {
    uint32_t fps = 60;
  };

  enum {
    OWNER_PLAYER = 0,
    OWNER_ENEMY,
    TARGET_ALL,
  };

private:
  int current_;
  BTreeMap<int, SlowData> mapDataPlayer_;
  BTreeMap<int, SlowData> mapDataEnemy_;
  BTreeMap<int, bool> mapValid_;

public:
  PseudoSlowInformation() { current_ = 0; }

  virtual ~PseudoSlowInformation() {}

  virtual uint32_t GetFps();

  bool IsValidFrame(int target);
  void Next();

  void AddSlow(uint32_t fps, int owner, int target);
  void RemoveSlow(int owner, int target);
};