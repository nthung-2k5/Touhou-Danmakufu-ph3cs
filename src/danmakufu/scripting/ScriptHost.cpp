#include "danmakufu/scripting/ScriptHost.hpp"

#include "danmakufu/core/Log.hpp"
#include "danmakufu/Engine.hpp"
#include "danmakufu/text/GlyphAtlas.hpp"
#include "danmakufu/graphics/FrameRenderer.hpp"
#include "danmakufu/graphics/Graphics.hpp"
#include "danmakufu/scripting/luau/LuauBackend.hpp"
#include "danmakufu/stage/Events.hpp"
#include "danmakufu/text/TextRenderer.hpp"
#ifdef DNH_WITH_DOTNET
  #include "danmakufu/scripting/dotnet/DotNetBackend.hpp"
#endif

using namespace danmakufu;

ScriptHost::ScriptHost() : mLuau{new LuauBackend()} {
  // The order is the handle's top byte: Luau is 0, so its handles are the same whether or not the .NET backend is built in.
  mBackends.push_back(mLuau.get());
#ifdef DNH_WITH_DOTNET
  mDotNet.reset(new DotNetBackend());
  mBackends.push_back(mDotNet.get());
#endif
}

ScriptHost::~ScriptHost() {
  mBackends.clear();
  mDotNet.reset();
  mLuau.reset();
}

bool ScriptHost::initialize() {
  bool any = false;
  for (IScriptBackend *backend : mBackends) {
    if (backend->initialize()) {
      any = true;
    } else {
      DNH_LOG_WARNING("ScriptHost: the {} backend is unavailable, its scripts will not run", backend->name());
    }
  }
  return any;
}

void ScriptHost::setGame(const path_t &script) {
  String name = gameNameOf(script);
  if (name == mGameName) return;

  mGameName = MOVE(name);
  engine().graphics().textRenderer().forgetCustomFonts(); // the game before loaded them
}

void ScriptHost::tick() {
  for (IScriptBackend *backend : mBackends) {
    if (backend->isInitialized()) backend->tick();
  }
}

double ScriptHost::decidePlayer(stage::PlayerDecision decision) {
  for (IScriptBackend *backend : mBackends) {
    if (!backend->isInitialized()) continue;
    decision.cost = backend->decidePlayer(decision);
    if (decision.cost < 0) return stage::PlayerDecision::CANCELLED;
  }
  return decision.cost;
}

IScriptBackend *ScriptHost::backendFor(const String &path) const {
  for (IScriptBackend *backend : mBackends) {
    if (backend->isInitialized() && backend->handles(path)) return backend;
  }
  return nullptr;
}

bool ScriptHost::resolve(const int32_t handle, IScriptBackend *&backend, int32_t &local) const {
  if (handle <= 0) return false;

  const auto index = static_cast<size_t>(handle >> HANDLE_BITS);
  if (index >= mBackends.size() || !mBackends[index]->isInitialized()) return false;

  backend = mBackends[index];
  local = handle & HANDLE_MASK;
  return local > 0;
}

void ScriptHost::forgetLayersIfIdle() const {
  if (ranges::all_of(mBackends, [](const IScriptBackend *backend) { return backend->isIdle(); })) {
    engine().frameRenderer().layers().forgetDefined();
  }
}

int32_t ScriptHost::loadScript(const ScriptRef &script, const ScriptRef &player) {
  IScriptBackend *backend = backendFor(script.path);
  if (!backend) {
    DNH_LOG_ERROR("ScriptHost: no available script backend runs [{}]", script.path);
    return 0;
  }

  // The player is run by the same backend as the script it plays in. One written for the other runtime (a C# player chosen for a
  // Luau stage, say) cannot be: the stage gets its own default player instead of not starting at all.
  ScriptRef usedPlayer = player;
  if (!player.empty() && !backend->handles(player.path)) {
    DNH_LOG_WARNING(
      "ScriptHost: the {} backend cannot run the player script [{}]; using its default player", backend->name(), player.path
    );
    usedPlayer = {};
  }

  forgetLayersIfIdle();
  const auto index = static_cast<size_t>(ranges::find(mBackends, backend) - mBackends.begin());
  return pack(index, backend->loadScript(script, usedPlayer));
}

int32_t ScriptHost::loadReplayTest(
  const ScriptRef &script, const ScriptRef &player, const String &replayPath, const String &reportPath,
  const int32_t maxFrames
) {
  IScriptBackend *backend = backendFor(script.path);
  if (!backend) {
    DNH_LOG_ERROR("ScriptHost: no available script backend runs [{}]", script.path);
    return 0;
  }

  forgetLayersIfIdle();
  const auto index = static_cast<size_t>(ranges::find(mBackends, backend) - mBackends.begin());
  return pack(index, backend->loadReplayTest(script, player, replayPath, reportPath, maxFrames));
}

bool ScriptHost::isScriptRunning(const int32_t handle) const {
  IScriptBackend *backend = nullptr;
  int32_t local = 0;
  return resolve(handle, backend, local) && backend->isScriptRunning(local);
}

void ScriptHost::unloadScript(const int32_t handle) {
  IScriptBackend *backend = nullptr;
  int32_t local = 0;
  if (resolve(handle, backend, local)) backend->unloadScript(local);
}

ScriptRef ScriptHost::endSceneFor(const int32_t stageHandle) const {
  const auto index = static_cast<size_t>(std::max(stageHandle, 0) >> HANDLE_BITS);
  const IScriptBackend *backend = index < mBackends.size() ? mBackends[index] : mBackends.front();
  return backend->endScene();
}

bool ScriptHost::sameRuntime(const String &pathA, const String &pathB) const {
  const IScriptBackend *backend = backendFor(pathA);
  return backend && backend == backendFor(pathB);
}

Vec<SourceFile> ScriptHost::sourceFiles() const {
  Vec<SourceFile> all;
  for (const IScriptBackend *backend : mBackends) {
    if (!backend->isInitialized()) continue;
    for (SourceFile &file : backend->sourceFiles()) all.push_back(MOVE(file));
  }
  return all;
}

String ScriptHost::enumerateScripts(const String &directory, const bool recursive) const {
  String joined;
  for (const IScriptBackend *backend : mBackends) {
    if (backend->isInitialized()) joined += backend->enumerateScripts(directory, recursive);
  }
  return joined;
}
