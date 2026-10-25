#include "StgHarness.hpp"

void StgHarness::initialize() {
  if (mSystemController) return; // idempotent, matches AssetRegistry::initialize()'s precedent

  mSystemInfo = std::make_shared<StgSystemInformation>();

  // Dummy, non-null ScriptInformation - StgStageController::Initialize()'s replay/rand-seed
  // bookkeeping (unconditional, even with bLoadScripts=false) reads .pathScript_/.id_ off both
  // the system's and the stage's "main script info" unconditionally, regardless of whether any
  // script actually loads. Nothing else reads these paths, since bLoadScripts=false skips every
  // real script-load call site.
  Rc<ScriptInformation> dummyMainInfo(new ScriptInformation());
  mSystemInfo->SetMainScriptInformation(dummyMainInfo);

  mSystemController = std::make_unique<HarnessSystemController>();
  mSystemController->Initialize(mSystemInfo);

  Rc<StgStageStartData> startData(new StgStageStartData());
  startData->infoStage_.reset(new StgStageInformation());
  startData->infoStage_->SetMainScriptInformation(dummyMainInfo);

  mSystemController->startHarnessStage(startData);
}

void StgHarness::tick() {
  StgStageController *stageController = stage();
  if (!stageController) return;

  stageController->WorkMinimal();
  mSystemController->RenderScriptObject();
}
