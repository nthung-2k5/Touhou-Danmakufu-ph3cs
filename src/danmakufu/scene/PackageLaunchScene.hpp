#pragma once

#include "danmakufu/scene/Scene.hpp"
#include "danmakufu/scene/ScriptCatalog.hpp"

namespace danmakufu {
//****************************************************************************
// PackageLaunchScene
//	The first scene of a game folder: th_dnh.def names a package script ("package.scriptPath"), so there is no title menu
//	and no script select. The scene reads the script's header and hands over to StageScene. A missing script, or one that is not
//	a package, is logged and ends the program, as there is nothing else to show.
//****************************************************************************
class PackageLaunchScene final : public Scene {
  Box<ScriptCatalog> mCatalog;
  String mPath;  // the package's script file, relative to the executable
  String mEntry; // which script in it (empty = the only package there)

public:
  PackageLaunchScene();

  void update() override;
};

//****************************************************************************
// ScriptFileScene
//	The first scene when the engine is started with a script file (`dotnet run`, or a file dropped on the executable): the package
//	in it starts at once. A file with no package in it, or several, opens the script list on its folder instead (with the Play menu open if it holds one script). That list
//	is also where the package leads back to, so what went wrong in it can be read.
//****************************************************************************
class ScriptFileScene final : public Scene {
  ScriptCatalog mCatalog;
  path_t mFile;

public:
  // `file` is absolute; `directory` is its folder as ScriptCatalog names it.
  ScriptFileScene(path_t file, String directory);

  void update() override;
};

// True when th_dnh.def names a package: the executor is running one game and returns to the desktop, not the select screen.
[[nodiscard]] bool isStandaloneGame();

// Leaves a finished or aborted stage: back to the script select screen, or out of the program in a standalone game.
void leaveStage();
} // namespace danmakufu
