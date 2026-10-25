#include "StgHarness.hpp"

void StgHarness::initialize() {
  if (mStage) return;

  mStage = std::make_unique<StgStageController>();
}

void StgHarness::tick() {
  if (!mStage) return;

  mStage->Work();
  mStage->CollectRenderObjects();
}
