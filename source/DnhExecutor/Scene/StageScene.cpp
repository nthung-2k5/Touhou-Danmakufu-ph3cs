#include "StageScene.hpp"

#include "Audio/Audio.hpp"
#include "Scripting/Interop/AudioInterop.hpp"
#include "Common/StgHarness.hpp"
#include "Core/Log.hpp"
#include "Core/Path.hpp"
#include "Scripting/Interop/DxScriptInterop.hpp"
#include "Input/Input.hpp"
#include "Input/MouseSteering.hpp"
#include "Graphics/FrameRenderer.hpp"
#include "ScriptSelectScene.hpp"

using namespace danmakufu;

StageScene::StageScene(ScriptEntry entry, ScriptEntry player) : mEntry{MOVE(entry)}, mPlayer{MOVE(player)} {
  DNH_LOG_INFO("StageScene: starting [{}]", mEntry.displayPath());

  mHandle = DotNetHost::instance().loadScript(
    (Path::getExecutableDirectory() / mEntry.assemblyPath).generic_string(), mEntry.typeName, mPlayer.assemblyPath,
    mPlayer.typeName
  );
  if (mHandle == 0) DNH_LOG_ERROR("StageScene: failed to load [{}]", mEntry.displayPath());

  watchScriptFiles();
}

void StageScene::watchScriptFiles() {
  for (const String &assembly : {mEntry.assemblyPath, mPlayer.assemblyPath}) {
    if (assembly.empty()) continue;
    Watched watched{.path = Path::getExecutableDirectory() / assembly};
    std::error_code ec;
    watched.loaded = fs::last_write_time(watched.path, ec);
    if (!ec) mWatched.push_back(MOVE(watched));
  }
}

// A build writes the DLL over a moment: a change is only acted on once the timestamp has stopped moving, so the stage
// never reloads half a file.
bool StageScene::scriptFilesChanged() {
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
  DotNetHost &host = DotNetHost::instance();
  if (mEndHandle != 0) host.unloadScript(mEndHandle);
  FrameRenderer::instance().useBackdrop(false);
  teardown();
}

void StageScene::teardown() {
  DotNetHost &host = DotNetHost::instance();
  if (mHandle != 0) host.unloadScript(mHandle);
  mHandle = 0;

  Input::instance().replayStop();
  MouseSteering::instance().release(); // (the player is going: the cursor and the keys it held come back)

  // Everything the script created: render objects, sounds, and the stage's shots/enemies/items/player.
  ScriptObjectRegistry::instance().clear();
  Dnh_ClearSubLayerVisibility(); // sub-layers a script hid for render-to-texture
  Dnh_ResetCameraAndFog();
  AudioManager::instance().stopAll();
  SoundRegistry::instance().clear();
  StgHarness::instance().shutdown();
  StgHarness::instance().initialize();
}

void StageScene::captureLastFrame() {
  // The finished picture of this frame becomes what the end scene shows behind its menu.
  FrameRenderer::instance().captureBackdrop();
}

void StageScene::startEndScene() {
  teardown();

  mEndHandle = DotNetHost::instance().loadScript(
    (Path::getExecutableDirectory() / "Danmakufu.Host.dll").generic_string(), "Danmakufu.Host.EndScene"
  );
  mPhase = Phase::Ending;
  FrameRenderer::instance().useBackdrop(true);
  if (mEndHandle == 0) {
    DNH_LOG_ERROR("StageScene: failed to start the end scene");
    SceneManager::instance().change<ScriptSelectScene>(sceneMemory().filter, sceneMemory().directory, String{});
  }
}

void StageScene::update() {
  const Input &input = Input::instance();

  // R: back to the select screen, Backspace (or F5): restart (the original's debug keys).
  if (input.getKeyState(SDL::SCANCODE_R) == KeyState::KEY_PUSH) {
    SceneManager::instance().change<ScriptSelectScene>(sceneMemory().filter, sceneMemory().directory, String{});
    return;
  }
  if (input.getKeyState(SDL::SCANCODE_BACKSPACE) == KeyState::KEY_PUSH || input.getKeyState(SDL::SCANCODE_F5) == KeyState::KEY_PUSH) {
    SceneManager::instance().change<StageScene>(mEntry, mPlayer);
    return;
  }

  DotNetHost &host = DotNetHost::instance();

  if (mPhase == Phase::Captured) {
    startEndScene(); // (a frame after the capture was queued: the picture exists now)
    return;
  }

  if (mPhase == Phase::Ending) {
    host.tick();
    ScriptObjectRegistry::instance().renderAll();

    if (!host.isScriptRunning(mEndHandle)) {
      if (sceneResult() == 2) {
        SceneManager::instance().change<StageScene>(mEntry, mPlayer); // play it again
      } else {
        SceneManager::instance().change<ScriptSelectScene>(sceneMemory().filter, sceneMemory().directory, String{});
      }
    }
    return;
  }

  if (mFrame % 60 == 59 && scriptFilesChanged()) {
    SceneManager::instance().change<StageScene>(mEntry, mPlayer);
    return;
  }

  MouseSteering::instance().update(); // (presses the player's keys for the mouse, before a recording takes them)
  host.tick();
  ScriptObjectRegistry::instance().renderAll();
  StgHarness::instance().tick();

  ++mFrame;
  if (mHandle == 0 || !host.isScriptRunning(mHandle)) {
    DNH_LOG_INFO("StageScene: [{}] finished after {} frames", mEntry.displayPath(), mFrame);

    if (mHandle == 0 || mEntry.kind == ScriptKind::Package) {
      // Never started, or a package (which has its own screens): back to the list.
      SceneManager::instance().change<ScriptSelectScene>(sceneMemory().filter, sceneMemory().directory, String{});
    } else {
      captureLastFrame();
      mPhase = Phase::Captured;
    }
  }
}
