
#include "StgPackageController.hpp"
#include "StgSystem.hpp"

#include "Core/Log.hpp"

//*******************************************************************
// StgPackageController
//*******************************************************************
StgPackageController::StgPackageController(StgSystemController *systemController) {
  systemController_ = systemController;
  scriptManager_ = nullptr;
}

StgPackageController::~StgPackageController() {}

void StgPackageController::Initialize() {
  infoPackage_.reset(new StgPackageInformation());
  scriptManager_ = Rc<StgPackageScriptManager>(new StgPackageScriptManager(systemController_));

  auto infoSystem = systemController_->GetSystemInformation();
  Rc<ScriptInformation> infoScript = infoSystem->GetMainScriptInformation();
  infoPackage_->SetMainScriptInformation(infoScript);

  // メインスクリプト
  String &pathMainScript = infoScript->pathScript_;
  DNH_LOG_INFO("Package script: [{}]", pathMainScript.c_str());

  auto idScript = scriptManager_->LoadScript(scriptManager_, pathMainScript, StgPackageScript::TYPE_PACKAGE_MAIN);
  scriptManager_->StartScript(idScript);

  infoPackage_->SetPackageStartTime(monotonicNanoseconds());
}

void StgPackageController::Work() {
  scriptManager_->Work();
  // スクリプトが閉じられた場合は再度実行(描画の継ぎ目を目立たなくする)
  // mkm why is this necessary
  if (scriptManager_->HasCloseScriptWork()) scriptManager_->Work();
}

void StgPackageController::Render() {
  // scriptManager_->Render();
}

void StgPackageController::RenderToTransitionTexture() {
  // Same gap as StgStageController::RenderToTransitionTexture (Common/StgStageController.cpp) -
  // fully D3D9 (DirectGraphics/ETextureManager, both gone) with no FrameRenderer equivalent yet.
  // This method has no callers anywhere in the repo currently (unlike its StgStageController
  // sibling, which StgUserExtendScene.cpp/StgSystem.cpp do call) - stubbed for consistency anyway.
  DNH_LOG_WARNING("RenderToTransitionTexture: not yet implemented for the layer-based renderer");
}

//*******************************************************************
// StgPackageInformation
//*******************************************************************
StgPackageInformation::StgPackageInformation() {
  bEndPackage_ = false;
  timeStart_ = 0;
}

StgPackageInformation::~StgPackageInformation() {}

void StgPackageInformation::InitializeStageData() {
  infoReplay_ = nullptr;
  listStageData_.clear();

  nextStageStartData_.reset(new StgStageStartData());
  nextStageStartData_->infoStage_.reset(new StgStageInformation());
}

void StgPackageInformation::FinishCurrentStage() {
  Rc<StgStageStartData> currentStageStartData = nextStageStartData_;
  Rc<StgStageInformation> currentStageInfo = currentStageStartData->infoStage_;
  listStageData_.push_back(currentStageStartData);

  nextStageStartData_.reset(new StgStageStartData());

  nextStageStartData_->infoStage_.reset(new StgStageInformation());
  nextStageStartData_->prevStageInfo_ = currentStageInfo;
  nextStageStartData_->prevPlayerInfo_ = currentStageInfo->GetPlayerObjectInformation();
}