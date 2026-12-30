#pragma once

#include "danmakufu/scripting/IScriptBackend.hpp"
#include "danmakufu/script_core/ScriptFiles.hpp"

namespace danmakufu {
class LuauBackend;

//****************************************************************************
// ScriptHost
//	The one door the scenes use to run scripts. It owns the registered backends, sends each load to the one that handles the
//	script's file type (".lua" / ".luau" -> Luau) and gives out handles that are unique across backends: the backend's index
//	sits in the top byte, its own handle in the low 24 bits.
//****************************************************************************
class ScriptHost final {
  friend class Engine; // the one owner: engine().scriptHost()
  ScriptHost();

public:
  // The backends go in reverse order of how they were registered; a backend unloads its scripts first.
  ~ScriptHost();

  ScriptHost(const ScriptHost &) = delete;
  ScriptHost &operator=(const ScriptHost &) = delete;

  // Brings every backend up. A backend that fails is logged and left out; true if at least one is available.
  bool initialize();

  LuauBackend &luau() { return *mLuau; }

  // True if the engine was built with the .NET backend and it came up (C# scripts can run).
  [[nodiscard]] bool dotNetAvailable() const { return mDotNet && mDotNet->isInitialized(); }

  // The game being played, whose name its saves go under (data/<name>/): told by the scene that starts it, from the path of the
  // script it starts (relative to the game folder). The end screen and the player are not a game of their own.
  void setGame(const path_t &script);
  [[nodiscard]] const String &gameName() const { return mGameName; }

  // Advances every available backend by one frame.
  void tick();

  // See IScriptBackend::decidePlayer. A backend without a stage leaves the cost as it is.
  [[nodiscard]] double decidePlayer(stage::PlayerDecision decision);

  [[nodiscard]] int32_t loadScript(const ScriptRef &script, const ScriptRef &player = {});

  [[nodiscard]] int32_t loadReplayTest(
    const ScriptRef &script, const ScriptRef &player, const String &replayPath, const String &reportPath,
    int32_t maxFrames
  );

  [[nodiscard]] bool isScriptRunning(int32_t handle) const;

  void unloadScript(int32_t handle);

  // The end screen of the backend that started the stage `stageHandle` (which may be gone by now: only the handle's backend counts).
  [[nodiscard]] ScriptRef endSceneFor(int32_t stageHandle) const;

  // True if the two script files run on the same backend: a stage can only use a player of its own runtime.
  [[nodiscard]] bool sameRuntime(const String &pathA, const String &pathB) const;

  // The source files of everything loaded, from every backend (see IScriptBackend::sourceFiles).
  [[nodiscard]] Vec<SourceFile> sourceFiles() const;

  // The serialised catalog tables of every available backend, joined (the format is record-based, so a plain concatenation
  // is a valid table). Safe to call from a worker thread once initialize() has returned.
  [[nodiscard]] String enumerateScripts(const String &directory, bool recursive) const;

private:
  static constexpr int32_t HANDLE_BITS = 24;
  static constexpr int32_t HANDLE_MASK = (1 << HANDLE_BITS) - 1;

  static int32_t pack(size_t backend, int32_t local) {
    return local <= 0 || local > HANDLE_MASK ? 0 : static_cast<int32_t>(backend << HANDLE_BITS) | local;
  }

  // The available backend that runs scripts stored in `path`, or nullptr.
  [[nodiscard]] IScriptBackend *backendFor(const String &path) const;

  // Before a script starts: with no other running, the draw layers of the last run go (their names went with its scripts)
  void forgetLayersIfIdle() const;

  // The backend a handle came from and its own number for it; false for a handle that is not valid.
  [[nodiscard]] bool resolve(int32_t handle, IScriptBackend *&backend, int32_t &local) const;

  String mGameName{"game"};
  Box<LuauBackend> mLuau;
  // Always declared, null unless built with DNH_WITH_DOTNET: that is defined for the engine library only, and every
  // translation unit that includes this header has to see the same class.
  Box<IScriptBackend> mDotNet;
  Vec<IScriptBackend *> mBackends; // index = the handle's top byte; points at the members above
};
} // namespace danmakufu
