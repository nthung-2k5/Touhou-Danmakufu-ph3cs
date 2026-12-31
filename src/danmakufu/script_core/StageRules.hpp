#pragma once

#include "danmakufu/script_core/ReplayFile.hpp"
#include "danmakufu/script_core/StageTrace.hpp"

namespace danmakufu {
//****************************************************************************
// IStageHost
//	Everything a stage run needs to know about, or do to, the engine around it: the native stage's score and player, the
//	random generator and replay input, freezing and wiping the stage. EngineStageHost implements it over the engine's C ABI;
//	tests implement it with a fake.
//****************************************************************************
class IStageHost {
public:
  virtual ~IStageHost() = default;

  // The script asked for the stage to end at once (the old CloseStgScene()).
  [[nodiscard]] virtual bool stageClosed() const = 0;

  // The player has no lives left.
  [[nodiscard]] virtual bool playerIsOut() const = 0;

  // The stage script is over: its main loop and every task it started have finished, or its boss scene has played every step.
  [[nodiscard]] virtual bool scriptDone() const = 0;

  [[nodiscard]] virtual i64 score() const = 0;
  [[nodiscard]] virtual i64 graze() const = 0;

  // What the stage could hand on to the next one, as it is now.
  [[nodiscard]] virtual StageState state() const = 0;

  // What the stage looks like at the end of frame `frame`, for the trace.
  [[nodiscard]] virtual StageTrace::Frame traceFrame(i32 frame) const = 0;

  // While frozen nothing native advances (shots, enemies, items, the player): a pause.
  virtual void setFrozen(bool frozen) = 0;
  // A frame a slowed stage skips: nothing advances, but unlike a pause the player's mouse and keys go on being read.
  virtual void setSlowSkip(const bool skip) { setFrozen(skip); }

  // Wipes the native stage: every object, shot and the player.
  virtual void resetStage() = 0;

  // The random generator's seed, which a replay stores and restores.
  [[nodiscard]] virtual u32 randSeed() const = 0;
  virtual void setRandSeed(u32 seed) = 0;

  // Replay input: record the stage's keys, play recorded ones back instead of the keyboard, or stop either.
  virtual void replayRecord() = 0;
  virtual void replayPlay(Span<const u32> keys) = 0;
  virtual void replayStop() = 0;
  [[nodiscard]] virtual Vec<u32> replayRecorded() const = 0;
  // The bullet programs the recording ran (StageReplay::programs), or nothing where there are none to record
  [[nodiscard]] virtual Option<String> replayPrograms() const { return {}; }

  // The stage is over and its framework state (the player, boss scene counters ...) goes away.
  virtual void stageEnded() = 0;

  // A continue: the player, out of lives, gets `lives` and comes back as after any other loss of a life. False when there is no
  // player to bring back.
  virtual bool continuePlayer(double lives) = 0;
};

// What a backend has to do with the stage's tasks after telling StageRules something.
enum class StageAction : u8 {
  Nothing,   // carry on
  RunFrame,  // run the framework's tasks, then the script's, then call endFrame()
  CutScript, // stop the script's tasks; the framework's go on
  TearDown,  // the stage is over: stop both, let the framework's state go, then wipe the native stage if resetsStage()
};

//****************************************************************************
// StageRules
//	How a stage runs and ends, for every script backend: which frames it runs, when it is over and with what result, its pauses, slow
//	motion, replay and trace. A replay only plays back the same if every frame does the same things in the same order, so the rules
//	exist once.
//	  - when the script is over the stage stays up END_DELAY_FRAMES for the last shots to clear
//	  - when the player is out the script's tasks are cut and the stage ends on the next frame (unless a game over delay is set: then the
//	    stage goes on for that many frames, or until the script closes it)
//	  - with hold-when-over (a package that shows a game over, continue or stage clear screen) a stage that ends is held instead of torn
//	    down: frozen, with everything still on screen, until close(); one whose player went out can be continued
//	The tasks belong to the backend, whose language they are written in. Nothing here calls into them: a function that affects them
//	returns the StageAction to carry out. StageRunner does so for TaskSchedulers (Luau), the managed StageRun for its own (C#).
//****************************************************************************
class StageRules {
public:
  // Frames the stage stays up after the script itself has finished (the original's loop(300){yield;}).
  static constexpr int END_DELAY_FRAMES = 300;

  // `replay` (optional) is recorded into when empty, played back when recorded; `trace` (optional) samples every frame.
  explicit StageRules(IStageHost &host, StageReplay *replay = nullptr, StageTrace *trace = nullptr)
      : mHost{host}, mReplay{replay}, mTrace{trace} {}

  StageRules(const StageRules &) = delete;
  StageRules &operator=(const StageRules &) = delete;

  // Starts recording or playing back, from this very frame on. Call before the framework starts, so the random sequence of a
  // recording starts from the state it will have on playback.
  static void startReplay(IStageHost &host, StageReplay *replay);

  // What the stage has to start with, if anything is carried into it: `carry` for a stage that is played (and `replay`, if it records
  // one, keeps it), or what the recorded stage started with for one played back. Call after startReplay.
  [[nodiscard]] static Option<StageState> startState(StageReplay *replay, const Option<StageState> &carry);

  // A frame begins: RunFrame, Nothing (paused, finished, or a frame a slowed stage skips), or TearDown when the script closed the stage.
  [[nodiscard]] StageAction beginFrame();
  // ... and its tasks have run. Nothing if one of them ended the stage.
  [[nodiscard]] StageAction endFrame();

  [[nodiscard]] StageResult result() const { return mResult; }
  [[nodiscard]] bool isFinished() const { return mResult != StageResult::Running; }
  [[nodiscard]] i32 frames() const { return mFrames; }

  // True while a recorded stage is being played back.
  [[nodiscard]] bool isReplay() const { return mReplay && mReplay->playing; }

  // While paused nothing of the stage advances, native objects included. A recorded stage cannot be paused: its frames would
  // no longer line up with its keys.
  [[nodiscard]] bool paused() const { return mPaused; }
  void setPaused(bool paused);

  // StartSlow / StopSlow of the original: the stage advances `fps` frames of every 60 (the others are skipped and drawn as they
  // were). 60 or more is the normal pace.
  void setSlow(i32 fps);

  // How many frames the stage (and its script) keeps running after the player is out of lives, before it ends as PlayerDown. 0, the
  // default, cuts the script's tasks and ends the stage on the next frame. The script may close the stage itself earlier.
  void setGameOverDelay(const i32 frames) { mGameOverDelay = frames; }

  // Wipe the native stage the moment the run ends (what a package needs between stages).
  void setResetStageOnFinish(const bool reset) { mResetStageOnFinish = reset; }
  [[nodiscard]] bool resetsStage() const { return mResetStageOnFinish; }

  // Hold the stage when it ends, rather than tear it down: it has its result, but it stays frozen on screen (objects, shots, the
  // player, the HUD) until close(), so a package can show its game over, continue or stage clear screen over it. A player-out stage
  // ends at once (its script's tasks are not cut), so a continue picks up where it stopped. Off: the stage is torn down as it ends.
  void setHoldWhenOver(const bool hold) { mHoldWhenOver = hold; }

  // True while an ended stage is held (see setHoldWhenOver).
  [[nodiscard]] bool isHeld() const { return mHeld; }

  // Lets a held stage go, to be torn down as an ending stage without hold-when-over is. Nothing for a stage that is not held.
  [[nodiscard]] StageAction close();

  // A continue: a held stage that ended because the player was out goes on, the player back with `lives`, as if it had never ended
  // (the result is Running again). Not for a replay: one being recorded is marked continued (it cannot be saved), and one being
  // played back cannot be continued, as nothing after a continue is in its keys. False when the stage cannot be continued.
  bool continueStage(double lives);

  // How many times the stage has been continued.
  [[nodiscard]] i32 continues() const { return mContinues; }

  // What the stage ended with, to carry into the next one; it stays after the stage is torn down. Nothing while the stage goes on
  // (after a continue too).
  [[nodiscard]] const Option<StageState> &endState() const { return mEndState; }

  // Ends the stage right now (the old TerminateStageScene), held or not.
  [[nodiscard]] StageAction terminate();

  // Stopping everything without a result (the script being dropped mid-stage) takes two calls: before the tasks are stopped, which
  // says whether the stage has to be wiped even if the caller does not ask for it (it was held), and after.
  [[nodiscard]] bool beginRelease();
  void endRelease();

private:
  [[nodiscard]] StageAction finish(StageResult result);
  void clearSlow();
  // True on a frame a slowed stage skips
  [[nodiscard]] bool skipSlowFrame();

  IStageHost &mHost;
  StageReplay *mReplay;
  StageTrace *mTrace;

  StageResult mResult{StageResult::Running};
  Option<StageState> mEndState;
  bool mPaused{false};
  i32 mSlowFps{60};
  i32 mSlowAccum{0};
  bool mSlowFrozen{false};
  bool mResetStageOnFinish{false};
  bool mHoldWhenOver{false};
  bool mHeld{false};
  i32 mContinues{0};
  i32 mEndFrames{-1};
  i32 mGameOverDelay{0};
  i32 mOutFrames{0};
  i32 mFrames{0};
};
} // namespace danmakufu
