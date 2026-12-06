#pragma once

#include "StgStageController.hpp"

namespace danmakufu {
class ScriptWorld;
}

//****************************************************************************
// StgHarness
//	Owns the one running stage and ticks it once per frame. Shots, enemies, items and the player are created and
//	controlled by the managed scripts through the C-ABI stage interop (Scripting/Interop/StgInterop.hpp), which calls straight into
//	the stage's managers; there is no script engine on the native side. Owned by danmakufu::ScriptWorld.
//****************************************************************************
class StgHarness final {
  friend class danmakufu::ScriptWorld;

  StgHarness() = default;

  Box<StgStageController> mStage;
  bool mPaused = false;
  bool mSlowSkip = false;

public:
  // Idempotent - a second call is a no-op.
  void initialize();

  // Must run while the GL context is alive: the stage's managers hold render objects that own GPU buffers.
  // ScriptWorld::reset() and ScriptWorld::shutdown() call it.
  void shutdown() {
    mStage.reset();
    mPaused = false;
    mSlowSkip = false;
  }

  // One frame: StgStageController::Work(), then the collect pass that enqueues everything into FrameRenderer for the
  // caller's later FrameRenderer::render() to draw.
  void tick();

  // PauseStageScene: while paused the stage does not advance (no movement, no collisions, no shot or item timers) but is
  // still collected for drawing, so what is on the screen stays on it.
  void setPaused(const bool paused) { mPaused = paused; }
  [[nodiscard]] bool isPaused() const { return mPaused; }
  void setSlowSkip(const bool skip) { mSlowSkip = skip; }

  StgStageController *stage() { return mStage.get(); }

  [[nodiscard]] bool isInitialized() const { return mStage != nullptr; }
};
