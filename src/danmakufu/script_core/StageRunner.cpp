#include "danmakufu/script_core/StageRunner.hpp"

#include "danmakufu/core/Log.hpp"

using namespace danmakufu;

StageRunner::StageRunner(
  IStageHost &host, TaskScheduler &framework, TaskScheduler &script, StageReplay *replay, StageTrace *trace
)
    : mHost{host}, mFramework{framework}, mScript{script}, mReplay{replay}, mTrace{trace} {}

void StageRunner::startReplay(IStageHost &host, StageReplay *replay) {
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

Option<StageState> StageRunner::startState(StageReplay *replay, const Option<StageState> &carry) {
  if (!replay) return carry;
  if (!replay->playing) replay->start = carry;
  return replay->start;
}

void StageRunner::setPaused(const bool paused) {
  if (mHeld) return; // a held stage stays frozen until it is closed or continued
  if (paused && (isFinished() || isReplay())) return;
  mPaused = paused;
  mHost.setFrozen(paused);
}

void StageRunner::clearSlow() {
  mSlowFps = 60;
  mSlowAccum = 0;
  if (mSlowFrozen) {
    mHost.setSlowSkip(false);
    mSlowFrozen = false;
  }
}

void StageRunner::setSlow(const i32 fps) {
  mSlowFps = fps;
  mSlowAccum = 0;
}

void StageRunner::tick() {
  if (isFinished() || mPaused) return;

  // A slow stage lets only `fps` frames in every sixty through; on the others nothing of it advances, native objects included
  if (mSlowFps < 60 && mSlowFps > 0) {
    mSlowAccum += mSlowFps;
    if (mSlowAccum < 60) {
      if (!mSlowFrozen) {
        mHost.setSlowSkip(true);
        mSlowFrozen = true;
      }
      return;
    }
    mSlowAccum -= 60;
  }
  if (mSlowFrozen) {
    mHost.setSlowSkip(false);
    mSlowFrozen = false;
  }

  if (mHost.stageClosed()) {
    finish(mHost.playerIsOut() ? StageResult::PlayerDown : StageResult::Cleared);
    return;
  }

  ++mFrames;
  mFramework.tick(); // the player, the HUD ... first, like the original's task priorities
  mScript.tick();

  if (mTrace) {
    mTrace->sample(mHost.traceFrame(mFrames));
    if (mTrace->frameLimitReached()) {
      finish(StageResult::BrokenOff);
      return;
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
    if (++mOutFrames >= mGameOverDelay) finish(StageResult::PlayerDown);
    return;
  }
  if (out && mHoldWhenOver) {
    // Held at once, the script's tasks as they are: a continue carries on from this very frame
    finish(StageResult::PlayerDown);
    return;
  }

  if (mEndFrames >= 0) {
    ++mEndFrames;
    if (mEndFrames >= END_DELAY_FRAMES || out) {
      finish(out ? StageResult::PlayerDown : StageResult::Cleared);
    }
  } else if (out) {
    // Game over: let the shots clear for a moment, then leave.
    DNH_LOG_INFO("[StageRun] player is out");
    mScript.clear();
    mEndFrames = 0;
  }
}

void StageRunner::terminate() {
  if (mHeld) {
    close();
    return;
  }
  if (isFinished()) return;
  const bool hold = mHoldWhenOver;
  mHoldWhenOver = false; // an end asked for is not held
  finish(StageResult::BrokenOff);
  mHoldWhenOver = hold;
}

void StageRunner::close() {
  if (!mHeld) return;
  mHeld = false;
  mHost.setFrozen(false);
  tearDown(mResetStageOnFinish);
}

bool StageRunner::continueStage(const double lives) {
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

void StageRunner::tearDown(const bool resetStage) {
  mScript.clear();
  mFramework.clear();
  mHost.stageEnded();
  if (resetStage) mHost.resetStage();
}

void StageRunner::finish(const StageResult result) {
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
    return;
  }
  tearDown(mResetStageOnFinish);
}

void StageRunner::release(bool resetStage) {
  if (mHeld) {
    // a held stage was never torn down: it is now, as close() would
    mHeld = false;
    resetStage = resetStage || mResetStageOnFinish;
  }
  if (!isFinished()) mEndState = mHost.state();
  clearSlow();
  setPaused(false);
  mScript.clear();
  mFramework.clear();
  mHost.stageEnded();

  if (mResult == StageResult::Running) {
    mResult = StageResult::BrokenOff;
    if (mTrace) (void)mTrace->complete(mResult, mHost.score(), mHost.graze());
    if (mReplay) mHost.replayStop();
  }
  if (resetStage) mHost.resetStage();
}
