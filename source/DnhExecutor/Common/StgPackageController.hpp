#pragma once

#include "../../GcLib/pch.h"

#include "StgCommon.hpp"
#include "StgPackageScript.hpp"

class StgPackageInformation;

//*******************************************************************
// StgPackageController
//*******************************************************************
class StgPackageController {
private:
  StgSystemController *systemController_;

  Rc<StgPackageInformation> infoPackage_;
  shared_ptr<StgPackageScriptManager> scriptManager_;

public:
  StgPackageController(StgSystemController *systemController);
  virtual ~StgPackageController();

  void Initialize();

  void Work();
  void Render();
  void RenderToTransitionTexture();

  StgSystemController *GetSystemController() { return systemController_; }

  Rc<StgPackageInformation> GetPackageInformation() { return infoPackage_; }

  shared_ptr<StgPackageScriptManager> GetScriptManager() { return scriptManager_; }

  DxScriptObjectManager *GetMainObjectManager() { return scriptManager_->GetObjectManager(); }
};

//*******************************************************************
// StgPackageInformation
//*******************************************************************
class StgPackageInformation {
  Rc<StgStageStartData> nextStageStartData_;
  Vec<Rc<StgStageStartData>> listStageData_;

  Rc<ReplayInformation> infoReplay_;
  Rc<ScriptInformation> infoMainScript_;

  uint64_t timeStart_;
  bool bEndPackage_;

public:
  StgPackageInformation();
  virtual ~StgPackageInformation();

  bool IsEnd() { return bEndPackage_; }

  void SetEnd() { bEndPackage_ = true; }

  void InitializeStageData();
  void FinishCurrentStage();

  Rc<StgStageStartData> GetNextStageData() { return nextStageStartData_; }

  void SetNextStageData(Rc<StgStageStartData> data) { nextStageStartData_ = data; }

  Vec<Rc<StgStageStartData>> &GetStageDataList() { return listStageData_; }

  Rc<ReplayInformation> GetReplayInformation() { return infoReplay_; }

  void SetReplayInformation(Rc<ReplayInformation> info) { infoReplay_ = info; }

  Rc<ScriptInformation> GetMainScriptInformation() { return infoMainScript_; }

  void SetMainScriptInformation(Rc<ScriptInformation> info) { infoMainScript_ = info; }

  uint64_t GetPackageStartTime() { return timeStart_; }

  void SetPackageStartTime(uint64_t time) { timeStart_ = time; }
};