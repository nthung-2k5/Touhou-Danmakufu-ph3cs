#pragma once

namespace danmakufu::stage {
struct PlayerDecision; // stage/Events.hpp
}

namespace danmakufu {
// Names one script: the file that holds it and, inside that file, which script to run. For the Luau backend that is a .lua file and an
// optional entry name.
struct ScriptRef {
  String path;  // absolute (or working-directory relative) path of the script file; empty = none
  String entry; // which script inside the file; empty = the default one

  [[nodiscard]] bool empty() const { return path.empty(); }
};

// A file a running script (or something it loaded) came from and when it was last written as it was read.
struct SourceFile {
  path_t path;
  fs::file_time_type loaded{};
};

//****************************************************************************
// IScriptBackend
//	One scripting runtime (the Luau runtime, ...). ScriptHost owns them all and routes each call to the backend
//	that handles the script's file type, so the scenes never talk to a runtime directly. Handles are local to a backend:
//	ScriptHost makes them unique across backends.
//
//	Everything runs on the main thread except enumerateScripts, which the script catalog calls from a worker thread - an
//	implementation must read files only there, and touch no state the other calls use.
//****************************************************************************
class IScriptBackend {
public:
  virtual ~IScriptBackend() = default;

  // Short name for logs ("luau").
  [[nodiscard]] virtual const char *name() const = 0;

  // Brings the runtime up. False (logged) leaves the backend unavailable for the session; the rest of the engine is unaffected.
  virtual bool initialize() = 0;

  [[nodiscard]] virtual bool isInitialized() const = 0;

  // True if this backend runs scripts stored in `path` (decided by the file's extension, not its content).
  [[nodiscard]] virtual bool handles(const String &path) const = 0;

  // Advances every loaded script by one frame. No-op while uninitialised.
  virtual void tick() = 0;

  // Asks the scripts of the running stage about something that is about to happen to the player, and waits for the answer: what
  // it costs, or stage::PlayerDecision::CANCELLED. Called in the middle of the stage's frame, or inside a script's own call.
  [[nodiscard]] virtual double decidePlayer(const stage::PlayerDecision &decision) = 0;

  // Loads `script` and starts it. Stage scripts get `player` as their player script (empty = the default player).
  // Returns a handle > 0, or 0 on failure.
  [[nodiscard]] virtual int32_t loadScript(const ScriptRef &script, const ScriptRef &player) = 0;

  // The replay regression test's entry: plays the first stage of `replayPath` back against `script` (with `player`, empty =
  // the default one) and writes a trace report to `reportPath` when the stage ends, or after `maxFrames` when above 0.
  [[nodiscard]] virtual int32_t loadReplayTest(
    const ScriptRef &script, const ScriptRef &player, const String &replayPath, const String &reportPath,
    int32_t maxFrames
  ) = 0;

  // True while the script is loaded and still has running tasks (it unloads itself once they all end).
  [[nodiscard]] virtual bool isScriptRunning(int32_t handle) const = 0;

  // True while no script is loaded: what scripts leave in their libraries (the names of their draw layers) is gone then.
  [[nodiscard]] virtual bool isIdle() const = 0;

  virtual void unloadScript(int32_t handle) = 0;

  // The script that runs when a stage started by this backend is over (the engine's end screen: save a replay, retry, leave).
  [[nodiscard]] virtual ScriptRef endScene() const = 0;

  // The source files behind what is loaded now, to be watched for edits (the scene restarts the stage when one changes). A
  // backend that cannot tell leaves it empty.
  [[nodiscard]] virtual Vec<SourceFile> sourceFiles() const { return {}; }

  // The metadata of every script under `directory`, read WITHOUT running any of them, as the catalog's serialised table:
  // records end with 0x1E, fields are separated by 0x1F, list items by 0x1D (see scene/ScriptCatalog.cpp parseTable).
  // Empty on failure. Called from a worker thread.
  [[nodiscard]] virtual String enumerateScripts(const String &directory, bool recursive) const = 0;
};
} // namespace danmakufu
