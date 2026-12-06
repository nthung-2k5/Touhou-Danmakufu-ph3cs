#include "ScriptWorld.hpp"

#include "Audio/Audio.hpp"

using namespace danmakufu;

void ScriptWorld::reset() {
  mObjects.clear();
  Dnh_ClearRenderPriorityVisibility();
  Dnh_ResetCameraAndFog();
  AudioManager::instance().stopAll();
  mSounds.clear();
  mHarness.shutdown();
  mHarness.initialize();
}

void ScriptWorld::shutdown() {
  mHarness.shutdown();
  mObjects.clear();
  mSounds.clear();
}
