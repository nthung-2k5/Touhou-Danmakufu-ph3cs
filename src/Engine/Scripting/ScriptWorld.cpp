#include "Scripting/ScriptWorld.hpp"

#include "Audio/Audio.hpp"
#include "DebugUi/ScriptErrorOverlay.hpp"
#include "Engine.hpp"
#include "Graphics/FrameRenderer.hpp"
#include "Scripting/Interop/GraphicsInterop.hpp"
#include "Scripting/ScriptHost.hpp"

using namespace danmakufu;

stage::ProgramCatalog &stage::programCatalog() { return engine().scriptWorld().programs(); }

ScriptWorld::ScriptWorld()
    : mHarness{[this](const stage::PlayerDecision &decision) {
        // What the scripts make here is the stage's, though this may run outside their tick
        const ScopedOwner stageScope(*this, ResourceScope::Stage);
        return engine().scriptHost().decidePlayer(decision);
      }} {
  mPrograms.onProblem = [](const String &text) { engine().errorOverlay().report(text); };
}

void ScriptWorld::resetStage() {
  // Tear down only Stage-scoped resources so Package UI, package BGM, and transition overlays survive stage swaps.
  mObjects.clearScope(ResourceScope::Stage);
  mSounds.clearScope(ResourceScope::Stage);

  // Every layer of the stage frame (World) shows again; in the Background and Screen spaces only what the stage itself hid or
  // showed goes back, so a package's own choice stays.
  RenderLayerStack &layers = engine().frameRenderer().layers();
  for (const RenderLayer layer : {RenderLayer::Background, RenderLayer::Stage}) {
    for (SubLayer &sub : layers.sublayers(layer)) sub.stageVisible.reset();
  }
  for (SubLayer &sub : layers.sublayers(RenderLayer::World)) sub.setVisible(true, false);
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
