#include "danmakufu/core/Time.hpp"

#include <chrono>
#include <cstdlib>
#include "danmakufu/scene/StageScene.hpp"

#include "danmakufu/audio/Audio.hpp"
#include "danmakufu/interop/AudioInterop.hpp"
#include "danmakufu/scripting/ScriptWorld.hpp"
#include "danmakufu/core/Log.hpp"
#include "danmakufu/core/Path.hpp"
#include "danmakufu/interop/SystemInterop.hpp"
#include "danmakufu/input/Input.hpp"
#include "danmakufu/scene/MouseSteering.hpp"
#include "danmakufu/scripting/ScriptHost.hpp"
#include "danmakufu/graphics/FrameRenderer.hpp"
#include "danmakufu/scene/PackageLaunchScene.hpp"
#include "danmakufu/scene/ScriptSelectScene.hpp"
#include "danmakufu/Engine.hpp"

using namespace danmakufu;

StageScene::StageScene(ScriptEntry entry, ScriptEntry player) : mEntry{MOVE(entry)}, mPlayer{MOVE(player)} {
  DNH_LOG_INFO("StageScene: starting [{}]", mEntry.displayPath());

  // The player stays an executable-relative path, as it always was; empty = the default player.
  ScriptRef playerScript;
  if (!mPlayer.path.empty()) playerScript = {mPlayer.path, mPlayer.entry};

  engine().scriptHost().setGame(mEntry.path);
  mHandle = engine().scriptHost().loadScript(
    {(Path::getExecutableDirectory() / mEntry.path).generic_string(), mEntry.entry}, playerScript
  );
  if (mHandle == 0) DNH_LOG_ERROR("StageScene: failed to load [{}]", mEntry.displayPath());

  Dnh_SetSceneResult(0); // (what the pause menu and the end screen answer with)

  watchScriptFiles();
}

void StageScene::watchScriptFiles() {
  for (const String &assembly : {mEntry.path, mPlayer.path}) {
    if (assembly.empty()) continue;
    Watched watched{.path = Path::getExecutableDirectory() / assembly};
    std::error_code ec;
    watched.loaded = fs::last_write_time(watched.path, ec);
    if (!ec) mWatched.push_back(MOVE(watched));
  }
}

// A save can write a file over a moment: a change is only acted on once the timestamp has stopped moving, so the stage
// never reloads half a file.
bool StageScene::scriptFilesChanged() {
  // Scripts and the modules they require, as the backends have them loaded now (modules arrive as the scripts need them)
  for (SourceFile &file : engine().scriptHost().sourceFiles()) {
    if (ranges::none_of(mWatched, [&](const Watched &watched) { return watched.path == file.path; })) {
      mWatched.push_back(Watched{.path = MOVE(file.path), .loaded = file.loaded});
    }
  }

  bool changed = false;
  for (Watched &watched : mWatched) {
    std::error_code ec;
    const auto now = fs::last_write_time(watched.path, ec);
    if (ec) continue; // gone for the moment (a build deleting it first)
    if (now == watched.loaded) {
      watched.pending.reset();
    } else if (watched.pending && *watched.pending == now) {
      DNH_LOG_INFO("StageScene: [{}] changed on disk, reloading", watched.path.generic_string());
      changed = true;
    } else {
      watched.pending = now;
    }
  }
  return changed;
}

StageScene::~StageScene() {
  ScriptHost &host = engine().scriptHost();
  if (mEndHandle != 0) host.unloadScript(mEndHandle);
  engine().frameRenderer().useBackdrop(false);
  teardown();
}

void StageScene::teardown() {
  ScriptHost &host = engine().scriptHost();
  if (mHandle != 0) host.unloadScript(mHandle);
  mHandle = 0;

  Input::instance().replayStop();
  engine().mouseSteering().release(); // (the player is going: the cursor and the keys it held come back)

  // Everything the script created: render objects, sounds, and the stage's shots/enemies/items/player; and the files it kept loaded.
  engine().scriptWorld().reset();
}

void StageScene::captureLastFrame() {
  // The finished picture of this frame becomes what the end scene shows behind its menu.
  engine().frameRenderer().captureBackdrop();
}

void StageScene::startEndScene() {
  // The end screen belongs to the backend that ran the stage (teardown forgets the handle)
  const ScriptRef endScene = engine().scriptHost().endSceneFor(mHandle);
  teardown();

  mEndHandle = engine().scriptHost().loadScript(endScene);
  mPhase = Phase::Ending;
  engine().frameRenderer().useBackdrop(true);
  if (mEndHandle == 0) {
    DNH_LOG_ERROR("StageScene: failed to start the end scene");
    leaveStage();
  }
}

void StageScene::update() {
  const Input &input = Input::instance();

  // R: back to the select screen, Backspace (or F5): restart (the original's debug keys). Not in a game of its own, whose players
  // would lose their run to a stray key.
  if (!isStandaloneGame()) {
    if (input.getKeyState(SDL::SCANCODE_R) == KeyState::KEY_PUSH) {
      leaveStage();
      return;
    }
    if (input.getKeyState(SDL::SCANCODE_BACKSPACE) == KeyState::KEY_PUSH || input.getKeyState(SDL::SCANCODE_F5) == KeyState::KEY_PUSH) {
      engine().scenes().change<StageScene>(mEntry, mPlayer);
      return;
    }
  }

  ScriptHost &host = engine().scriptHost();

  if (mPhase == Phase::Captured) {
    startEndScene(); // (a frame after the capture was queued: the picture exists now)
    return;
  }

  if (mPhase == Phase::Ending) {
    host.tick();
    engine().scriptWorld().objects().renderAll();

    if (!host.isScriptRunning(mEndHandle)) {
      if (sceneResult() == 2) {
        engine().scenes().change<StageScene>(mEntry, mPlayer); // play it again
      } else {
        leaveStage();
      }
    }
    return;
  }

  if (mFrame % 60 == 59) {
    const auto watchBegan = std::chrono::steady_clock::now();
    const bool changed = scriptFilesChanged();
    const double watchMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - watchBegan).count();
    if (watchMs > 5.0) DNH_LOG_INFO("Slow script watch {:.1f} ms ({} files)", watchMs, mWatched.size());
    if (changed) {
      engine().scenes().change<StageScene>(mEntry, mPlayer);
      return;
    }
  }

  // replay recording / playback of the stage's keys (a no-op outside replays); a paused stage has no frames to record, but
  // its menu reads the real arrows
  engine().mouseSteering().update(); // (presses the player's keys for the mouse, before a recording takes them)
  Input::instance().replayAdvance(!engine().scriptWorld().harness().isPaused());
  static const double profileMs = [] {
    const char *value = std::getenv("DNH_PROFILE_FRAMES");
    return value ? std::atof(value) : 0.0;
  }();
  using Clock = std::chrono::steady_clock;
  const auto p0 = Clock::now();
  host.tick();
  const auto p1 = Clock::now();
  engine().scriptWorld().objects().renderAll();
  const auto p2 = Clock::now();
  engine().scriptWorld().harness().tick();
  const auto p3 = Clock::now();
  if (profileMs > 0.0) {
    const auto ms = [](const auto a, const auto b) { return std::chrono::duration<double, std::milli>(b - a).count(); };
    if (ms(p0, p3) > profileMs)
      DNH_LOG_INFO("Slow stage update {:.1f} ms: tick {:.1f}, renderAll {:.1f}, harness {:.1f}", ms(p0, p3), ms(p0, p1), ms(p1, p2), ms(p2, p3));
  }

  ++mFrame;
  if (mHandle == 0 || !host.isScriptRunning(mHandle)) {
    DNH_LOG_INFO("StageScene: [{}] finished after {} frames", mEntry.displayPath(), mFrame);

    // The pause menu's "stop" and "start again" end the stage by leaving their choice in the scene result: no end screen then
    const int32_t asked = sceneResult();
    Dnh_SetSceneResult(0);

    if (mHandle == 0 || mEntry.kind == ScriptKind::Package) {
      // Never started, or a package (which has its own screens): back to the list.
      leaveStage();
    } else if (asked == 1) {
      leaveStage();
    } else if (asked == 2) {
      engine().scenes().change<StageScene>(mEntry, mPlayer);
    } else {
      captureLastFrame();
      mPhase = Phase::Captured;
    }
  }
}
