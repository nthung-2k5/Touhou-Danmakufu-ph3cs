#pragma once

#include "Scene.hpp"
#include "ScriptCatalog.hpp"

namespace danmakufu {
//****************************************************************************
// StageScene
//	Runs one selected managed script: loads its DLL into the .NET host, then each frame ticks the script
//	coroutines, the script-created render objects and the STG stage (shots/enemies/items/collision).
//	When the script finishes the end scene follows (save replay / stop / play again); R returns to the script-select screen (the original's "return to script
//	select" key); Backspace restarts it. Everything the script created is torn down on leave.
//****************************************************************************
class StageScene final : public Scene {
  ScriptEntry mEntry;
  ScriptEntry mPlayer; // the chosen player script; empty assemblyPath = the default player
  int32_t mHandle{0};
  int mFrame{0};

  // Playing the script, then (scripts started from the list only - a package has its own screens) the end scene: the
  // stage's last picture is captured, the stage torn down and the managed EndScene run (save replay / end / play again).
  enum class Phase { Playing, Captured, Ending };
  Phase mPhase{Phase::Playing};
  int32_t mEndHandle{0};

  void teardown();
  void captureLastFrame();
  void startEndScene();

public:
  explicit StageScene(ScriptEntry entry, ScriptEntry player = {});
  ~StageScene() override;

  void update() override;
};
} // namespace danmakufu
