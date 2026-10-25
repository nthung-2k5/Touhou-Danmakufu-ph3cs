#include "DotNetHost.hpp"

#include "Core/Log.hpp"
#include "Core/Path.hpp"

// nethost.lib is a static library (no shared nethost binary ships), not a shared-library import
// lib - this tells nethost.h to declare get_hostfxr_path() as a plain statically-linked symbol
// instead of applying __declspec(dllimport)/visibility("default"), matching Microsoft's own
// nativehosting sample convention. hostfxr itself is NOT statically linked - only its path is
// resolved statically; the library is loaded dynamically via SDL::SharedObject below, exactly
// like every other platform-specific shared library this engine loads.
#define NETHOST_USE_AS_STATIC
#include <coreclr_delegates.h>
#include <hostfxr.h>
#include <nethost.h>

using namespace danmakufu;

namespace {
constexpr auto TYPE_NAME_UTF8 = "Danmakufu.Host.HostBridge, Danmakufu.Host";
}

DotNetHost::~DotNetHost() {
  if (mHostContext && mHostfxrCloseFn) {
    reinterpret_cast<hostfxr_close_fn>(mHostfxrCloseFn)(mHostContext);
    mHostContext = nullptr;
  }
  // mHostfxrLibrary (SDL::SharedObject) unloads itself via RAII when this object is destroyed.
}

bool DotNetHost::initialize() {
  // 1. Locate hostfxr via nethost (statically linked). The buffer is sized in
  // path_t::value_type units (wchar_t on Windows, plain char on POSIX) - this matches hostfxr's
  // own char_t exactly, since char_t is defined to be whatever std::filesystem::path uses
  // natively on each platform.
  //
  // A runtime beside the executable (<exe>/dotnet, put there by the bundle_dotnet_runtime target) wins over the system's,
  // so a copy of the game folder runs on a machine without .NET. Without one, nethost looks the system install up.
  const path_t exeDir = Path::getExecutableDirectory();
  const path_t localRuntimeRoot = exeDir / "dotnet";

  Array<path_t::value_type, 1024> hostfxrPathBuffer{};
  size_t hostfxrPathSize = hostfxrPathBuffer.size();
  int hostfxrResult = -1;
  if (std::error_code ec; fs::is_directory(localRuntimeRoot / "host" / "fxr", ec)) {
    const get_hostfxr_parameters parameters{
      .size = sizeof(get_hostfxr_parameters), .assembly_path = nullptr, .dotnet_root = localRuntimeRoot.c_str()
    };
    hostfxrResult = get_hostfxr_path(hostfxrPathBuffer.data(), &hostfxrPathSize, &parameters);
    if (hostfxrResult == 0) {
      DNH_LOG_INFO("DotNetHost: using the runtime bundled in {}", localRuntimeRoot.generic_string());
    } else {
      DNH_LOG_WARNING("DotNetHost: the bundled runtime in {} is unusable (0x{:x}), trying the system's", localRuntimeRoot.generic_string(), hostfxrResult);
      hostfxrPathSize = hostfxrPathBuffer.size();
    }
  }
  if (hostfxrResult != 0) {
    hostfxrResult = get_hostfxr_path(hostfxrPathBuffer.data(), &hostfxrPathSize, nullptr);
  }
  if (hostfxrResult != 0) {
    DNH_LOG_ERROR("DotNetHost: get_hostfxr_path failed (0x{:x}) - is a .NET runtime installed?", hostfxrResult);
    return false;
  }
  const path_t hostfxrPath{hostfxrPathBuffer.data()};

  // SDL::SharedObject is this engine's existing cross-platform LoadLibrary/dlopen wrapper
  // (Graphics/*.cpp doesn't need one yet, but it's already part of SDL3, no new dependency).
  // StringParam wants UTF-8, matching this project's String convention (Core/Path.hpp's own
  // generic_string()-based conversions use the same assumption throughout the engine).
  mHostfxrLibrary.emplace(hostfxrPath.generic_string());
  if (!*mHostfxrLibrary) {
    DNH_LOG_ERROR("DotNetHost: failed to load hostfxr from {}", hostfxrPath.generic_string());
    mHostfxrLibrary.reset();
    return false;
  }

  const auto hostfxrInitializeForRuntimeConfig = reinterpret_cast<hostfxr_initialize_for_runtime_config_fn>(
    mHostfxrLibrary->LoadFunction("hostfxr_initialize_for_runtime_config")
  );
  const auto hostfxrGetRuntimeDelegate = reinterpret_cast<hostfxr_get_runtime_delegate_fn>(
    mHostfxrLibrary->LoadFunction("hostfxr_get_runtime_delegate")
  );
  mHostfxrCloseFn = reinterpret_cast<void *>(mHostfxrLibrary->LoadFunction("hostfxr_close"));

  if (!hostfxrInitializeForRuntimeConfig || !hostfxrGetRuntimeDelegate || !mHostfxrCloseFn) {
    DNH_LOG_ERROR("DotNetHost: hostfxr is missing an expected export - version mismatch?");
    return false;
  }

  // 2. Initialize against Danmakufu.Host's own .runtimeconfig.json, built next to this
  // executable by cmake/DotNetHost.cmake's dnh_add_managed_project().
  const path_t runtimeConfigPath = exeDir / "Danmakufu.Host.runtimeconfig.json";
  const path_t hostAssemblyPath = exeDir / "Danmakufu.Host.dll";

  if (const int rc = hostfxrInitializeForRuntimeConfig(runtimeConfigPath.c_str(), nullptr, &mHostContext);
      rc != 0 || !mHostContext) {
    DNH_LOG_ERROR(
      "DotNetHost: hostfxr_initialize_for_runtime_config failed (0x{:x}) for {}", rc, runtimeConfigPath.generic_string()
    );
    return false;
  }

  // 3. Get the delegate that loads an assembly and resolves a static method pointer from it.
  load_assembly_and_get_function_pointer_fn loadAssemblyAndGetFunctionPointer = nullptr;
  if (const int rc = hostfxrGetRuntimeDelegate(
        mHostContext,
        hdt_load_assembly_and_get_function_pointer,
        reinterpret_cast<void **>(&loadAssemblyAndGetFunctionPointer)
      );
      rc != 0 || !loadAssemblyAndGetFunctionPointer) {
    DNH_LOG_ERROR("DotNetHost: hostfxr_get_runtime_delegate failed (0x{:x})", rc);
    return false;
  }

  // 4. Resolve the four UnmanagedCallersOnly entry points. type_name/method_name are hostfxr's
  // native char_t, built from UTF-8 the same way as every other path above; delegate_type_name
  // is UNMANAGEDCALLERSONLY_METHOD (not a delegate type) since these are UnmanagedCallersOnly
  // methods, not ordinary managed delegates - see coreclr_delegates.h.
  const path_t typeName{TYPE_NAME_UTF8};
  const auto resolve = [&](const char *methodNameUtf8, void **outFn) {
    const path_t methodName{methodNameUtf8};
    const int rc = loadAssemblyAndGetFunctionPointer(
      hostAssemblyPath.c_str(), typeName.c_str(), methodName.c_str(), UNMANAGEDCALLERSONLY_METHOD, nullptr, outFn
    );
    if (rc != 0 || !*outFn) {
      DNH_LOG_ERROR("DotNetHost: failed to resolve HostBridge.{} (0x{:x})", methodNameUtf8, rc);
      return false;
    }
    return true;
  };

  if (!resolve("Initialize", reinterpret_cast<void **>(&mHostInitialize)) ||
      !resolve("LoadScript", reinterpret_cast<void **>(&mHostLoadScript)) ||
      !resolve("LoadReplayTest", reinterpret_cast<void **>(&mHostLoadReplayTest)) ||
      !resolve("IsScriptRunning", reinterpret_cast<void **>(&mHostIsScriptRunning)) ||
      !resolve("EnumerateScripts", reinterpret_cast<void **>(&mHostEnumerateScripts)) ||
      !resolve("UnloadScript", reinterpret_cast<void **>(&mHostUnloadScript)) ||
      !resolve("Tick", reinterpret_cast<void **>(&mHostTick))) {
    mHostTick = nullptr; // isInitialized() gates on this - leave the host inert on partial failure
    return false;
  }

  if (const int32_t rc = mHostInitialize(); rc != 0) {
    DNH_LOG_ERROR("DotNetHost: HostBridge.Initialize returned {}", rc);
    mHostTick = nullptr;
    return false;
  }

  DNH_LOG_INFO("DotNetHost: initialized ({})", hostAssemblyPath.generic_string());
  return true;
}

void DotNetHost::tick() {
  if (mHostTick) mHostTick();
}

int32_t DotNetHost::loadScript(
  const String &assemblyPath, const String &typeName, const String &playerAssembly, const String &playerType
) {
  if (!mHostLoadScript) return 0;

  const auto orNull = [](const String &s) { return s.empty() ? nullptr : s.c_str(); };
  return mHostLoadScript(assemblyPath.c_str(), orNull(typeName), orNull(playerAssembly), orNull(playerType));
}

int32_t DotNetHost::loadReplayTest(
  const String &assemblyPath, const String &typeName, const String &replayPath, const String &reportPath,
  const int32_t maxFrames
) {
  if (!mHostLoadReplayTest) return 0;

  return mHostLoadReplayTest(
    assemblyPath.c_str(), typeName.empty() ? nullptr : typeName.c_str(), replayPath.c_str(), reportPath.c_str(), maxFrames
  );
}

bool DotNetHost::isScriptRunning(const int32_t handle) const {
  return mHostIsScriptRunning && mHostIsScriptRunning(handle) != 0;
}

String DotNetHost::enumerateScripts(const String &directory, const bool recursive) const {
  if (!mHostEnumerateScripts) return {};

  // Two-call protocol: the first call (capacity 0) returns the size needed.
  const int32_t needed = mHostEnumerateScripts(directory.c_str(), recursive ? 1 : 0, nullptr, 0);
  if (needed <= 0) return {};

  String data(static_cast<size_t>(needed), '\0');
  const int32_t written = mHostEnumerateScripts(directory.c_str(), recursive ? 1 : 0, data.data(), needed);
  if (written != needed) return {};
  return data;
}

void DotNetHost::unloadScript(const int32_t handle) {
  if (mHostUnloadScript) mHostUnloadScript(handle);
}
