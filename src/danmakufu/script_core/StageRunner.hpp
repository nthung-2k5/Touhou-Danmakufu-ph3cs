#pragma once

#include "danmakufu/script_core/StageRules.hpp"
#include "danmakufu/script_core/TaskScheduler.hpp"

namespace danmakufu {
//****************************************************************************
// StageRunner
//	One stage being played with its tasks in TaskSchedulers: StageRules decides, the runner carries it out. In each frame the framework's
//	tasks (event dispatch, player, HUD ...) run first, then the stage script's.
//	The two schedulers belong to the caller; the runner only ticks and clears them.
//****************************************************************************
class StageRunner {
public:
  static constexpr int END_DELAY_FRAMES = StageRules::END_DELAY_FRAMES;

  // `replay` (optional) is recorded into when empty, played back when recorded; `trace` (optional) samples every frame.
  StageRunner(IStageHost &host, TaskScheduler &framework, TaskScheduler &script, StageReplay *replay = nullptr, StageTrace *trace = nullptr);

  StageRunner(const StageRunner &) = delete;
  StageRunner &operator=(const StageRunner &) = delete;

  // See StageRules::startReplay. The static one is for a caller that has to start the replay before it can create the schedulers.
  void startReplay() { startReplay(mHost, mReplay); }
  static void startReplay(IStageHost &host, StageReplay *replay) { StageRules::startReplay(host, replay); }
  [[nodiscard]] static Option<StageState> startState(StageReplay *replay, const Option<StageState> &carry) {
    return StageRules::startState(replay, carry);
  }

  // One frame. Does nothing once finished or while paused.
  void tick();

  // The rest is StageRules'.
  [[nodiscard]] StageResult result() const { return mRules.result(); }
  [[nodiscard]] bool isFinished() const { return mRules.isFinished(); }
  [[nodiscard]] i32 frames() const { return mRules.frames(); }
  [[nodiscard]] bool isReplay() const { return mRules.isReplay(); }
  [[nodiscard]] bool paused() const { return mRules.paused(); }
  void setPaused(const bool paused) { mRules.setPaused(paused); }
  void setSlow(const i32 fps) { mRules.setSlow(fps); }
  void setGameOverDelay(const i32 frames) { mRules.setGameOverDelay(frames); }
  void setResetStageOnFinish(const bool reset) { mRules.setResetStageOnFinish(reset); }
  void setHoldWhenOver(const bool hold) { mRules.setHoldWhenOver(hold); }
  [[nodiscard]] bool isHeld() const { return mRules.isHeld(); }
  bool continueStage(const double lives) { return mRules.continueStage(lives); }
  [[nodiscard]] i32 continues() const { return mRules.continues(); }
  [[nodiscard]] const Option<StageState> &endState() const { return mRules.endState(); }

  // Tears a held stage down: its scripts stop, the framework goes, and the stage is wiped if asked to. Nothing for a stage not held.
  void close() { carryOut(mRules.close()); }

  // Ends the stage right now (the old TerminateStageScene), and tears it down, held or not.
  void terminate() { carryOut(mRules.terminate()); }

  // Stops everything without a result: the script being dropped mid-stage.
  void release(bool resetStage);

private:
  void carryOut(StageAction action);

  IStageHost &mHost;
  TaskScheduler &mFramework;
  TaskScheduler &mScript;
  StageReplay *mReplay;
  StageRules mRules;
};
} // namespace danmakufu
