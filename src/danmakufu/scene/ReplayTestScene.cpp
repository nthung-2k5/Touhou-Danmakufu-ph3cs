#include "danmakufu/scene/ReplayTestScene.hpp"

#include "danmakufu/scripting/ScriptWorld.hpp"
#include "danmakufu/core/Log.hpp"
#include "danmakufu/core/Path.hpp"
#include "danmakufu/input/Input.hpp"
#include "danmakufu/scripting/ScriptHost.hpp"
#include "danmakufu/stage/StageController.hpp"

#include <charconv>
#include <iostream>
#include "danmakufu/Engine.hpp"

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
    } else if (arg == "--player") {
      if (const String *v = value()) options.player = *v;
    } else if (arg == "--player-type") {
      if (const String *v = value()) options.playerType = *v;
    } else if (arg == "--report") {
      if (const String *v = value()) options.report = fs::absolute(*v).generic_string();
    } else if (arg == "--invincible") {
      options.invincible = true;
    } else if (arg == "--max-frames") {
      if (const String *v = value()) {
        const auto [end, ec] = std::from_chars(v->data(), v->data() + v->size(), options.maxFrames);
        if (ec != std::errc{} || end != v->data() + v->size() || options.maxFrames < 0) options.maxFrames = -1;
      }
    }
  }

  if (!requested) return {};

  if (options.replay.empty() || options.script.empty() || options.maxFrames < 0) {
    std::cerr << "usage: --replay-test <replay.rpy> --script <script file> [--type <class>] [--player <player file> "
                 "--player-type <class>] [--report <out.json>] [--max-frames <n>]\n";
    return {};
  }
  if (options.report.empty()) options.report = fs::absolute("replay-report.json").generic_string();
  return options;
}

ReplayTestScene::ReplayTestScene(ReplayTestOptions options) : mOptions{MOVE(options)} {
  DNH_LOG_INFO("ReplayTestScene: [{}] against [{}]", mOptions.replay, mOptions.script);

  ScriptRef player;
  if (!mOptions.player.empty()) player = {mOptions.player, mOptions.playerType};

  engine().scriptHost().setGame(mOptions.script);
  mHandle = engine().scriptHost().loadReplayTest(
    {(Path::getExecutableDirectory() / mOptions.script).generic_string(), mOptions.type}, player, mOptions.replay,
    mOptions.report, mOptions.maxFrames
  );
  if (mHandle == 0) {
    DNH_LOG_ERROR("ReplayTestScene: could not start the replay");
    finish();
  }
}

ReplayTestScene::~ReplayTestScene() {
  if (mHandle != 0) engine().scriptHost().unloadScript(mHandle);
  Input::instance().replayStop();
}

void ReplayTestScene::finish() {
  if (mDone) return;
  mDone = true;

  SDL_Event quit{};
  quit.type = SDL_EVENT_QUIT;
  SDL_PushEvent(&quit);
}

// Before the stage's frame, so no hit of this frame counts. (Scripts see the player as invincible too: a player script that
// draws something while it is, draws it all along.)
void ReplayTestScene::keepPlayerInvincible() {
  stage::StageController *stage = engine().scriptWorld().stage();
  if (!stage) return;
  if (Rc<stage::PlayerObject> player = stage->GetPlayerObject()) {
    if (player->GetInvincibilityFrame() < 2) player->SetInvincibilityFrame(2);
  }
}

void ReplayTestScene::update() {
  if (mDone) return;

  ScriptHost &host = engine().scriptHost();

  Input::instance().replayAdvance();
  host.tick();
  engine().scriptWorld().objects().renderAll();
  if (mOptions.invincible) keepPlayerInvincible();
  engine().scriptWorld().harness().tick();

  if (!host.isScriptRunning(mHandle)) {
    DNH_LOG_INFO("ReplayTestScene: finished");
    finish();
  }
}
