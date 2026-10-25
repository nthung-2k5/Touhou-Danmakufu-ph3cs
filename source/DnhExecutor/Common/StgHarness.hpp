#pragma once

#include "StgStageController.hpp"
#include "StgSystem.hpp"

//****************************************************************************
// StgHarness
//	VM-free STG gameplay driver for the .NET interop path (plan M4) - bypasses the top-level
//	SystemController/SceneManager entirely (still unreachable - EDirectGraphics/EFileManager/
//	ErrorDialog gap, see plan M2.3) and StgStageController::Initialize()'s old-VM script loading
//	(bLoadScripts=false, see StgStageController.hpp). Constructs a minimal concrete
//	StgSystemController + one StgStageController directly, then exposes tick() for
//	Application::loop() to call once per frame - same "minimal direct wiring" precedent as
//	EnqueueSmokeTestSprite (M2.3) and ScriptObjectRegistry (M3/GcLib/DxScriptInterop.hpp).
//
//	Shots/enemies/items/player are created and controlled directly via new C-ABI interop
//	(Common/StgInterop.hpp) calling straight into StgShotManager/StgStageScriptObjectManager, not
//	through any script - there is no script engine driving this stage at all.
//****************************************************************************
class StgHarness final : public Singleton<StgHarness> {
  friend class Singleton;

  // DoEnd/DoRetry are StgSystemController's only pure virtuals - both are scene-transition hooks
  // (end scene / retry current stage) that need SceneManager to mean anything; there's no scene
  // to transition to here, so both are documented no-ops.
  class HarnessSystemController final : public StgSystemController {
  protected:
    void DoEnd() override {}

    void DoRetry() override {}

  public:
    // Mirrors StgSystemController::StartStgScene(Rc<StgStageStartData>) (Common/StgSystem.cpp) -
    // minus Input::instance().clearKeyState() (harmless either way) and, critically, passing
    // bLoadScripts=false through to StgStageController::Initialize() so no old-VM script ever
    // loads. stageController_/infoSystem_ are protected on the base, so only a subclass can do this.
    void startHarnessStage(Rc<StgStageStartData> startData) {
      infoSystem_->SetScene(StgSystemInformation::SCENE_STG);
      stageController_ = std::make_unique<StgStageController>(this);
      stageController_->Initialize(startData, /*bLoadScripts=*/false);
    }
  };

  StgHarness() = default;

  Box<HarnessSystemController> mSystemController;
  Rc<StgSystemInformation> mSystemInfo;

public:
  // Idempotent - a second call is a no-op, matching AssetRegistry::initialize()'s precedent.
  void initialize();

  // Must run before Graphics::instance()'s GPU device is torn down - the stage/shot/item/enemy
  // managers this owns (transitively, through mSystemController) hold Sprite2D/MeshPrimitive2D
  // render objects, which own GPU buffers. StgHarness is itself a Singleton<T>, destroyed at
  // static-destruction time in unspecified order relative to Graphics's own static - same
  // dangling-device crash class as ScriptObjectRegistry::clear(), fixed the same way: an explicit
  // teardown called from Application::finalize() while the device is still alive.
  void shutdown() { mSystemController.reset(); }

  // One frame: StgStageController::WorkMinimal() then the same collect-pass StgSystemController::
  // RenderScriptObject() uses for the real (still-unreachable) SystemController path - walks
  // Background/World/Stage, enqueuing everything into FrameRenderer for the caller's later
  // FrameRenderer::render() to actually draw.
  void tick();

  StgStageController *stage() { return mSystemController ? mSystemController->GetStageController() : nullptr; }

  bool isInitialized() const { return mSystemController != nullptr; }
};
