#include "Main/Application.hpp"

#include "Configuration/DnhConfiguration.hpp"
#include "Core/Path.hpp"
#include "File/FileManager.hpp"
#include "Input/Input.hpp"
#include "MainWindow.hpp"
#include "Utility/System.hpp"

#include "Assets/AssetRegistry.hpp"
#include "Common/StgHarness.hpp"
#include "Core/Log.hpp"
#include "Scripting/Interop/DxScriptInterop.hpp"
#include "Graphics/DxText.hpp"
#include "Graphics/FrameRenderer.hpp"
#include "Graphics/Pipeline.hpp"
#include "Graphics/RenderObject.hpp"
#include "Scene/ReplayTestScene.hpp"
#include "Scene/Scene.hpp"
#include "Scene/TitleScene.hpp"
#include "Scripting/DotNetHost.hpp"
#include "Utility/InputBindings.hpp"
#include "Audio/Audio.hpp"
#include "Scripting/Interop/AudioInterop.hpp"
#include "Graphics/Shader.hpp"
#include "Graphics/SystemPanel.hpp"
#include "Graphics/Texture.hpp"
#include "Utility/FpsController.hpp"
#include "Utility/ImGuiLogWindow.hpp"

#include <quill/Frontend.h>
#include <quill/sinks/FileSink.h>

using namespace danmakufu;

static MainWindow *window;
static Box<ImGuiLogWindow> logWindow;
static Rc<ImGuiLogWindow::EventLogPanel> eventLogSink;

// Creates the secondary log window (its own SDL window + GL context) and its tabs. The main
// window's GL context is current on entry and is made current again before returning.
static void createLogWindow() {
  logWindow = std::make_unique<ImGuiLogWindow>(WindowConfiguration{
    .title = "Log ph3sx",
    .width = 640,
    .height = 480,
    .minWidth = 320,
    .minHeight = 240,
    .vsync = false,
    .resizable = true,
  });

  if (!logWindow->isInitialized() || !logWindow->initialize(eventLogSink)) {
    DNH_LOG_ERROR("Failed to initialize the log window.");
    logWindow.reset();
    window->makeCurrent();
    return;
  }

  logWindow->positionRightOf(*window);

  // System info reads glGetString, so it must be built while a context is current.
  window->makeCurrent();
  logWindow->addPanel(std::make_shared<SystemInfoPanel>());
  logWindow->addPanel(TextureManager::instance().infoPanel());
  logWindow->addPanel(ShaderManager::instance().infoPanel());
  logWindow->addPanel(AudioManager::instance().infoPanel());

  window->makeCurrent();
}

bool Application::initialize() {
  System::testSIMDSupport();

  // --replay-test: a headless regression run (no log window, no vsync wait, as fast as the machine allows)
  const auto replayTest = parseReplayTestOptions(args());

  auto &config = DnhConfiguration::instance();
  // th_dnh.def (package/window overrides) and config.dat (saved by config.exe); both are optional and
  // fall back to the built-in defaults. Read before the log sinks are chosen below.
  config.loadDefinitionFile();
  config.loadConfigFile();
  if (replayTest) {
    config.showLogWindow = false;
    config.writeLogToFile = false;
    config.useVSync = false;
  }
  Vec<Rc<quill::Sink>> sinks;

  if (config.writeLogToFile) {
    quill::FileSinkConfig cfg;
    cfg.set_open_mode('w');

    auto fileSink = quill::Frontend::create_or_get_sink<quill::FileSink>(
      Path::getExecutableNameWithoutExtension() + ".log", cfg, quill::FileEventNotifier{}
    );
    sinks.emplace_back(fileSink);
  }

  if (config.showLogWindow) {
    // The sink must exist before Log::initialize(): quill loggers fix their sinks at creation.
    // Lines logged before the window itself is created are buffered in the sink.
    eventLogSink = ImGuiLogWindow::createEventLogSink();
    sinks.emplace_back(eventLogSink);
  }

  Log::initialize(sinks);
  DNH_LOG_INFO("Initializing application.");

  // Relative resource paths ("resource/img/...", "script/...") resolve against the executable's folder.
  FileManager::instance().reset();

  FpsController::initialize(config);
  FpsController::instance().fastModeRate(static_cast<size_t>(config.fastModeSpeed) * 60U);
  if (replayTest) FpsController::instance().isFastMode(true);

  if (config.windowTitle.empty()) {
    config.windowTitle = "東方弾幕風 ph3cs " DNH_VERSION;
  }
#ifdef _DEBUG
  config.windowTitle = "[ph3cs_DEBUG] " + config.windowTitle;
#endif

  config.showCursor ? SDL::ShowCursor() : SDL::HideCursor();

  window = new MainWindow(*this, config);
  if (!window->isInitialized()) {
    DNH_LOG_ERROR("Failed to initialize main window.");
    return false;
  }

  const GraphicsConfig graphicsConfig{
    .showWindow = true,
    .showCursor = config.showCursor,
    .bWindowed = config.screenMode == ScreenMode::WINDOWED,
    .borderlessFullscreen = config.borderlessFullscreen,
    .renderSize = {config.renderWidth, config.renderHeight},
    .windowSize = config.windowSize(),
    .colorMode = config.colorMode,
    .multiSamples = config.multiSamples,
    .vsync = config.useVSync,
  };

  Graphics::initialize(window, graphicsConfig);
  AssetRegistry::initialize();
  FrameRenderer::initialize();
  TextRenderer::initialize();

  Input::instance();
  applyInputBindings();

  // The .NET-hosted scripting runtime. Failure is non-fatal (the select screen simply lists nothing).
  DotNetHost::instance().initialize();

  // Plan M4: a VM-free StgStageController, driven directly (see Common/StgHarness.hpp) rather
  // than through the still-unreachable real SystemController/SceneManager chain (EDirectGraphics/
  // EFileManager gap - ErrorDialog's own ModalDialog gap is fixed now, but those two aren't).
  // Constructs enemy/shot/item/intersection managers with no old-VM script ever loaded - gameplay
  // objects are created/controlled directly via new interop (Scripting/Interop/StgInterop.hpp) instead.
  StgHarness::instance().initialize();

  if (eventLogSink) createLogWindow();

  if (replayTest) {
    SceneManager::instance().change<ReplayTestScene>(*replayTest);
  } else {
    SceneManager::instance().change<TitleScene>();
  }

  // TODO(scripting pass): AudioManager and the mesh manager still need wiring up. Objects/*.cpp is
  // now in the CMake target (M2.3), so this is purely about construction order, not missing
  // compilation units anymore.

  DNH_LOG_INFO("Application initialized.");

  return window->isInitialized();
}

bool Application::loop() {
  // The game logic runs at a fixed rate (60 per second by default, however fast the display or the machine is) - every other
  // iteration of this loop has nothing to do but wait for the next logic frame.
  const auto [renderFrame, updateFrame] = FpsController::instance().advance();
  if (!updateFrame) {
    if (logWindow) logWindow->loop();
    SDL_DelayPrecise(1'000'000); // 1 ms
    return true;
  }

  Input::instance().update();
  AssetRegistry::instance().update();

  // The active scene (title -> script select -> stage) does its logic and enqueues everything to draw;
  // the stage scene also ticks the .NET scripts and the STG harness. Must happen before window->loop(),
  // because FrameRenderer::render() is the only place a render pass may open.
  SceneManager::instance().update();

  const bool running = window->loop();

  if (logWindow) {
    if (const auto info = logWindow->infoPanel()) {
      auto &fps = FpsController::instance();
      info->info(0, "Update FPS", std::format("{:.1f}", fps.currentWorkFps()));
      info->info(1, "Render FPS", std::format("{:.1f}", fps.currentRenderFps()));
    }
    // Renders into its own GL context and restores the main one afterwards.
    logWindow->loop();
  }

  return running;
}

bool Application::onEvent(const SDL::Event &ev) {
  Input::instance().onEvent(ev);
  if (logWindow) logWindow->onEvent(ev);
  return window->onEvent(ev);
}

bool Application::finalize() {
  DNH_LOG_INFO("Finalizing application.");
  // Must run before the GPU device goes away - ~Texture/~Program/~GraphicsBuffer release GPU
  // resources through it. Graphics::instance() (which owns the device) is a Singleton<T>,
  // destroyed only at static-destruction time after main() returns in unspecified order relative
  // to every other Singleton<T> - so every singleton that (transitively) owns GPU resources needs
  // an explicit teardown here, inside main()'s own control flow, before that happens.
  // ScriptObjectRegistry/StgHarness found and fixed this session (real crash: a script-created
  // Sprite2D's GraphicsBuffer released after the device was already gone).
  SceneManager::instance().shutdown(); // a running stage tears down its script/objects first
  StgHarness::instance().shutdown();
  ScriptObjectRegistry::instance().clear();
  // The log window's asset tabs point at the managers, so it goes first; destroying its context
  // leaves none current, so hand the GL context back to the main window for the GL teardown below.
  logWindow.reset();
  eventLogSink.reset();
  SoundRegistry::instance().clear(); // players/sources hold the audio manager's tracks
  window->makeCurrent();
  AssetRegistry::shutdown();
  PipelineCache::instance().clear();
  UniformStream::instance().shutdown();
  delete window; // destroys the GL context - every GL object must be gone (or leaked) by now
  DNH_LOG_INFO("Application finalized.");
  return true;
}
