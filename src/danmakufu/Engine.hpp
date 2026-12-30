#pragma once

#include "danmakufu/core/Types.hpp"

#include <cassert>

namespace danmakufu {
struct DnhConfiguration;
class FileManager;
class FpsController;
class FrameRenderer;
class Graphics;
class MainWindow;
class MouseSteering;
class SceneManager;
class ScriptErrorOverlay;
class ScriptHost;
class ScriptWorld;
struct GraphicsConfig;

//****************************************************************************
// Engine
//	The parts of the executor that live as long as its window: files, frame pacing, graphics (with
//	the asset managers), the frame renderer, the script error panel, what the scripts made, the
//	script runtimes, the mouse steering and the scenes. Application::initialize makes it once the
//	window exists and Application::finalize destroys it before the window, so everything holding GL
//	objects lets go while the GL context is still alive.
//
//	The parts are made in the order they are declared below (each may use the ones before it) and
//	destroyed in the reverse order (each may still use the ones before it while it goes). engine()
//	finds the current Engine from anywhere - the C-ABI interop the scripts call takes no context -
//	and stays valid until the last part is gone.
//
//	The configuration (DnhConfiguration) and the input (Input) are not parts: they live in
//	libraries the configuration tool shares, and are read before the window is made.
//****************************************************************************
class Engine final {
  // Declared first, so it is made first and destroyed last: engine() works while the parts are made and destroyed.
  struct Current {
    explicit Current(Engine *engine);
    ~Current();
  } mCurrent;

  Box<FileManager> mFiles;
  Box<FpsController> mFps;
  Box<Graphics> mGraphics;
  Box<FrameRenderer> mFrameRenderer;
  Box<ScriptErrorOverlay> mErrorOverlay;
  Box<ScriptWorld> mScriptWorld;
  Box<ScriptHost> mScriptHost;
  Box<MouseSteering> mMouseSteering;
  Box<SceneManager> mScenes;

  static inline Engine *sCurrent = nullptr;
  friend Engine &engine();

public:
  Engine(const MainWindow &window, const GraphicsConfig &graphicsConfig, const DnhConfiguration &config);
  ~Engine();

  Engine(const Engine &) = delete;
  Engine &operator=(const Engine &) = delete;

  // Game files: the folder of the executable and the archives a script added.
  FileManager &files() { return *mFiles; }

  FpsController &fps() { return *mFps; }

  Graphics &graphics() { return *mGraphics; }

  FrameRenderer &frameRenderer() { return *mFrameRenderer; }

  ScriptErrorOverlay &errorOverlay() { return *mErrorOverlay; }

  // What the scripts made: the stage, their render objects and their sound players.
  ScriptWorld &scriptWorld() { return *mScriptWorld; }

  // The script runtimes (Luau, and .NET when built in).
  ScriptHost &scriptHost() { return *mScriptHost; }

  MouseSteering &mouseSteering() { return *mMouseSteering; }

  SceneManager &scenes() { return *mScenes; }
};

// The current Engine. Only while one exists: from the start of Application::initialize's making it to the end of
// Application::finalize's destroying it.
inline Engine &engine() {
  assert(Engine::sCurrent && "engine() called while no Engine exists");
  return *Engine::sCurrent;
}
} // namespace danmakufu
