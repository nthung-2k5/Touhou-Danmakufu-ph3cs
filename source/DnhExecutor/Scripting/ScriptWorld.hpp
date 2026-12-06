#pragma once

#include "Interop/AudioInterop.hpp"
#include "Interop/DxScriptInterop.hpp"
#include "Stg/StgHarness.hpp"

namespace danmakufu {
//****************************************************************************
// ScriptWorld
//	Everything the running scripts made: the stage with its shots, enemies, items and player
//	(harness()), the render objects they drive directly (objects()) and their sound players
//	(sounds()). The C-ABI interop the scripts call takes no context, so this is the one place it
//	finds them; reset() and shutdown() let go of all three in one order.
//****************************************************************************
class ScriptWorld final : public Singleton<ScriptWorld> {
  friend class Singleton;

  StgHarness mHarness;
  ScriptObjectRegistry mObjects;
  SoundRegistry mSounds;

  ScriptWorld() = default;

public:
  StgHarness &harness() { return mHarness; }

  // The running stage, or null before initialize() and after shutdown().
  StgStageController *stage() { return mHarness.stage(); }

  ScriptObjectRegistry &objects() { return mObjects; }

  SoundRegistry &sounds() { return mSounds; }

  // Makes the stage. Idempotent.
  void initialize() { mHarness.initialize(); }

  // A fresh start for the next script (Stg_ResetStage, a stage scene ending): every object and sound
  // the scripts made goes, the render priorities they hid come back, the camera and fog return to
  // their defaults, every sound stops, and a new, empty stage is made.
  void reset();

  // Lets go of everything, the stage included. Must run while the GL context is still alive (the
  // objects own GPU buffers, the sound players the audio manager's tracks): Application::finalize
  // calls it before Graphics::shutdown.
  void shutdown();
};
} // namespace danmakufu
