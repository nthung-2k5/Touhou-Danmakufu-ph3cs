#pragma once

namespace danmakufu {
//****************************************************************************
// DotNetHost
//	Native bootstrap for the .NET-hosted scripting runtime (plan M3), intended to eventually
//	replace the old custom Danmakufu script language/VM (Objects/gstd/Script/* +
//	Objects/gstd/ScriptClient.hpp/.cpp). Those files are NOT deleted by this pass - gstd::value/
//	type_data turned out to be load-bearing for the STG gameplay layer's script event-
//	notification plumbing (Common/Stg*.cpp calling DxScript::CreateIntValue etc.), not just the
//	parser/interpreter proper, so retiring them is now correctly scoped as later, separate work
//	rather than folded into this proof-of-concept slice - see plan M3's corrected scope note.
//	This class and Scripting/Interop/DxScriptInterop.hpp are purely additive: new infrastructure that
//	coexists with the old VM without touching it. Hosts CoreCLR in-process via hostfxr,
//	cross-platform throughout:
//	  1. nethost's get_hostfxr_path() locates the system's installed hostfxr shared library.
//	  2. SDL::SharedObject (the same cross-platform LoadLibrary/dlopen wrapper this engine
//	     already uses elsewhere) loads it and resolves hostfxr_initialize_for_runtime_config/
//	     hostfxr_get_runtime_delegate/hostfxr_close by name.
//	  3. hostfxr_initialize_for_runtime_config() initializes it against
//	     Danmakufu.Host.runtimeconfig.json (built by managed/Danmakufu.Host, copied next to this
//	     executable - see cmake/DotNetHost.cmake's dnh_add_managed_project()).
//	  4. hostfxr_get_runtime_delegate(hdt_load_assembly_and_get_function_pointer) yields a
//	     delegate that loads Danmakufu.Host.dll and resolves its four [UnmanagedCallersOnly]
//	     entry points into raw native function pointers - no COM, no reverse-P/Invoke thunk,
//	     the officially-recommended shape for this exact "native process hosts CLR" scenario.
//
//	Managed script DLLs load INTO this same CoreCLR instance, each in its own collectible
//	AssemblyLoadContext (managed side, see managed/Danmakufu.Host/ScriptLoadContext.cs) - that's
//	entirely internal to Danmakufu.Host.dll and invisible from here; this class only ever talks
//	to the four resolved entry points.
//
//	Calls FROM managed script code back into the engine go the other direction entirely: plain
//	P/Invoke against this executable's own exported C-ABI functions (Scripting/Interop/DxScriptInterop.hpp) -
//	P/Invoke resolves against the process's own main module by file name on every platform
//	hostfxr supports, so the executable can export symbols the same way a shared library would,
//	without a native->managed function-pointer table for that direction.
//****************************************************************************
class DotNetHost final : public Singleton<DotNetHost> {
  friend class Singleton;
  DotNetHost() = default;

public:
  ~DotNetHost() override;

  DotNetHost(const DotNetHost &) = delete;
  DotNetHost &operator=(const DotNetHost &) = delete;

  // Locates hostfxr, initializes the runtime, and resolves the managed entry points. Returns
  // false (and logs) on any failure - script hosting is then simply unavailable for the session,
  // the rest of the engine is unaffected (mirrors how a missing Texture/Mesh asset degrades
  // rather than crashing elsewhere this session).
  bool initialize();

  // Advances every loaded script's coroutine scheduler by one frame. No-op if initialize()
  // failed or hasn't run yet.
  void tick();

  // Loads a precompiled script assembly into its own collectible AssemblyLoadContext and creates the
  // script class `typeName` (empty = the first DanmakufuScript subclass in it). Returns an opaque
  // script handle (> 0), or 0 on failure.
  //
  // Stage scripts get the player script `playerType` from `playerAssembly` (both empty = the default player).
  [[nodiscard]] int32_t loadScript(
    const String &assemblyPath, const String &typeName = "", const String &playerAssembly = "",
    const String &playerType = ""
  );

  // The replay regression test's entry: plays the first stage of the replay file `replayPath` back against the script
  // and has the managed side write a trace report to `reportPath` when the stage ends (or after `maxFrames` frames, when
  // above 0). Returns the script handle (> 0), or 0 on failure.
  [[nodiscard]] int32_t loadReplayTest(
    const String &assemblyPath, const String &typeName, const String &replayPath, const String &reportPath,
    int32_t maxFrames
  );

  // True while the script is loaded and still has running tasks (it unloads itself once they all end).
  [[nodiscard]] bool isScriptRunning(int32_t handle) const;

  // Reads the [Script] metadata of every managed DLL under `directory` WITHOUT loading them.
  // Returns the raw serialised table (see managed ScriptCatalog.Serialize: records 0x1E, fields 0x1F,
  // list items 0x1D) or an empty string on failure.
  [[nodiscard]] String enumerateScripts(const String &directory, bool recursive) const;

  void unloadScript(int32_t handle);

  [[nodiscard]] bool isInitialized() const { return mHostTick != nullptr; }

private:
  // Every entry point crosses the native<->managed boundary as plain UTF-8 (const char*,
  // matching this codebase's String) rather than the platform-native wide/narrow encoding
  // hostfxr itself requires internally for its OWN API - Marshal.PtrToStringUTF8 decodes it on
  // the managed side (see HostBridge.cs). This keeps the interop boundary identical on every
  // platform hostfxr supports, instead of conditionally compiling wide-string handling here.
  using HostInitializeFn = int32_t (*)();
  using HostLoadScriptFn = int32_t (*)(
    const char *assemblyPathUtf8, const char *typeNameUtf8, const char *playerAssemblyUtf8, const char *playerTypeUtf8
  );
  using HostLoadReplayTestFn = int32_t (*)(
    const char *assemblyPathUtf8, const char *typeNameUtf8, const char *replayPathUtf8, const char *reportPathUtf8,
    int32_t maxFrames
  );
  using HostIsScriptRunningFn = int32_t (*)(int32_t handle);
  using HostEnumerateScriptsFn = int32_t (*)(const char *directoryUtf8, int32_t recursive, char *buffer, int32_t capacity);
  using HostUnloadScriptFn = void (*)(int32_t handle);
  using HostTickFn = void (*)();

  Option<SDL::SharedObject> mHostfxrLibrary;
  void *mHostContext = nullptr;    // hostfxr_handle - kept opaque here, cast in the .cpp
  void *mHostfxrCloseFn = nullptr; // hostfxr_close_fn - kept opaque here, cast in the .cpp

  HostInitializeFn mHostInitialize = nullptr;
  HostLoadScriptFn mHostLoadScript = nullptr;
  HostLoadReplayTestFn mHostLoadReplayTest = nullptr;
  HostIsScriptRunningFn mHostIsScriptRunning = nullptr;
  HostEnumerateScriptsFn mHostEnumerateScripts = nullptr;
  HostUnloadScriptFn mHostUnloadScript = nullptr;
  HostTickFn mHostTick = nullptr;
};
} // namespace danmakufu
