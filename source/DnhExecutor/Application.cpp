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
#include "Scene/PackageLaunchScene.hpp"
#include "Common/StgCollisionDebug.hpp"
#include "Scene/ReplayTestScene.hpp"
#include "Scene/Scene.hpp"
#include "Scene/TitleScene.hpp"
#include "Scripting/ScriptHost.hpp"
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

namespace {
bool sReplayTest = false; // --replay-test: runs fast whatever keys are held
}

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
  CollisionDebug::parseOptions(args()); // --show-hitboxes, --collision-stats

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
  sReplayTest = replayTest.has_value();
  runUnfocused(config.enableUnfocusedProcessing);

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
    .scalingMode = config.scalingMode,
    .multiSamples = config.multiSamples,
    .vsync = config.useVSync,
  };

  Graphics::initialize(window, graphicsConfig);
  AssetRegistry::initialize();
  FrameRenderer::initialize();
  TextRenderer::initialize();

  Input::instance();
  applyInputBindings();

  // The scripting runtime (Luau). Failure is non-fatal (the select screen simply lists nothing).
  ScriptHost::instance().initialize();

  // The stage the scripts play on: gameplay objects are created and controlled by the
  // scripts through Scripting/Interop/StgInterop.hpp.
  StgHarness::instance().initialize();

  if (eventLogSink) createLogWindow();

  if (replayTest) {
    SceneManager::instance().change<ReplayTestScene>(*replayTest);
  } else if (isStandaloneGame()) {
    // A game folder: th_dnh.def names the package to run, so the title menu and the script select are skipped.
    SceneManager::instance().change<PackageLaunchScene>();
  } else {
    SceneManager::instance().change<TitleScene>();
  }

  DNH_LOG_INFO("Application initialized.");

  return window->isInitialized();
}

bool Application::loop() {
  // The game logic runs at a fixed rate (60 per second by default, however fast the display or the machine is) - every other
  // iteration of this loop has nothing to do but wait for the next logic frame.
  // The fast-forward key (Left Ctrl, or the one SetSkipModeKey chose) runs the game at the skip rate while it is held. (A replay test
  // always runs fast.)
  {
    FpsController &fps = FpsController::instance();
    if (!sReplayTest) {
      const KeyState key = Input::instance().getKeyState(fps.fastModeKey());
      fps.isFastMode(key == KeyState::KEY_PUSH || key == KeyState::KEY_HOLD);
    }
  }

  const auto [renderFrame, updateFrame] = FpsController::instance().advance();
  if (!updateFrame) {
    if (logWindow) logWindow->loop();
    SDL_DelayPrecise(1'000'000); // 1 ms
    return true;
  }

  // DNH_PROFILE_FRAMES=<ms> in the environment: say where the time of a frame that takes longer than that went
  static const double profileMs = [] {
    const char *value = std::getenv("DNH_PROFILE_FRAMES");
    return value ? std::atof(value) : 0.0;
  }();
  using Clock = std::chrono::steady_clock;
  const auto t0 = Clock::now();

  Input::instance().update();
  AssetRegistry::instance().update();
  const auto t1 = Clock::now();

  // The active scene (title -> script select -> stage) does its logic and enqueues everything to draw;
  // the stage scene also ticks the scripts and the STG harness. Must happen before window->loop(),
  // because FrameRenderer::render() is the only place a render pass may open.
  SceneManager::instance().update();
  const auto t2 = Clock::now();

  const bool running = window->loop();
  const auto t3 = Clock::now();
  if (profileMs > 0.0) {
    const auto ms = [](const auto a, const auto b) { return std::chrono::duration<double, std::milli>(b - a).count(); };
    if (ms(t0, t3) > profileMs)
      DNH_LOG_INFO("Slow frame {:.1f} ms: assets {:.1f}, scripts {:.1f}, render {:.1f}", ms(t0, t3), ms(t0, t1), ms(t1, t2), ms(t2, t3));
  }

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
  // ScriptObjectRegistry and StgHarness are such owners (a script-created Sprite2D's GraphicsBuffer released
  // after the device was already gone crashed).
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
