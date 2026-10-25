#pragma once

#include "../Graphics/FrameRenderer.hpp"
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
  Rc<StgSystemInformation> infoSystem_;

  Box<ScriptEngineCache> scriptEngineCache_;
  Box<ScriptCommonDataManager> commonDataManager_;

  Box<StgEndScene> endScene_;
  Box<StgReplaySaveScene> replaySaveScene_;

  Box<StgStageController> stageController_;
  Box<StgPackageController> packageController_;

  Box<StgControlScriptInformation> infoControlScript_;

  bool bPrevWindowFocused_;

  virtual void DoEnd() = 0;
  virtual void DoRetry() = 0;
  void _ControlScene();

  void _ResetSystem();

public:
  StgSystemController();
  ~StgSystemController();

  void Initialize(Rc<StgSystemInformation> infoSystem);
  void Start(Rc<ScriptInformation> infoPlayer, Rc<ReplayInformation> infoReplay);

  void Work();
  void Render();

  void RenderScriptObject();
  void RenderScriptObject(RenderLayer layer);

  // Replaces StgSystemInformation::SetInvalidRenderPriority/GetInvalidRenderPriorityMin/Max - the
  // old scheme was a single global numeric window ("this priority band is invisible"); the layer
  // scheme has no single global numeric space, so this targets a specific layer's sub-layer
  // range directly. Judgment call: the script-facing SetInvalidRenderPriorityA1 (StgControlScript)
  // targets RenderLayer::World, since that's where the old StgFrame priority band lived.
  void SetSubLayerVisible(RenderLayer layer, u16 subLayerMin, u16 subLayerMax, bool visible);
  void ClearSubLayerVisibility(RenderLayer layer);

  bool CheckMeshAndClearZBuffer(DxScriptRenderObject *obj);

  static StgSystemController *GetBase() { return base_; }

  Rc<StgSystemInformation> GetSystemInformation() { return infoSystem_; }

  StgStageController *GetStageController() { return stageController_.get(); }

  StgPackageController *GetPackageController() { return packageController_.get(); }

  StgControlScriptInformation *GetControlScriptInformation() { return infoControlScript_.get(); }

  ScriptEngineCache *GetScriptEngineCache() { return scriptEngineCache_.get(); }

  ScriptCommonDataManager *GetCommonDataManager() { return commonDataManager_.get(); }

  void StartStgScene(Rc<StgStageInformation> infoStage, Rc<ReplayInformation::StageData> replayStageData);
  void StartStgScene(Rc<StgStageStartData> startData);

  void TransStgEndScene();
  void TransReplaySaveScene();

  Rc<ReplayInformation> CreateReplayInformation();
  void TerminateScriptAll();
  Vec<Weak<ScriptManager>> GetScriptManagers();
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

  String pathPauseScript_;
  String pathEndSceneScript_;
  String pathReplaySaveSceneScript_;

  std::list<String> listError_;
  Rc<ScriptInformation> infoMain_;
  Rc<ReplayInformation> infoReplayActive_;

  BTreeSet<int16_t> listReplayTargetKey_;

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

  void SetError(const String &error) { listError_.push_back(error); }

  String GetErrorMessage();

  String &GetPauseScriptPath() { return pathPauseScript_; }

  void SetPauseScriptPath(const String &path) { pathPauseScript_ = path; }

  String &GetEndSceneScriptPath() { return pathEndSceneScript_; }

  void SetEndSceneScriptPath(const String &path) { pathEndSceneScript_ = path; }

  String &GetReplaySaveSceneScriptPath() { return pathReplaySaveSceneScript_; }

  void SetReplaySaveSceneScriptPath(const String &path) { pathReplaySaveSceneScript_ = path; }

  Rc<ScriptInformation> GetMainScriptInformation() { return infoMain_; }

  void SetMainScriptInformation(Rc<ScriptInformation> info) { infoMain_ = info; }

  Rc<ReplayInformation> GetActiveReplayInformation() { return infoReplayActive_; }

  void SetActiveReplayInformation(Rc<ReplayInformation> info) { infoReplayActive_ = info; }

  void AddReplayTargetKey(int16_t id) { listReplayTargetKey_.insert(id); }

  BTreeSet<int16_t> &GetReplayTargetKeyList() { return listReplayTargetKey_; }
};