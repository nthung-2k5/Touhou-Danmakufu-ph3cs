#include "ScriptWorld.hpp"

#include "Audio/Audio.hpp"
#include "Engine.hpp"
#include "Graphics/FrameRenderer.hpp"

using namespace danmakufu;

void ScriptWorld::resetStage() {
  // Tear down only Stage-scoped resources so Package UI, package BGM, and transition overlays survive stage swaps.
  mObjects.clearScope(ResourceScope::Stage);
  mSounds.clearScope(ResourceScope::Stage);

  // Restore Frame-space (World) layer visibility, camera, and fog; leave Background/Screen layers alone.
  RenderLayerStack &layers = engine().frameRenderer().layers();
  for (SubLayer &sub : layers.sublayers(RenderLayer::World)) sub.visible = true;
  Dnh_ResetCameraAndFog();

  mHarness.shutdown();
  mHarness.initialize();
}

void ScriptWorld::reset() {
  mActiveScope = ResourceScope::Package;
  mObjects.clear();
  Dnh_ClearRenderPriorityVisibility();
  Dnh_ResetCameraAndFog();
  AudioManager::instance().stopAll();
  mSounds.clear();
  engine().frameRenderer().clearTransition();
  mHarness.shutdown();
  mHarness.initialize();
}

ScriptWorld::~ScriptWorld() {
  mHarness.shutdown();
  mObjects.clear();
  mSounds.clear();
}
