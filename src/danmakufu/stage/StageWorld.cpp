#include "danmakufu/stage/StageWorld.hpp"

using namespace danmakufu;
using namespace danmakufu::stage;

void StageWorld::initialize() {
  if (mStage) return;

  mStage = std::make_unique<StageController>(mDecidePlayer);
}

void StageWorld::tick() {
  if (!mStage) return;

  if (!mPaused && !mSlowSkip) mStage->Work();
  mStage->CollectRenderObjects();
}
