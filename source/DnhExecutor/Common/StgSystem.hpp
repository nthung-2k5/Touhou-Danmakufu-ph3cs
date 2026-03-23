#pragma once

#include "../../GcLib/pch.h"

#include "StgCommon.hpp"
#include "StgCommonData.hpp"
#include "StgEnemy.hpp"
#include "StgIntersection.hpp"
#include "StgItem.hpp"
#include "StgPackageController.hpp"
#include "StgPlayer.hpp"
#include "StgShot.hpp"
#include "StgStageController.hpp"
#include "StgStageScript.hpp"
#include "StgUserExtendScene.hpp"

class StgSystemInformation;
//*******************************************************************
// StgSystemController
//*******************************************************************
class StgSystemController : public TaskBase {
  static StgSystemController *base_;

public:
  enum {
    TASK_PRI_WORK = 4,
    TASK_PRI_RENDER = 4,
  };

protected:
  std::shared_ptr<StgSystemInformation> infoSystem_;

  unique_ptr<ScriptEngineCache> scriptEngineCache_;
  unique_ptr<ScriptCommonDataManager> commonDataManager_;

  unique_ptr<StgEndScene> endScene_;
  unique_ptr<StgReplaySaveScene> replaySaveScene_;

  unique_ptr<StgStageController> stageController_;
  unique_ptr<StgPackageController> packageController_;

  unique_ptr<StgControlScriptInformation> infoControlScript_;

  bool bPrevWindowFocused_;

  virtual void DoEnd() = 0;
  virtual void DoRetry() = 0;
  void _ControlScene();

  void _ResetSystem();

public:
  StgSystemController();
  ~StgSystemController();

  void Initialize(std::shared_ptr<StgSystemInformation> infoSystem);
  void Start(std::shared_ptr<ScriptInformation> infoPlayer, std::shared_ptr<ReplayInformation> infoReplay);

  void Work();
  void Render();

  void RenderScriptObject();
  void RenderScriptObject(int priMin, int priMax);

  bool CheckMeshAndClearZBuffer(DxScriptRenderObject *obj);

  static StgSystemController *GetBase() { return base_; }

  std::shared_ptr<StgSystemInformation> GetSystemInformation() { return infoSystem_; }

  StgStageController *GetStageController() { return stageController_.get(); }
  StgPackageController *GetPackageController() { return packageController_.get(); }

  StgControlScriptInformation *GetControlScriptInformation() { return infoControlScript_.get(); }

  ScriptEngineCache *GetScriptEngineCache() { return scriptEngineCache_.get(); }
  ScriptCommonDataManager *GetCommonDataManager() { return commonDataManager_.get(); }

  void StartStgScene(std::shared_ptr<StgStageInformation> infoStage,
                     std::shared_ptr<ReplayInformation::StageData> replayStageData);
  void StartStgScene(std::shared_ptr<StgStageStartData> startData);

  void TransStgEndScene();
  void TransReplaySaveScene();

  std::shared_ptr<ReplayInformation> CreateReplayInformation();
  void TerminateScriptAll();
  std::vector<weak_ptr<ScriptManager>> GetScriptManagers();
};

//*******************************************************************
// StgSystemInformation
//*******************************************************************
class StgSystemInformation {
public:
  enum {
    SCENE_NULL,
    SCENE_PACKAGE_CONTROL,
    SCENE_STG,
    SCENE_REPLAY_SAVE,
    SCENE_END,
  };

private:
  int scene_;
  bool bEndStg_;
  bool bRetry_;

  std::wstring pathPauseScript_;
  std::wstring pathEndSceneScript_;
  std::wstring pathReplaySaveSceneScript_;

  std::list<std::wstring> listError_;
  std::shared_ptr<ScriptInformation> infoMain_;
  std::shared_ptr<ReplayInformation> infoReplayActive_;

  int invalidPriMin_;
  int invalidPriMax_;
  std::set<int16_t> listReplayTargetKey_;

public:
  StgSystemInformation();
  virtual ~StgSystemInformation();

  bool IsPackageMode();
  void ResetRetry();
  int GetScene() { return scene_; }
  void SetScene(int scene) { scene_ = scene; }
  bool IsStgEnd() { return bEndStg_; }
  void SetStgEnd() { bEndStg_ = true; }
  bool IsRetry() { return bRetry_; }
  void SetRetry() { bRetry_ = true; }
  bool IsError() { return listError_.size() > 0; }
  void SetError(const std::wstring &error) { listError_.push_back(error); }
  std::wstring GetErrorMessage();

  std::wstring &GetPauseScriptPath() { return pathPauseScript_; }
  void SetPauseScriptPath(const std::wstring &path) { pathPauseScript_ = path; }
  std::wstring &GetEndSceneScriptPath() { return pathEndSceneScript_; }
  void SetEndSceneScriptPath(const std::wstring &path) { pathEndSceneScript_ = path; }
  std::wstring &GetReplaySaveSceneScriptPath() { return pathReplaySaveSceneScript_; }
  void SetReplaySaveSceneScriptPath(const std::wstring &path) { pathReplaySaveSceneScript_ = path; }

  std::shared_ptr<ScriptInformation> GetMainScriptInformation() { return infoMain_; }
  void SetMainScriptInformation(std::shared_ptr<ScriptInformation> info) { infoMain_ = info; }

  std::shared_ptr<ReplayInformation> GetActiveReplayInformation() { return infoReplayActive_; }
  void SetActiveReplayInformation(std::shared_ptr<ReplayInformation> info) { infoReplayActive_ = info; }

  void SetInvalidRenderPriority(int priMin, int priMax);
  int GetInvalidRenderPriorityMin() { return invalidPriMin_; }
  int GetInvalidRenderPriorityMax() { return invalidPriMax_; }

  void AddReplayTargetKey(int16_t id) { listReplayTargetKey_.insert(id); }
  std::set<int16_t> &GetReplayTargetKeyList() { return listReplayTargetKey_; }
};