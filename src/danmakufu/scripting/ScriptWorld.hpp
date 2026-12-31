#pragma once

#include "danmakufu/interop/AudioInterop.hpp"
#include "danmakufu/interop/ObjectInterop.hpp"
#include "danmakufu/scripting/ScriptAssets.hpp"
#include "danmakufu/stage/StageWorld.hpp"
#include "danmakufu/stage/ProgramRunner.hpp"

namespace danmakufu {
//****************************************************************************
// ScriptWorld
//	Everything the running scripts made: the stage with its shots, enemies, items and player
//	(harness()), the render objects they drive directly (objects()), their sound players
//	(sounds()) and the pictures, models and shaders they keep loaded (assets()). The C-ABI interop the scripts call finds them through engine().scriptWorld();
//	reset() and the destructor let go of all of them in one order.
//****************************************************************************
class ScriptWorld final {
  friend class Engine; // the one owner: engine().scriptWorld()

  stage::ProgramCatalog mPrograms; // before the stage: its shots point into the compiled programs
  stage::StageWorld mHarness;
  ScriptObjectRegistry mObjects;
  SoundRegistry mSounds;
  ScriptAssets mAssets;
  ResourceScope mActiveScope{ResourceScope::Package};

  ScriptWorld();

public:
  // RAII guard for setting the active ownership scope while initializing or ticking a stage.
  class ScopedOwner final {
    ScriptWorld &mWorld;
    ResourceScope mPrevious;

  public:
    ScopedOwner(ScriptWorld &world, const ResourceScope scope) : mWorld{world}, mPrevious{world.mActiveScope} {
      mWorld.mActiveScope = scope;
    }
    ~ScopedOwner() { mWorld.mActiveScope = mPrevious; }
    ScopedOwner(const ScopedOwner &) = delete;
    ScopedOwner &operator=(const ScopedOwner &) = delete;
  };

  [[nodiscard]] ResourceScope activeScope() const { return mActiveScope; }
  void setActiveScope(const ResourceScope scope) { mActiveScope = scope; }
  // Lets go of everything, the stage included. Engine destroys this object while the GL context is still alive (the
  // objects own GPU buffers) and before the asset managers (the sound players hold the audio manager's tracks).
  ~ScriptWorld();

  stage::StageWorld &harness() { return mHarness; }

  // The running stage, or null before initialize().
  stage::StageController *stage() { return mHarness.stage(); }

  ScriptObjectRegistry &objects() { return mObjects; }

  SoundRegistry &sounds() { return mSounds; }

  ScriptAssets &assets() { return mAssets; }

  // The bullet programs the scripts loaded and the style names they use; kept across stages
  stage::ProgramCatalog &programs() { return mPrograms; }

  // Makes the stage. Idempotent.
  void initialize() { mHarness.initialize(); }

  // A fresh start for the next stage (Stg_ResetStage: a stage a package started has ended): every object and sound object the
  // scripts made goes, the render priorities they hid come back, the camera and fog return to their defaults, every sound stops,
  // and a new, empty stage is made. The files the scripts preloaded stay: the package may have loaded them for all its stages.
  void resetStage();

  // A fresh start for the next script (a stage scene closing): resetStage(), and the sound files, pictures, models and
  // shaders the script kept loaded go too, as the script that would unload them is gone.
  void reset();
};
} // namespace danmakufu
