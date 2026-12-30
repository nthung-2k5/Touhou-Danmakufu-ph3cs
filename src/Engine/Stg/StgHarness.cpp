#include "Stg/StgHarness.hpp"

void StgHarness::initialize() {
  if (mStage) return;

  mStage = std::make_unique<StgStageController>();
}

void StgHarness::tick() {
  if (!mStage) return;

  if (!mPaused && !mSlowSkip) mStage->Work();
  mStage->CollectRenderObjects();
}
