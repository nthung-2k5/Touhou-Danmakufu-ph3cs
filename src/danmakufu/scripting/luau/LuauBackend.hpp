#pragma once

#include "danmakufu/scripting/IScriptBackend.hpp"

#include "danmakufu/scripting/luau/LuauStage.hpp"
#include "danmakufu/luau/LuauRuntime.hpp"

#include <unordered_map>

namespace danmakufu {
//****************************************************************************
// LuauBackend
//	Runs scripts written in Luau (".lua" / ".luau" files) for ScriptHost. The language runtime itself - sandbox, tasks, require,
//	files - is LuauRuntime (src/danmakufu/luau); this class only gives scripts handles and ticks them. A script is over, and unloads itself, once it has no task left.
//
//	What a script may do to the disk is the th_dnh.def setting scripting.fileAccess (see FilePolicy), read once at start-up.
//	A script file runs on the STG stage (with the stage framework around it, see LuauStage) unless its header says
//	"--@stage false" - which is what a package or any script that only uses the render-object API wants.
//****************************************************************************
// The owner number of a drawn object, for task.spawnFor and task.setOwner: this plus its handle (stage objects are their handle).
// Luau's objects library adds it (objects.lua's DRAWN_OWNER).
inline constexpr i64 DRAWN_OWNER = i64{1} << 32;

class LuauBackend final : public IScriptBackend {
  friend class ScriptHost; // the one owner: engine().scriptHost().luau()
  LuauBackend() = default;

public:
  ~LuauBackend() override = default;

  LuauBackend(const LuauBackend &) = delete;
  LuauBackend &operator=(const LuauBackend &) = delete;

  [[nodiscard]] const char *name() const override { return "luau"; }

  bool initialize() override;

  [[nodiscard]] bool isInitialized() const override { return mRuntime != nullptr; }

  // Luau scripts are .lua and .luau files.
  [[nodiscard]] bool handles(const String &path) const override;

  void tick() override;

  [[nodiscard]] double decidePlayer(const stage::PlayerDecision &decision) override;

  [[nodiscard]] int32_t loadScript(const ScriptRef &script, const ScriptRef &player) override;

  [[nodiscard]] int32_t loadReplayTest(
    const ScriptRef &script, const ScriptRef &player, const String &replayPath, const String &reportPath,
    int32_t maxFrames
  ) override;

  [[nodiscard]] bool isScriptRunning(int32_t handle) const override;
  [[nodiscard]] bool isIdle() const override { return mScripts.empty() && mPackageStages.empty(); }

  void unloadScript(int32_t handle) override;

  [[nodiscard]] ScriptRef endScene() const override;
  [[nodiscard]] Vec<SourceFile> sourceFiles() const override;

  [[nodiscard]] String enumerateScripts(const String &directory, bool recursive) const override;

  // ---- stages a package script runs (StartStage) ----
  // They belong to the script that started them, which ticks them: when it unloads, they are stopped and wiped.

  // Starts a stage for the script `creator` runs in. 0 (the reason logged) if it could not start.
  [[nodiscard]] int32_t startPackageStage(LuauStageParams params, TaskGroup *creator);

  [[nodiscard]] LuauStage *packageStage(int32_t id);

  // The script file whose task group (or a group made by it) `group` is; null if there is none.
  [[nodiscard]] const LuauScript *scriptOf(TaskGroup *group) const { return mRuntime ? mRuntime->rootScript(group) : nullptr; }

  // Stops the stage if it is still going, and forgets it.
  void releasePackageStage(int32_t id);

private:
  void releasePackageStagesOf(const LuauScript *owner);

  [[nodiscard]] int32_t addStage(LuauStageParams params);

  // A loaded script: either a plain script, or a stage (a script with its framework around it)
  struct Loaded {
    LuauScript *script{nullptr};
    Box<LuauStage> stage;
  };

  struct PackageStage {
    Box<LuauStage> stage;
    const LuauScript *owner{nullptr};
  };

  Box<LuauRuntime> mRuntime;
  std::unordered_map<int32_t, Loaded> mScripts;
  int32_t mNextHandle{1};
  std::unordered_map<int32_t, PackageStage> mPackageStages; // after the runtime: they go before it
  int32_t mNextPackageStage{1};
};
} // namespace danmakufu
