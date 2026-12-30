#include "danmakufu/scripting/luau/LuauBackend.hpp"

#include "danmakufu/configuration/DnhConfiguration.hpp"
#include "danmakufu/core/Log.hpp"
#include "danmakufu/core/Path.hpp"
#include "danmakufu/scripting/luau/LuauBindings.hpp"
#include "danmakufu/interop/ObjectInterop.hpp"
#include "danmakufu/interop/MovementInterop.hpp"
#include "danmakufu/script_core/ReplayFile.hpp"
#include "danmakufu/luau/LuauCatalog.hpp"
#include "danmakufu/stage/Events.hpp"

using namespace danmakufu;

bool LuauBackend::initialize() {
  if (mRuntime) return true;

  const path_t root = Path::getExecutableDirectory();
  const FileAccessLevel access = DnhConfiguration::instance().scriptFileAccess;

  // The runtime's own library: scripts may require it, and at the "game" level may not overwrite it
  // and the engine's C ABI as the table `native`
  static const NativeLibrary LIBRARIES[] = {{"native", interopNatives()}, {"stage", stageNatives()}, {"replay", replayNatives()}};
  mRuntime = std::make_unique<LuauRuntime>(root, access, Vec<path_t>{root / "script" / "stdlib"}, LIBRARIES);

  const DnhConfiguration &config = DnhConfiguration::instance();
  mRuntime->setLimits({static_cast<usize>(config.scriptMemoryLimitMB) << 20, static_cast<i64>(config.scriptInstructionBudget)});

  // task.spawnFor: a task belongs to an object until it is deleted. A stage object is named by its handle (they carry a generation,
  // so a reused slot is not mistaken for the old object), a drawn object by DRAWN_OWNER + its handle (those are never reused).
  mRuntime->setOwnerCheck([](const i64 object) {
    if (object >= DRAWN_OWNER) return Dnh_Object_IsDeleted(static_cast<int32_t>(object - DRAWN_OWNER)) == 0;
    return Stg_Object_IsDeleted(static_cast<int32_t>(object)) == 0;
  });

  DNH_LOG_INFO("LuauBackend: initialized, scripts get {} file access", DnhConfiguration::fileAccessLevelName(access));
  if (access == FileAccessLevel::FULL) {
    DNH_LOG_WARNING(
      "LuauBackend: th_dnh.def grants scripting.fileAccess = \"full\": scripts can read and write anywhere you can. Only run "
      "scripts you trust."
    );
  }
  return true;
}

bool LuauBackend::handles(const String &path) const {
  String extension = path_t{path}.extension().generic_string();
  ranges::transform(extension, extension.begin(), [](const unsigned char c) { return static_cast<char>(std::tolower(c)); });
  return extension == ".lua" || extension == ".luau";
}

void LuauBackend::tick() {
  if (!mRuntime) return;

  // Snapshot first: a script may end (or load another) while it runs
  Vec<int32_t> handles;
  handles.reserve(mScripts.size());
  for (const auto &[handle, loaded] : mScripts) handles.push_back(handle);
  ranges::sort(handles); // the same order every run, whatever the hash map does

  for (const int32_t handle : handles) {
    const auto it = mScripts.find(handle);
    if (it == mScripts.end()) continue;

    Loaded &loaded = it->second;
    if (loaded.stage) {
      loaded.stage->tick();
      if (loaded.stage->isFinished()) unloadScript(handle);
    } else {
      loaded.script->tick();
      if (!loaded.script->running()) unloadScript(handle); // done once its main loop and every task it started have finished
    }
  }
}

double LuauBackend::decidePlayer(const stage::PlayerDecision &decision) {
  LuauStage *stage = LuauStage::current();
  return stage ? stage->decidePlayer(decision) : decision.cost;
}

int32_t LuauBackend::loadScript(const ScriptRef &script, const ScriptRef &player) {
  if (!mRuntime) return 0;

  const Option<ScriptHeader> header = readLuauScriptHeader(script.path);
  if (!header) {
    DNH_LOG_ERROR("LuauBackend: [{}] has no \"--@kind\" header, so it is a library, not a script that can be started", script.path);
    return 0;
  }

  if (!header->stage) {
    LuauScript *loaded = mRuntime->load(script.path);
    if (!loaded) return 0; // the runtime has logged why

    const int32_t handle = mNextHandle++;
    mScripts[handle] = Loaded{loaded, nullptr};
    return handle;
  }

  // Every stage records its keys, so the end scene can offer to save a replay
  LuauStageParams params;
  params.scriptPath = script.path;
  params.playerPath = player.path;
  params.header = *header;
  params.replay = StageReplay{};
  params.pauseMenu = true;
  return addStage(MOVE(params));
}

int32_t LuauBackend::loadReplayTest(
  const ScriptRef &script, const ScriptRef &player, const String &replayPath, const String &reportPath, const int32_t maxFrames
) {
  if (!mRuntime) return 0;

  const Option<ReplayFile> file = ReplayFile::load(path_t{replayPath});
  if (!file || file->stages.empty()) {
    DNH_LOG_ERROR("LuauBackend: [{}] is not a usable replay", replayPath);
    return 0;
  }

  const Option<ScriptHeader> header = readLuauScriptHeader(script.path);
  if (!header) {
    DNH_LOG_ERROR("LuauBackend: [{}] has no \"--@kind\" header", script.path);
    return 0;
  }

  LuauStageParams params;
  params.scriptPath = script.path;
  params.playerPath = player.path;
  params.header = *header;
  params.replay = file->stages[0];
  params.trace.emplace(path_t{reportPath}, maxFrames);
  return addStage(MOVE(params));
}

int32_t LuauBackend::addStage(LuauStageParams params) {
  Box<LuauStage> stage = LuauStage::start(*mRuntime, MOVE(params));
  if (!stage) return 0; // started, failed and reported by the stage itself

  const int32_t handle = mNextHandle++;
  mScripts[handle] = Loaded{nullptr, MOVE(stage)};
  return handle;
}

bool LuauBackend::isScriptRunning(const int32_t handle) const { return mScripts.contains(handle); }

void LuauBackend::unloadScript(const int32_t handle) {
  const auto it = mScripts.find(handle);
  if (it == mScripts.end()) return;

  Loaded loaded = MOVE(it->second);
  mScripts.erase(it);

  if (loaded.stage) {
    loaded.stage->release(false); // stops it if it is still going, and takes its scripts down
  } else {
    releasePackageStagesOf(loaded.script); // a stage this script was running goes with it
    mRuntime->unload(loaded.script);
  }
}

int32_t LuauBackend::startPackageStage(LuauStageParams params, TaskGroup *creator) {
  if (!mRuntime) return 0;

  Box<LuauStage> stage = LuauStage::start(*mRuntime, MOVE(params));
  if (!stage) return 0;

  const int32_t id = mNextPackageStage++;
  mPackageStages[id] = PackageStage{MOVE(stage), mRuntime->rootScript(creator)};
  return id;
}

LuauStage *LuauBackend::packageStage(const int32_t id) {
  const auto it = mPackageStages.find(id);
  return it == mPackageStages.end() ? nullptr : it->second.stage.get();
}

void LuauBackend::releasePackageStage(const int32_t id) {
  const auto it = mPackageStages.find(id);
  if (it == mPackageStages.end()) return;

  PackageStage released = MOVE(it->second);
  mPackageStages.erase(it);
  released.stage->release(!released.stage->isFinished()); // a stage that was cut short is wiped; a finished one already was
}

void LuauBackend::releasePackageStagesOf(const LuauScript *owner) {
  Vec<int32_t> ids;
  for (const auto &[id, entry] : mPackageStages) {
    if (entry.owner == owner) ids.push_back(id);
  }
  for (const int32_t id : ids) releasePackageStage(id);
}

Vec<SourceFile> LuauBackend::sourceFiles() const {
  Vec<SourceFile> files;
  if (!mRuntime) return files;
  for (const auto &[path, time] : mRuntime->loadedFiles()) files.push_back({path, time});
  return files;
}

ScriptRef LuauBackend::endScene() const {
  return {(Path::getExecutableDirectory() / "script" / "stdlib" / "internal" / "endscene.lua").generic_string(), ""};
}

String LuauBackend::enumerateScripts(const String &directory, const bool recursive) const {
  return enumerateLuauScripts(path_t{directory}, recursive);
}
