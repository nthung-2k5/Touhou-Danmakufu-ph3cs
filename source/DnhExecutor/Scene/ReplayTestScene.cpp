#include "ReplayTestScene.hpp"

#include "Common/StgHarness.hpp"
#include "Core/Log.hpp"
#include "Core/Path.hpp"
#include "Scripting/Interop/DxScriptInterop.hpp"
#include "Input/Input.hpp"
#include "Scripting/DotNetHost.hpp"

#include <iostream>

using namespace danmakufu;

Option<ReplayTestOptions> danmakufu::parseReplayTestOptions(const Vec<String> &args) {
  ReplayTestOptions options;
  bool requested = false;

  for (size_t i = 0; i < args.size(); ++i) {
    const String &arg = args[i];
    const auto value = [&]() -> const String * { return i + 1 < args.size() ? &args[++i] : nullptr; };

    if (arg == "--replay-test") {
      if (const String *v = value()) options.replay = fs::absolute(*v).generic_string();
      requested = true;
    } else if (arg == "--script") {
      if (const String *v = value()) options.script = *v;
    } else if (arg == "--type") {
      if (const String *v = value()) options.type = *v;
    } else if (arg == "--report") {
      if (const String *v = value()) options.report = fs::absolute(*v).generic_string();
    } else if (arg == "--max-frames") {
      if (const String *v = value()) {
        const auto [end, ec] = std::from_chars(v->data(), v->data() + v->size(), options.maxFrames);
        if (ec != std::errc{} || end != v->data() + v->size() || options.maxFrames < 0) options.maxFrames = -1;
      }
    }
  }

  if (!requested) return {};

  if (options.replay.empty() || options.script.empty() || options.maxFrames < 0) {
    std::cerr << "usage: --replay-test <replay.rpy> --script <script.dll> [--type <class>] [--report <out.json>] "
                 "[--max-frames <n>]\n";
    return {};
  }
  if (options.report.empty()) options.report = fs::absolute("replay-report.json").generic_string();
  return options;
}

ReplayTestScene::ReplayTestScene(ReplayTestOptions options) : mOptions{MOVE(options)} {
  DNH_LOG_INFO("ReplayTestScene: [{}] against [{}]", mOptions.replay, mOptions.script);

  mHandle = DotNetHost::instance().loadReplayTest(
    (Path::getExecutableDirectory() / mOptions.script).generic_string(), mOptions.type, mOptions.replay, mOptions.report,
    mOptions.maxFrames
  );
  if (mHandle == 0) {
    DNH_LOG_ERROR("ReplayTestScene: could not start the replay");
    finish();
  }
}

ReplayTestScene::~ReplayTestScene() {
  if (mHandle != 0) DotNetHost::instance().unloadScript(mHandle);
  Input::instance().replayStop();
}

void ReplayTestScene::finish() {
  if (mDone) return;
  mDone = true;

  SDL_Event quit{};
  quit.type = SDL_EVENT_QUIT;
  SDL_PushEvent(&quit);
}

void ReplayTestScene::update() {
  if (mDone) return;

  DotNetHost &host = DotNetHost::instance();

  Input::instance().replayAdvance();
  host.tick();
  ScriptObjectRegistry::instance().renderAll();
  StgHarness::instance().tick();

  if (!host.isScriptRunning(mHandle)) {
    DNH_LOG_INFO("ReplayTestScene: finished");
    finish();
  }
}
