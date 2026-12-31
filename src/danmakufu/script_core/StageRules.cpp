#include "danmakufu/script_core/StageRules.hpp"

#include "danmakufu/core/Log.hpp"

using namespace danmakufu;

void StageRules::startReplay(IStageHost &host, StageReplay *replay) {
  if (!replay) return;

  // Either way the keys read as free until the first stage frame, so the start does not depend on what the player was holding.
  if (replay->isRecorded()) {
    replay->playing = true;
    host.setRandSeed(replay->seed);
    host.replayPlay(replay->keys);
  } else {
    // Re-seeding with its own seed makes the sequence start from the same state it will have on playback
    replay->seed = host.randSeed();
    host.setRandSeed(replay->seed);
    host.replayRecord();
  }
}

Option<StageState> StageRules::startState(StageReplay *replay, const Option<StageState> &carry) {
  if (!replay) return carry;
  if (!replay->playing) replay->start = carry;
  return replay->start;
}

void StageRules::setPaused(const bool paused) {
  if (mHeld) return; // a held stage stays frozen until it is closed or continued
  if (paused && (isFinished() || isReplay())) return;
  mPaused = paused;
  mHost.setFrozen(paused);
}

void StageRules::clearSlow() {
  mSlowFps = 60;
  mSlowAccum = 0;
  if (mSlowFrozen) {
    mHost.setSlowSkip(false);
    mSlowFrozen = false;
  }
}

void StageRules::setSlow(const i32 fps) {
  mSlowFps = fps;
  mSlowAccum = 0;
}

bool StageRules::skipSlowFrame() {
  // A slow stage lets only `fps` frames in every sixty through; on the others nothing of it advances, native objects included
  if (mSlowFps < 60 && mSlowFps > 0) {
    mSlowAccum += mSlowFps;
    if (mSlowAccum < 60) {
      if (!mSlowFrozen) {
        mHost.setSlowSkip(true);
        mSlowFrozen = true;
      }
      return true;
    }
    mSlowAccum -= 60;
  }
  if (mSlowFrozen) {
    mHost.setSlowSkip(false);
    mSlowFrozen = false;
  }
  return false;
}

StageAction StageRules::beginFrame() {
  if (isFinished() || mPaused || skipSlowFrame()) return StageAction::Nothing;
  if (mHost.stageClosed()) return finish(mHost.playerIsOut() ? StageResult::PlayerDown : StageResult::Cleared);

  ++mFrames;
  return StageAction::RunFrame;
}

StageAction StageRules::endFrame() {
  if (isFinished()) return StageAction::Nothing; // (a task ended the stage)

  if (mTrace) {
    mTrace->sample(mHost.traceFrame(mFrames));
    if (mTrace->frameLimitReached()) {
      return finish(StageResult::BrokenOff);
    }
  }

  if (mHost.scriptDone() && mEndFrames < 0) {
    DNH_LOG_INFO("[StageRun] all tasks finished");
    mEndFrames = 0;
  }

  const bool out = mHost.playerIsOut();
  if (out && mGameOverDelay > 0) {
    // Game over with a delay: the stage and its script go on for a while (the script ends the stage when it has shown what it wants)
    if (mOutFrames == 0) DNH_LOG_INFO("[StageRun] player is out, the stage goes on for {} frames", mGameOverDelay);
    return ++mOutFrames >= mGameOverDelay ? finish(StageResult::PlayerDown) : StageAction::Nothing;
  }
  if (out && mHoldWhenOver) {
    // Held at once, the script's tasks as they are: a continue carries on from this very frame
    return finish(StageResult::PlayerDown);
  }

  if (mEndFrames >= 0) {
    ++mEndFrames;
    if (mEndFrames >= END_DELAY_FRAMES || out) {
      return finish(out ? StageResult::PlayerDown : StageResult::Cleared);
    }
  } else if (out) {
    // Game over: let the shots clear for a moment, then leave.
    DNH_LOG_INFO("[StageRun] player is out");
    mEndFrames = 0;
    return StageAction::CutScript;
  }
  return StageAction::Nothing;
}

StageAction StageRules::terminate() {
  if (mHeld) return close();
  if (isFinished()) return StageAction::Nothing;
  const bool hold = mHoldWhenOver;
  mHoldWhenOver = false; // an end asked for is not held
  const StageAction action = finish(StageResult::BrokenOff);
  mHoldWhenOver = hold;
  return action;
}

StageAction StageRules::close() {
  if (!mHeld) return StageAction::Nothing;
  mHeld = false;
  mHost.setFrozen(false);
  return StageAction::TearDown;
}

bool StageRules::continueStage(const double lives) {
  if (!mHeld || mResult != StageResult::PlayerDown || isReplay()) return false;
  if (!mHost.continuePlayer(lives)) return false;

  DNH_LOG_INFO("[StageRun] continued at frame {} with {} lives", mFrames, lives);
  mHeld = false;
  mResult = StageResult::Running;
  mEndState.reset();
  mEndFrames = -1;
  mOutFrames = 0;
  ++mContinues;
  if (mReplay) mReplay->continued = true; // its keys stopped at the game over
  mHost.setFrozen(false);
  return true;
}

StageAction StageRules::finish(const StageResult result) {
  mResult = result;
  mEndState = mHost.state(); // before the stage is torn down
  if (mTrace) (void)mTrace->complete(result, mHost.score(), mHost.graze()); // before the stage state is torn down
  DNH_LOG_INFO(
    "[StageRun] finished: {}, frame {}, score {}, graze {}{}", stageResultName(result), mFrames, mHost.score(), mHost.graze(),
    isReplay() ? " (replay)" : ""
  );

  if (mReplay && !mReplay->continued) { // (a continued one stopped recording at its first game over)
    if (!mReplay->playing) { // a recording: keep what was pressed and how it ended
      mReplay->keys = mHost.replayRecorded();
      mReplay->programs = mHost.replayPrograms();
      mReplay->score = mHost.score();
    }
    mHost.replayStop();
  }

  clearSlow();
  setPaused(false);
  if (mHoldWhenOver) {
    // Held: frozen with everything on screen, until close() (or a continue)
    mHeld = true;
    mHost.setFrozen(true);
    return StageAction::Nothing;
  }
  return StageAction::TearDown;
}

bool StageRules::beginRelease() {
  // a held stage was never torn down: it is now, as close() would
  const bool reset = mHeld && mResetStageOnFinish;
  mHeld = false;
  if (!isFinished()) mEndState = mHost.state();
  clearSlow();
  setPaused(false);
  return reset;
}

void StageRules::endRelease() {
  if (mResult != StageResult::Running) return;
  mResult = StageResult::BrokenOff;
  if (mTrace) (void)mTrace->complete(mResult, mHost.score(), mHost.graze());
  if (mReplay) mHost.replayStop();
}
