#pragma once

#include "../../GcLib/pch.h"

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

  Rc<StgPauseScene> pauseManager_;
  Rc<KeyReplayManager> keyReplayManager_;
  shared_ptr<StgStageScriptObjectManager> objectManagerMain_;
  shared_ptr<StgStageScriptManager> scriptManager_;

  Box<StgEnemyManager> enemyManager_;
  Box<StgShotManager> shotManager_;
  Box<StgItemManager> itemManager_;
  Box<StgIntersectionManager> intersectionManager_;

  void _SetupReplayTargetCommonDataArea(shared_ptr<ManagedScript> pScript);

public:
  StgStageController(StgSystemController *systemController);
  virtual ~StgStageController();

  void Initialize(Rc<StgStageStartData> startData);
  void CloseScene();

  void Work();
  void Render();

  void RenderToTransitionTexture();

  StgSystemController *GetSystemController() { return systemController_; }
  Rc<StgSystemInformation> GetSystemInformation() { return infoSystem_; }

  Rc<StgStageInformation> GetStageInformation() { return infoStage_; }
  PseudoSlowInformation *GetSlowInformation() { return infoSlow_; }

  Rc<StgPauseScene> GetPauseManager() { return pauseManager_; }
  Rc<KeyReplayManager> GetKeyReplayManager() { return keyReplayManager_; }
  shared_ptr<StgStageScriptObjectManager> GetMainObjectManager() { return objectManagerMain_; }
  shared_ptr<StgStageScriptManager> GetScriptManager() { return scriptManager_; }

  StgEnemyManager *GetEnemyManager() { return enemyManager_.get(); }
  StgShotManager *GetShotManager() { return shotManager_.get(); }
  StgItemManager *GetItemManager() { return itemManager_.get(); }
  StgIntersectionManager *GetIntersectionManager() { return intersectionManager_.get(); }

  Rc<DxScriptObjectBase> GetMainRenderObject(int idObject) {
    return objectManagerMain_->GetObject(idObject);
  }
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
  DWORD frame_;
  int stageIndex_;

  Rc<ScriptInformation> infoMainScript_;
  Rc<ScriptInformation> infoPlayerScript_;
  Rc<StgPlayerInformation> infoPlayerObject_;
  Rc<ReplayInformation::StageData> replayStageData_;
  DxRect<LONG> rcStgFrame_;
  int priMinStgFrame_;
  int priMaxStgFrame_;
  int priShotObject_;
  int priItemObject_;
  int priCameraFocusPermit_;
  DxRect<LONG> rcShotAutoDeleteClipOffset_;
  DxRect<LONG> rcShotAutoDeleteClip_;

  shared_ptr<RandProvider> rand_;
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
  DWORD GetCurrentFrame() { return frame_; }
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

  DxRect<LONG> *GetStgFrameRect() { return &rcStgFrame_; }
  void SetStgFrameRect(const DxRect<LONG> &rect, bool bUpdateFocusResetValue = true);
  int GetStgFrameMinPriority() { return priMinStgFrame_; }
  void SetStgFrameMinPriority(int pri) { priMinStgFrame_ = pri; }
  int GetStgFrameMaxPriority() { return priMaxStgFrame_; }
  void SetStgFrameMaxPriority(int pri) { priMaxStgFrame_ = pri; }
  int GetShotObjectPriority() { return priShotObject_; }
  void SetShotObjectPriority(int pri) { priShotObject_ = pri; }
  int GetItemObjectPriority() { return priItemObject_; }
  void SetItemObjectPriority(int pri) { priItemObject_ = pri; }
  int GetCameraFocusPermitPriority() { return priCameraFocusPermit_; }
  void SetCameraFocusPermitPriority(int pri) { priCameraFocusPermit_ = pri; }

  shared_ptr<RandProvider> GetRandProvider() { return rand_; }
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
class PseudoSlowInformation : public gstd::FpsControlObject {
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

  virtual uint32_t GetFps() override;

  bool IsValidFrame(int target);
  void Next();

  void AddSlow(uint32_t fps, int owner, int target);
  void RemoveSlow(int owner, int target);
};