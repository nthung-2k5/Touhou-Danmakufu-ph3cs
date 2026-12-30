#pragma once

#include "danmakufu/script_core/ScriptHeader.hpp"
#include "danmakufu/script_core/StageRunner.hpp"
#include "danmakufu/luau/LuauRuntime.hpp"

namespace danmakufu::stage {
struct PlayerDecision; // stage/Events.hpp
}

namespace danmakufu {
// What starts a stage.
struct LuauStageParams {
  String scriptPath;  // the stage script's file, absolute or relative to the game folder
  String playerPath;  // the player script's file relative to the game folder (empty = the default player)
  ScriptHeader header; // what the script's file says about itself
  Option<StageReplay> replay; // recorded into when empty, played back when recorded
  Option<StageTrace> trace;   // samples every frame (the replay regression test)

  // For a stage a package script starts (StartStage): the replay belongs to the package, which keeps it after the stage is gone;
  // the run is not the one the end screen offers to save; and the native stage is wiped the moment the run ends.
  StageReplay *externalReplay{nullptr};
  bool recordLastRun{true};
  bool resetStageOnFinish{false};
  // The stage is held when it ends, until the package closes it (StageRunner::setHoldWhenOver): its game over or clear screen runs
  // over it.
  bool holdWhenOver{false};
  // What the stage goes on from (what the one before ended with): its score, lives ... Not used by a stage that plays a replay back.
  Option<StageState> carry;

  // The package has a HUD of its own, which it runs over its stages: the framework makes none.
  bool packageHud{false};

  // A stage run from the script list has the engine's pause menu (the pause key); a stage a package starts leaves pausing to the package.
  bool pauseMenu{false};
};

// What the end screen needs of the stage that just ran (it is gone by then): the replay it recorded, and who played what.
struct LuauLastRun {
  String scriptName; // what a saved replay of it is filed under (the replay store's name)
  String playerName; // the player script's #ReplayName: what a saved replay shows as the player
  StageReplay replay;
};

// The stage that ran last, if any.
[[nodiscard]] Option<LuauLastRun> &luauLastRun();

//****************************************************************************
// LuauStage
//	One stage played from Luau: the stage framework (a bundled script that makes the player, dispatches the stage's events,
//	runs the boss scene and the background) and the stage script beside it, driven by a StageRunner - the managed StageRun
//	for Luau. Implements the runner's view of the engine over the engine's C ABI, and gives scripts the table `stage`.
//
//	Only one stage can run at a time, as in the managed host: the framework state is process-wide.
//****************************************************************************
class LuauStage final : public IStageHost {
public:
  // The bundled script that builds the framework around a stage script (see script/stdlib/internal/framework.lua).
  static constexpr const char *FRAMEWORK_SCRIPT = "script/stdlib/internal/framework.lua";

  // The bundled script that opens the pause menu on the pause key (see script/stdlib/internal/pausecontroller.lua).
  static constexpr const char *PAUSE_CONTROLLER_SCRIPT = "script/stdlib/internal/pausecontroller.lua";

  // The player script a stage gets when none was chosen.
  static constexpr const char *DEFAULT_PLAYER = "script/player/default_player/RumiaPlayer.lua";

  // Starts the stage: the replay, the framework, the script. Null (the reason logged) if something failed to load.
  [[nodiscard]] static Box<LuauStage> start(LuauRuntime &runtime, LuauStageParams params);

  ~LuauStage() override;

  LuauStage(const LuauStage &) = delete;
  LuauStage &operator=(const LuauStage &) = delete;

  // The stage that is running, for the `stage` table.
  [[nodiscard]] static LuauStage *current() { return sCurrent; }

  void tick();
  [[nodiscard]] bool isFinished() const { return mRunner->isFinished(); }
  [[nodiscard]] StageRunner &runner() { return *mRunner; }
  [[nodiscard]] bool hasRunner() const { return mRunner != nullptr; }

  // True while a recorded stage is being played back (known before the runner exists).
  [[nodiscard]] bool isReplay() const { return mReplay && mReplay->playing; }

  // The replay the stage records into or plays back (nullptr when it has none).
  [[nodiscard]] StageReplay *replayData() const { return mReplay; }

  // The #ReplayName of the player script (what a saved replay shows as the player).
  [[nodiscard]] const String &playerName() const { return mPlayerName; }

  // Gives the stage and the player just made what was carried over, if anything. The framework calls it (stage.applyCarry) when the
  // player script has made its player, and before anything else runs.
  void applyCarry();

  // Asks the framework (its decidePlayer), which asks the listeners of @std/game/events; see IScriptBackend::decidePlayer.
  [[nodiscard]] double decidePlayer(const stage::PlayerDecision &decision);

  // True while listeners are being asked: the engine is in the middle of the stage's frame, so the stage cannot be torn down.
  [[nodiscard]] static bool isDeciding() { return sDeciding > 0; }

  // Stops the stage without a result (the script being dropped mid-stage) and takes its scripts down.
  void release(bool resetStage);

  [[nodiscard]] const LuauStageParams &params() const { return mParams; }
  [[nodiscard]] const String &scriptPath() const { return mScriptRelative; }
  [[nodiscard]] LuauScript *stageScript() const { return mStageScript; }

  // The boss scene (or whatever runs a boss-step script) has played every step.
  void setSceneDone() { mSceneDone = true; }
  // The script asked for the stage to end at once.
  void requestClose() { mClosed = true; }

  // ---- IStageHost ----
  [[nodiscard]] bool stageClosed() const override { return mClosed; }
  [[nodiscard]] bool playerIsOut() const override;
  [[nodiscard]] bool scriptDone() const override;
  [[nodiscard]] i64 score() const override;
  [[nodiscard]] i64 graze() const override;
  [[nodiscard]] StageState state() const override;
  [[nodiscard]] StageTrace::Frame traceFrame(i32 frame) const override;
  void setFrozen(bool frozen) override;
  void setSlowSkip(bool skip) override;
  void resetStage() override;
  [[nodiscard]] u32 randSeed() const override;
  void setRandSeed(u32 seed) override;
  void replayRecord() override;
  void replayPlay(Span<const u32> keys) override;
  void replayStop() override;
  [[nodiscard]] Vec<u32> replayRecorded() const override;
  [[nodiscard]] Option<String> replayPrograms() const override;
  void stageEnded() override;
  bool continuePlayer(double lives) override;

private:
  LuauStage(LuauRuntime &runtime, LuauStageParams params);

  // True when the script file is a boss step (a "single" script): the scene runs it, there is no script of its own.
  [[nodiscard]] bool isBossStep() const { return mParams.header.kind == ScriptHeaderKind::Single; }

  static inline LuauStage *sCurrent = nullptr;
  static inline int sDeciding = 0; // nested: a bomb called while the scripts are asked about a hit

  LuauRuntime &mRuntime;
  LuauStageParams mParams;
  String mScriptRelative; // relative to the game folder, '/' separated
  LuauScript *mFramework{nullptr};
  LuauScript *mStageScript{nullptr};
  LuauScript *mPauseMenu{nullptr}; // script/stdlib/internal/pausecontroller.lua, when the params ask for it
  TaskScheduler mNoScript; // stands in for the script's tasks of a boss-step stage
  Box<StageRunner> mRunner;
  StageReplay *mReplay{nullptr}; // the params' own, or the package's
  Option<StageState> mStart; // what was carried in (the recorded one for a stage played back)
  String mScriptName;
  String mPlayerName;
  bool mClosed{false};
  bool mSceneDone{false};
  bool mReplayStarted{false};
};

// The table `stage`: what a running stage offers its scripts.
[[nodiscard]] Span<const NativeEntry> stageNatives();

// The table `replay`: the saved replays, and the ones a script builds, plays back or saves.
[[nodiscard]] Span<const NativeEntry> replayNatives();

// The stage replay a script holds under `id` (see the `replay` table), or null.
[[nodiscard]] StageReplay *findStageReplay(int id);
} // namespace danmakufu
