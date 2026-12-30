#include "danmakufu/Engine.hpp"

#include "danmakufu/file/FileManager.hpp"
#include "danmakufu/graphics/FrameRenderer.hpp"
#include "danmakufu/graphics/Graphics.hpp"
#include "danmakufu/scene/MouseSteering.hpp"
#include "danmakufu/scene/Scene.hpp"
#include "danmakufu/debug_ui/ScriptErrorOverlay.hpp"
#include "danmakufu/scripting/ScriptHost.hpp"
#include "danmakufu/scripting/ScriptWorld.hpp"
#include "danmakufu/utility/FpsController.hpp"

#include "danmakufu/configuration/DnhConfiguration.hpp"
#include "danmakufu/core/Exception.hpp"

using namespace danmakufu;

Engine::Current::Current(Engine *engine) {
  if (sCurrent) throw Exception("Engine: only one Engine may exist at a time.");
  sCurrent = engine;
}

Engine::Current::~Current() { sCurrent = nullptr; }

// Each part is made, and set, before the next one: a part may look up the ones before it (through engine()) while it is
// being made - TextureManager looks up Graphics, for one.
Engine::Engine(const MainWindow &window, const GraphicsConfig &graphicsConfig, const DnhConfiguration &config)
    : mCurrent{this} {
  // Relative resource paths ("resource/img/...", "script/...") resolve against the executable's folder.
  mFiles.reset(new FileManager());
  mFiles->reset();
  // Before anything loads a file. One that cannot be read is logged, and the game goes on with the files there are.
  for (const String &archive : config.packageArchives) mFiles->addArchiveFile(archive);

  mFps.reset(new FpsController());
  mFps->initialize(config);

  // The GL state, the uniform stream, the asset managers (with the primary render target) and the text renderer
  mGraphics.reset(new Graphics());
  mGraphics->initialize(window, graphicsConfig);

  mFrameRenderer.reset(new FrameRenderer());
  mFrameRenderer->initialize();

  mErrorOverlay.reset(new ScriptErrorOverlay());

  // The stage the scripts play on: gameplay objects are created and controlled by the scripts through
  // interop/ (the Stg_ functions). Made before the runtimes, so it outlives them: a runtime's scripts may still let go
  // of what they made while it shuts down.
  mScriptWorld.reset(new ScriptWorld());
  mScriptWorld->initialize();

  // The script runtimes. Failure is non-fatal (the select screen simply lists nothing).
  mScriptHost.reset(new ScriptHost());
  mScriptHost->initialize();

  mMouseSteering.reset(new MouseSteering());

  // Last: its fade quad and FPS label are render objects, and a scene uses everything above.
  mScenes.reset(new SceneManager());
}

// The members are destroyed in reverse order - the scenes first (a running stage tears its scripts down), the files last.
Engine::~Engine() = default;
