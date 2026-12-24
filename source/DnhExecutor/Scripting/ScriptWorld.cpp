#include "ScriptWorld.hpp"

#include "Audio/Audio.hpp"

using namespace danmakufu;

void ScriptWorld::resetStage() {
  mObjects.clear();
  Dnh_ClearRenderPriorityVisibility();
  Dnh_ResetCameraAndFog();
  AudioManager::instance().stopAll();
  mSounds.clearPlayers();
  mHarness.shutdown();
  mHarness.initialize();
}

void ScriptWorld::reset() {
  resetStage();
  mSounds.clear();
}

ScriptWorld::~ScriptWorld() {
  mHarness.shutdown();
  mObjects.clear();
  mSounds.clear();
}
