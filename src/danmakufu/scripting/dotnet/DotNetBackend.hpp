#pragma once

#include "danmakufu/scripting/IScriptBackend.hpp"

#include <Coral/HostInstance.hpp>

#include <mutex>
#include <unordered_map>

namespace danmakufu {
//****************************************************************************
// DotNetBackend
//	Runs scripts written in C# (".dll" files holding a DanmakufuScript subclass) for ScriptHost, on the .NET runtime that Coral
//	(external/Coral) hosts. The managed half is extras/dotnet/src/Danmakufu.Host: it holds the coroutine scheduler (tasks are iterators
//	that yield a `Yield` union), the script base class and the script catalog.
//
//	Layout in the game folder (built by the dotnet_host target): managed/Coral.Managed.dll and managed/Danmakufu.Host.dll, which
//	are loaded once into a shared load context. Each script DLL gets a load context of its own - read from memory, so nothing
//	stays locked - that resolves Danmakufu.Host from the shared one. Unloading a script unloads its context, which is what
//	makes a rebuilt DLL reloadable.
//
//	The engine's C ABI reaches managed code as function pointers (DotNetBindings.g.cpp), so the executable exports nothing.
//
//	Every call into managed code holds one mutex: the script catalog enumerates from a worker thread while the main thread may
//	be ticking, and Coral's own lookup caches are not written for that.
//****************************************************************************
class DotNetBackend final : public IScriptBackend {
  friend class ScriptHost; // the one owner
  DotNetBackend() = default;

public:
  ~DotNetBackend() override;

  DotNetBackend(const DotNetBackend &) = delete;
  DotNetBackend &operator=(const DotNetBackend &) = delete;

  [[nodiscard]] const char *name() const override { return "dotnet"; }

  bool initialize() override;

  [[nodiscard]] bool isInitialized() const override { return mReady; }

  // .NET scripts are .dll files.
  [[nodiscard]] bool handles(const String &path) const override;

  void tick() override;

  [[nodiscard]] double decidePlayer(const stage::PlayerDecision &decision) override;

  [[nodiscard]] int32_t loadScript(const ScriptRef &script, const ScriptRef &player) override;

  [[nodiscard]] int32_t loadReplayTest(
    const ScriptRef &script, const ScriptRef &player, const String &replayPath, const String &reportPath,
    int32_t maxFrames
  ) override;

  [[nodiscard]] bool isScriptRunning(int32_t handle) const override;
  [[nodiscard]] bool isIdle() const override { return mScripts.empty(); }

  void unloadScript(int32_t handle) override;

  // The engine's own end screen (save a replay, retry, leave) is a script inside Danmakufu.Host itself
  [[nodiscard]] ScriptRef endScene() const override;

  [[nodiscard]] Vec<SourceFile> sourceFiles() const override;

  [[nodiscard]] String enumerateScripts(const String &directory, bool recursive) const override;

private:
  struct Loaded {
    Coral::AssemblyLoadContext context; // (unused when ownsContext is false: the script is a class of Danmakufu.Host itself)
    bool ownsContext{false};
    Coral::ManagedObject script;
    path_t dll;
    fs::file_time_type written{};
  };

  // Frees a script's load context and checks that the runtime really let go of it.
  void release(Loaded &loaded);

  // With no script left, drops what scripts defined in Danmakufu.Host itself (it is never unloaded). Call with mManaged held.
  void forgetScriptsIfIdle();

  bool mReady{false};
  // guards every call into managed code (recursive: a script's own call into the engine can ask the scripts, see decidePlayer)
  mutable std::recursive_mutex mManaged;
  Coral::HostInstance mHost;
  Coral::AssemblyLoadContext mSharedContext; // Danmakufu.Host, never unloaded
  Coral::ManagedAssembly *mHostAssembly{nullptr};
  const Coral::Type *mScriptBase{nullptr}; // Danmakufu.DanmakufuScript
  Coral::Type *mEntryType{nullptr}; // Danmakufu.Host.HostEntry

  std::unordered_map<int32_t, Box<Loaded>> mScripts;
  int32_t mNextHandle{1};
  int32_t mNextContext{1};
};
} // namespace danmakufu
