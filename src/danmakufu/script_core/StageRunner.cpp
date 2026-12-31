#include "danmakufu/script_core/StageRunner.hpp"

using namespace danmakufu;

StageRunner::StageRunner(
  IStageHost &host, TaskScheduler &framework, TaskScheduler &script, StageReplay *replay, StageTrace *trace
)
    : mHost{host}, mFramework{framework}, mScript{script}, mReplay{replay}, mRules{host, replay, trace} {}

void StageRunner::tick() {
  const StageAction action = mRules.beginFrame();
  if (action != StageAction::RunFrame) {
    carryOut(action);
    return;
  }
  mFramework.tick(); // the player, the HUD ... first, like the original's task priorities
  mScript.tick();
  carryOut(mRules.endFrame());
}

void StageRunner::carryOut(const StageAction action) {
  if (action == StageAction::CutScript) mScript.clear();
  if (action != StageAction::TearDown) return;
  mScript.clear();
  mFramework.clear();
  mHost.stageEnded();
  if (mRules.resetsStage()) mHost.resetStage();
}

void StageRunner::release(const bool resetStage) {
  const bool reset = mRules.beginRelease() || resetStage;
  mScript.clear();
  mFramework.clear();
  mHost.stageEnded();
  mRules.endRelease();
  if (reset) mHost.resetStage();
}
