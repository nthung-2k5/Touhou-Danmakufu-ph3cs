#pragma once

#include "Interop/AudioInterop.hpp"
#include "Interop/DxScriptInterop.hpp"
#include "Stg/StgHarness.hpp"
#include "Stg/StgProgram.hpp"

namespace danmakufu {
//****************************************************************************
// ScriptWorld
//	Everything the running scripts made: the stage with its shots, enemies, items and player
//	(harness()), the render objects they drive directly (objects()) and their sound players
//	(sounds()). The C-ABI interop the scripts call finds them through engine().scriptWorld();
//	reset() and the destructor let go of all three in one order.
//****************************************************************************
class ScriptWorld final {
  friend class Engine; // the one owner: engine().scriptWorld()

  stg::ProgramCatalog mPrograms; // before the stage: its shots point into the compiled programs
  StgHarness mHarness;
  ScriptObjectRegistry mObjects;
  SoundRegistry mSounds;

  ScriptWorld() = default;

public:
  // Lets go of everything, the stage included. Engine destroys this object while the GL context is still alive (the
  // objects own GPU buffers) and before the asset managers (the sound players hold the audio manager's tracks).
  ~ScriptWorld();

  StgHarness &harness() { return mHarness; }

  // The running stage, or null before initialize().
  StgStageController *stage() { return mHarness.stage(); }

  ScriptObjectRegistry &objects() { return mObjects; }

  SoundRegistry &sounds() { return mSounds; }

  // The bullet programs the scripts loaded and the style names they use; kept across stages
  stg::ProgramCatalog &programs() { return mPrograms; }

  // Makes the stage. Idempotent.
  void initialize() { mHarness.initialize(); }

  // A fresh start for the next script (Stg_ResetStage, a stage scene ending): every object and sound
  // the scripts made goes, the render priorities they hid come back, the camera and fog return to
  // their defaults, every sound stops, and a new, empty stage is made.
  void reset();
};
} // namespace danmakufu
