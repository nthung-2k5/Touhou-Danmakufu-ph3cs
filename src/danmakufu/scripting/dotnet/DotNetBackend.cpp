#include "danmakufu/scripting/dotnet/DotNetBackend.hpp"

#include <mutex>
#include "danmakufu/core/Log.hpp"
#include "danmakufu/core/Path.hpp"
#include "danmakufu/scripting/dotnet/DotNetBindings.hpp"
#include "danmakufu/debug_ui/ScriptErrorOverlay.hpp"
#include "danmakufu/stage/Events.hpp"

#include <Coral/GC.hpp>

#include <fstream>
#include "danmakufu/Engine.hpp"

using namespace danmakufu;

namespace {
constexpr const char *HOST_ASSEMBLY = "Danmakufu.Host.dll";
constexpr const char *SCRIPT_BASE = "Danmakufu.DanmakufuScript";
constexpr const char *ENTRY_TYPE = "Danmakufu.Host.HostEntry";

// Where managed code is: <exe>/managed, built by the dotnet_host target
path_t managedDirectory() { return Path::getExecutableDirectory() / "managed"; }

// The script's folder as scripts see it (the old GetCurrentScriptDirectory): relative to the executable, ending with '/', or empty.
// A DLL outside the game folder (a project's own output, started with --script-dir) gets its absolute folder instead.
String scriptDirectoryOf(const path_t &dll) {
  std::error_code ec;
  const path_t relative = fs::relative(dll.parent_path(), Path::getExecutableDirectory(), ec);
  String directory = relative.generic_string();
  if (ec || relative.empty() || directory.starts_with("..")) directory = dll.parent_path().lexically_normal().generic_string();
  if (directory.empty() || directory == ".") return {};

  if (!directory.ends_with('/')) directory += '/';
  return directory;
}

// What the error panel shows of an exception's ToString(): the exception that was thrown (a script's constructor is called by
// reflection, which wraps it: the wrapper says nothing) and the first line of its trace that names a source file.
String panelText(const std::string_view exception) {
  std::string_view thrown;
  String where;
  for (size_t start = 0; start < exception.size();) {
    const size_t end = std::min(exception.find('\n', start), exception.size());
    std::string_view line = exception.substr(start, end - start);
    start = end + 1;
    if (line.ends_with('\r')) line.remove_suffix(1);

    if (const size_t inner = line.find("---> "); inner != std::string_view::npos) {
      thrown = line.substr(inner + 5); // an exception inside the one so far: the innermost is the one that matters
      where.clear();
    } else if (thrown.empty()) {
      thrown = line;
    } else if (where.empty() && line.starts_with("   at ")) {
      // "   at Namespace.Type..ctor() in C:\path\File.cs:line 12": the file's name is enough
      const size_t in = line.find(" in ");
      if (in == std::string_view::npos) continue;
      const size_t slash = line.find_last_of("/\\");
      const std::string_view file = slash == std::string_view::npos ? line.substr(in + 4) : line.substr(slash + 1);
      where = std::format("{} ({})", line.substr(3, in - 3), file);
    }
  }

  return where.empty() ? std::format("C#: {}", thrown) : std::format("C#: {}\n    {}", thrown, where);
}

Option<Vec<std::byte>> readFile(const path_t &path) {
  std::ifstream in(path, std::ios::binary | std::ios::ate);
  if (!in) return std::nullopt;

  Vec<std::byte> bytes(static_cast<size_t>(in.tellg()));
  in.seekg(0);
  in.read(reinterpret_cast<char *>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
  if (!in) return std::nullopt;
  return bytes;
}

// A script that did not even load: nothing of it runs to say so
void showLoadError(const String &path, const String &why) {
  const String file = path_t{path}.filename().generic_string();
  engine().errorOverlay().report(std::format("{} did not start: {}", file, why));
}
} // namespace

DotNetBackend::~DotNetBackend() {
  if (!mReady) return;

  // Scripts first (their contexts), then the runtime
  Vec<int32_t> handles;
  for (const auto &[handle, loaded] : mScripts) handles.push_back(handle);
  for (const int32_t handle : handles) unloadScript(handle);

  mHost.Shutdown();
}

bool DotNetBackend::initialize() {
  if (mReady) return true;

  const path_t directory = managedDirectory();
  if (!fs::exists(directory / "Coral.Managed.dll") || !fs::exists(directory / HOST_ASSEMBLY)) {
    DNH_LOG_WARNING(
      "DotNetBackend: [{}] has no Coral.Managed.dll / Danmakufu.Host.dll (build the dotnet_host target): C# scripts will not run",
      directory.generic_string()
    );
    return false;
  }

  Coral::HostSettings settings;
  settings.CoralDirectory = directory.string();
  settings.MessageFilter = Coral::MessageLevel::Warning | Coral::MessageLevel::Error;
  settings.MessageCallback = [](const std::string_view message, const Coral::MessageLevel level) {
    if (level == Coral::MessageLevel::Error) {
      DNH_LOG_ERROR("Coral: {}", message);
    } else {
      DNH_LOG_WARNING("Coral: {}", message);
    }
  };
  // What nothing in the managed host caught: an exception out of a script's constructor, for one
  settings.ExceptionCallback = [](const std::string_view message) {
    DNH_LOG_ERROR("DotNetBackend: unhandled managed exception: {}", message);
    engine().errorOverlay().report(panelText(message));
  };

  const Coral::CoralInitStatus status = mHost.Initialize(settings);
  if (status != Coral::CoralInitStatus::Success) {
    const char *reason = status == Coral::CoralInitStatus::DotNetNotFound
                           ? "no .NET runtime was found (install the .NET 11 runtime)"
                           : "Coral.Managed could not be started";
    DNH_LOG_ERROR("DotNetBackend: {}", reason);
    return false;
  }

  // Danmakufu.Host lives in a context that is never unloaded and that every script context resolves it from
  mSharedContext = mHost.CreateSharedAssemblyLoadContext("Danmakufu.Host", directory.string());
  Coral::ManagedAssembly &assembly = mSharedContext.LoadAssembly((directory / HOST_ASSEMBLY).string());
  if (assembly.GetLoadStatus() != Coral::AssemblyLoadStatus::Success) {
    DNH_LOG_ERROR("DotNetBackend: Danmakufu.Host.dll could not be loaded");
    mHost.Shutdown();
    return false;
  }

  mHostAssembly = &assembly;
  registerDotNetNatives(assembly);
  mScriptBase = &assembly.GetLocalType(SCRIPT_BASE);
  mEntryType = &assembly.GetLocalType(ENTRY_TYPE);
  mEntryType->InvokeStaticMethod<int32_t>("ConnectLog");

  mReady = true;
  DNH_LOG_INFO("DotNetBackend: initialized (managed code from {})", directory.generic_string());
  return true;
}

ScriptRef DotNetBackend::endScene() const { return {(managedDirectory() / HOST_ASSEMBLY).generic_string(), "Danmakufu.EndScene"}; }

bool DotNetBackend::handles(const String &path) const {
  String extension = path_t{path}.extension().generic_string();
  ranges::transform(extension, extension.begin(), [](const unsigned char c) { return static_cast<char>(std::tolower(c)); });
  return extension == ".dll";
}

void DotNetBackend::tick() {
  if (!mReady) return;

  // Snapshot first: a script may end (or load another) while it runs
  Vec<int32_t> handles;
  handles.reserve(mScripts.size());
  for (const auto &[handle, loaded] : mScripts) handles.push_back(handle);
  ranges::sort(handles); // the same order every run, whatever the hash map does

  for (const int32_t handle : handles) {
    const auto it = mScripts.find(handle);
    if (it == mScripts.end()) continue;

    int32_t alive = 0;
    {
      const std::scoped_lock lock{mManaged};
      alive = it->second->script.InvokeMethod<int32_t>("EngineTick");
    }
    if (alive == 0) unloadScript(handle); // done once its main loop and every task it started have finished
  }
}

double DotNetBackend::decidePlayer(const stage::PlayerDecision &decision) {
  if (!mReady || mScripts.empty()) return decision.cost;

  const std::scoped_lock lock{mManaged};
  return mEntryType->InvokeStaticMethod<double, int32_t, int32_t, int32_t, double>(
    "DecidePlayer", static_cast<int32_t>(decision.kind), static_cast<int32_t>(decision.hitObject),
    static_cast<int32_t>(decision.hitType), static_cast<double>(decision.cost)
  );
}

int32_t DotNetBackend::loadScript(const ScriptRef &script, const ScriptRef &player) {
  if (!mReady) return 0;

  std::error_code ec;
  const path_t dll = fs::absolute(path_t{script.path}, ec);
  const bool isHostScript = fs::equivalent(dll, managedDirectory() / HOST_ASSEMBLY, ec); // the engine's own scripts (the end screen)

  const std::scoped_lock lock{mManaged};

  auto loaded = std::make_unique<Loaded>();
  loaded->dll = dll;
  loaded->written = fs::last_write_time(dll, ec);

  const Coral::Type *type = nullptr;
  if (isHostScript) {
    type = &mHostAssembly->GetLocalType(script.entry);
  } else {
    const Option<Vec<std::byte>> bytes = readFile(dll);
    if (!bytes) {
      DNH_LOG_ERROR("DotNetBackend: cannot read [{}]", script.path);
      showLoadError(script.path, "the file cannot be read");
      return 0;
    }

    // Danmakufu.Host is resolved by name only: a script built against a newer API would load, then fail on the first call the
    // engine lacks. Say so up front instead.
    {
      const Coral::ScopedString pathArg{Coral::String::New(dll.generic_string())};
      const Coral::ScopedString why = mEntryType->InvokeStaticMethod<Coral::String, Coral::String>(
        "CheckApiVersion", static_cast<Coral::String>(pathArg)
      );
      if (const String reason = static_cast<std::string>(why); !reason.empty()) {
        DNH_LOG_ERROR("DotNetBackend: [{}]: {}", script.path, reason);
        showLoadError(script.path, reason);
        return 0;
      }
    }

    const String contextName = std::format("script-{}", mNextContext++);
    loaded->context = mHost.CreateAssemblyLoadContext(contextName, dll.parent_path().string());
    loaded->ownsContext = true;

    // Told before anything of the script is constructed, so that Scheduler.DirectoryOf already answers in a static field initializer
    {
      const Coral::ScopedString contextArg{Coral::String::New(contextName)};
      const Coral::ScopedString folderArg{Coral::String::New(scriptDirectoryOf(dll))};
      mEntryType->InvokeStaticMethod<int32_t, Coral::String, Coral::String>(
        "RememberContext", static_cast<Coral::String>(contextArg), static_cast<Coral::String>(folderArg)
      );
    }

    // From memory, not from the file: nothing stays locked, so the DLL can be rebuilt while the game runs. The symbols beside it
    // (a Debug build has them) go along, so that a debugger can bind breakpoints and stack traces have line numbers.
    path_t pdb = dll;
    pdb.replace_extension(".pdb");
    const Option<Vec<std::byte>> symbols = readFile(pdb);
    Coral::ManagedAssembly &assembly = loaded->context.LoadAssemblyFromMemory(
      bytes->data(), static_cast<int64_t>(bytes->size()), symbols ? symbols->data() : nullptr, symbols ? static_cast<int64_t>(symbols->size()) : 0
    );
    if (assembly.GetLoadStatus() != Coral::AssemblyLoadStatus::Success) {
      DNH_LOG_ERROR("DotNetBackend: [{}] is not a loadable .NET assembly", script.path);
      showLoadError(script.path, "not a loadable .NET assembly");
      mHost.UnloadAssemblyLoadContext(loaded->context);
      return 0;
    }

    // The named script, or else the first class that derives from DanmakufuScript
    if (!script.entry.empty()) {
      type = &assembly.GetLocalType(script.entry);
    } else {
      for (const Coral::Type &candidate : assembly.GetLocalTypes()) {
        if (candidate.IsAssignableTo(*mScriptBase) && std::string(candidate.GetFullName()) != SCRIPT_BASE) {
          type = &candidate;
          break;
        }
      }
    }
  }

  const auto fail = [&](const String &why, const bool show = true) {
    DNH_LOG_ERROR("DotNetBackend: [{}]: {}", script.path, why);
    if (show) showLoadError(script.path, why);
    if (loaded->ownsContext) mHost.UnloadAssemblyLoadContext(loaded->context);
    forgetScriptsIfIdle(); // its constructor or Initialize may have defined something before it failed
    return 0;
  };
  if (!type) return fail(script.entry.empty() ? "no DanmakufuScript class" : std::format("no class named {}", script.entry));

  loaded->script = type->CreateInstance();
  if (!loaded->script.IsValid()) return fail(std::format("could not create {}", std::string(type->GetFullName())));

  // (Coral does not marshal std::string arguments - it passes the address of the object: strings go in as Coral::String)
  const Coral::ScopedString directoryArg{Coral::String::New(scriptDirectoryOf(dll))};
  const Coral::ScopedString playerPathArg{Coral::String::New(player.path)};
  const Coral::ScopedString playerTypeArg{Coral::String::New(player.entry)};
  const int32_t started = loaded->script.InvokeMethod<int32_t, Coral::String, Coral::String, Coral::String>(
    "EngineStart", static_cast<Coral::String>(directoryArg), static_cast<Coral::String>(playerPathArg), static_cast<Coral::String>(playerTypeArg)
  );
  if (started == 0) {
    loaded->script.Destroy();
    return fail("the script failed to start (see the managed error above)", false);
  }

  const int32_t handle = mNextHandle++;
  mScripts[handle] = MOVE(loaded);
  return handle;
}

int32_t DotNetBackend::loadReplayTest(
  const ScriptRef &script, const ScriptRef &player, const String &replayPath, const String &reportPath, const int32_t maxFrames
) {
  if (!mReady) return 0;

  int32_t prepared = 0;
  {
    const std::scoped_lock lock{mManaged};
    const Coral::ScopedString replayArg{Coral::String::New(replayPath)};
    const Coral::ScopedString reportArg{Coral::String::New(reportPath)};
    prepared = mEntryType->InvokeStaticMethod<int32_t, Coral::String, Coral::String, int32_t>(
      "PrepareReplayTest", static_cast<Coral::String>(replayArg), static_cast<Coral::String>(reportArg), static_cast<int32_t>(maxFrames)
    );
  }
  if (prepared == 0) return 0;

  const int32_t handle = loadScript(script, player);
  if (handle == 0) {
    const std::scoped_lock lock{mManaged};
    mEntryType->InvokeStaticMethod("AbortReplayTest"); // so the run still ends with a report
  }
  return handle;
}

bool DotNetBackend::isScriptRunning(const int32_t handle) const { return mScripts.contains(handle); }

void DotNetBackend::unloadScript(const int32_t handle) {
  const auto it = mScripts.find(handle);
  if (it == mScripts.end()) return;

  Box<Loaded> loaded = MOVE(it->second);
  mScripts.erase(it);

  const std::scoped_lock lock{mManaged};
  release(*loaded);
  forgetScriptsIfIdle();
}

void DotNetBackend::forgetScriptsIfIdle() {
  if (mScripts.empty()) mEntryType->InvokeStaticMethod("ForgetScripts");
}

void DotNetBackend::release(Loaded &loaded) {
  loaded.script.InvokeMethod("EngineStop");
  loaded.script.Destroy();
  if (!loaded.ownsContext) return;

  const int32_t contextId = loaded.context.GetContextId();
  mHost.UnloadAssemblyLoadContext(loaded.context);

  // An unloaded context is only freed once the runtime has collected everything that pointed into it
  bool collected = false;
  for (int attempt = 0; attempt < 4 && !collected; ++attempt) {
    Coral::GC::Collect();
    Coral::GC::WaitForPendingFinalizers();
    collected = mHost.IsAssemblyLoadContextCollected(contextId).value_or(true);
  }
  if (!collected) {
    // Expected for a stage: Scheduler.LastRun keeps the finished run (the end screen saves a replay from it) until the next stage
    DNH_LOG_DEBUG("DotNetBackend: the load context of [{}] is still alive after unloading (the last run is kept for the end screen)", loaded.dll.generic_string());
  }
}

Vec<SourceFile> DotNetBackend::sourceFiles() const {
  Vec<SourceFile> files;
  for (const auto &[handle, loaded] : mScripts) files.push_back({loaded->dll, loaded->written});
  return files;
}

String DotNetBackend::enumerateScripts(const String &directory, const bool recursive) const {
  if (!mReady) return {};

  const std::scoped_lock lock{mManaged};
  // Coral does not marshal std::string arguments (it passes the address of the object): strings go in as Coral::String
  const Coral::ScopedString directoryArg{Coral::String::New(directory)};
  const Coral::ScopedString table = mEntryType->InvokeStaticMethod<Coral::String, Coral::String, int32_t>(
    "EnumerateScripts", static_cast<Coral::String>(directoryArg), static_cast<int32_t>(recursive)
  );
  String result = static_cast<std::string>(table);
  DNH_LOG_DEBUG("DotNetBackend: catalog of [{}] is {} bytes", directory, result.size());
  return result;
}
