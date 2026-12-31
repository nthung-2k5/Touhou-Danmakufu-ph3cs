#include "danmakufu/main/Application.hpp"

#include "danmakufu/core/Time.hpp"

#include "danmakufu/archive/ArchiveEncryption.hpp"
#include "danmakufu/configuration/DnhConfiguration.hpp"
#include "danmakufu/core/Path.hpp"
#include "danmakufu/file/FileManager.hpp"
#include "danmakufu/input/Input.hpp"
#include "danmakufu/Engine.hpp"
#include "danmakufu/MainWindow.hpp"
#include "danmakufu/utility/System.hpp"

#include "danmakufu/AssetRegistry.hpp"
#include "danmakufu/scripting/ScriptWorld.hpp"
#include "danmakufu/core/Log.hpp"
#include "danmakufu/text/GlyphAtlas.hpp"
#include "danmakufu/graphics/FrameRenderer.hpp"
#include "danmakufu/graphics/RenderObject.hpp"
#include "danmakufu/scene/PackageLaunchScene.hpp"
#include "danmakufu/stage/CollisionDebug.hpp"
#include "danmakufu/scene/ReplayTestScene.hpp"
#include "danmakufu/scene/Scene.hpp"
#include "danmakufu/scene/ScriptCatalog.hpp"
#include "danmakufu/scene/ScriptSelectScene.hpp"
#include "danmakufu/scene/TitleScene.hpp"
#include "danmakufu/scripting/ScriptHost.hpp"
#include "danmakufu/input/InputBindings.hpp"
#include "danmakufu/audio/Audio.hpp"
#include "danmakufu/interop/AudioInterop.hpp"
#include "danmakufu/graphics/Shader.hpp"
#include "danmakufu/debug_ui/SystemPanel.hpp"
#include "danmakufu/graphics/Texture.hpp"
#include "danmakufu/utility/FpsController.hpp"
#include "danmakufu/debug_ui/ImGuiLogWindow.hpp"

#include <quill/Frontend.h>
#include <quill/sinks/FileSink.h>

#include <fstream>

using namespace danmakufu;

namespace {
bool sReplayTest = false; // --replay-test: runs fast whatever keys are held

// --script-dir <folder> (any number of times): script folders outside script/, listed as if they were in it. `dotnet run` in a
// C# script project passes its output folder, and the DLL in it (parseStartFile).
// Read before the engine makes the executable's folder current.
Vec<String> parseScriptDirectories(const Vec<String> &args) {
  Vec<String> missing;
  for (size_t i = 0; i + 1 < args.size(); ++i) {
    if (args[i] != "--script-dir") continue;

    const path_t directory = fs::absolute(path_t{args[++i]});
    if (std::error_code ec; fs::is_directory(directory, ec)) {
      ScriptCatalog::addExtraRoot(directory);
      Path::allowRoot(directory); // its scripts load their files by absolute path (DotNetBackend: scriptDirectoryOf)
    } else {
      missing.push_back(directory.generic_string());
    }
  }
  return missing;
}

// The script file the engine was started with, and its folder as ScriptCatalog names it
struct StartFile {
  path_t file;
  String directory;
};

// A script file among the arguments (`th_dnh_ph3cs MyGame.dll`, or a file dropped on the executable): the first one that is neither
// a flag nor the value of one. Read before the engine makes the executable's folder current.
Option<StartFile> parseStartFile(const Vec<String> &args, Vec<String> &problems) {
  static constexpr auto FLAGS_WITH_VALUE = std::to_array<Str>({"--script-dir", "--collision-stats", "--replay-test", "--script", "--type",
                                                               "--player", "--player-type", "--report", "--max-frames"});
  for (size_t i = 0; i < args.size(); ++i) {
    if (args[i].starts_with('-')) {
      if (ranges::find(FLAGS_WITH_VALUE, Str{args[i]}) != FLAGS_WITH_VALUE.end()) ++i;
      continue;
    }

    const path_t file = fs::absolute(path_t{args[i]}).lexically_normal();
    std::error_code ec;
    if (!fs::is_regular_file(file, ec)) {
      problems.push_back(std::format("Script file [{}] not found", file.generic_string()));
      return None;
    }

    // In the script folder it is one of its scripts; elsewhere its folder is listed as with --script-dir
    const path_t scripts = Path::getExecutableDirectory() / ScriptCatalog::ROOT;
    const String inside = fs::relative(file.parent_path(), scripts, ec).generic_string();
    if (!ec && !inside.empty() && inside != ".." && !inside.starts_with("../") && !path_t{inside}.is_absolute()) {
      return StartFile{file, inside == "." ? String{ScriptCatalog::ROOT} : ScriptCatalog::ROOT + inside + "/"};
    }
    Path::allowRoot(file.parent_path());
    return StartFile{file, ScriptCatalog::addExtraRoot(file.parent_path())};
  }
  return None;
}

// Where script projects look for the engine they did not name (Danmakufu.Sdk: DanmakufuEngineRegistration): ph3cs/engine.txt under
// %APPDATA% (Windows), ~/Library/Application Support (macOS), $XDG_DATA_HOME or ~/.local/share (others). Empty if unknown.
path_t engineRegistrationFile() {
#ifdef _WIN32
  const wchar_t *appData = _wgetenv(L"APPDATA");
  return appData && *appData ? path_t{appData} / "ph3cs" / "engine.txt" : path_t{};
#else
  const char *home = std::getenv("HOME");
  #ifdef __APPLE__
  return home && *home ? path_t{home} / "Library" / "Application Support" / "ph3cs" / "engine.txt" : path_t{};
  #else
  if (const char *data = std::getenv("XDG_DATA_HOME"); data && *data) return path_t{data} / "ph3cs" / "engine.txt";
  return home && *home ? path_t{home} / ".local" / "share" / "ph3cs" / "engine.txt" : path_t{};
  #endif
#endif
}

// Writes this executable's path where script projects look for it, so that `dotnet run` in a project that names no engine runs this
// one. Only for an engine that runs C# scripts, and rewritten only when another engine was recorded.
void registerForScriptProjects() {
  const path_t file = engineRegistrationFile();
  if (file.empty()) return;

  const std::u8string exe = Path::getExecutablePath().u8string();
  const String content(reinterpret_cast<const char *>(exe.data()), exe.size());

  std::error_code ec;
  if (fs::exists(file, ec)) {
    std::ifstream in(file, std::ios::binary);
    const String current{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
    if (current == content) return;
  }

  fs::create_directories(file.parent_path(), ec);
  std::ofstream out(file, std::ios::binary | std::ios::trunc);
  out << content;
  if (!out) {
    DNH_LOG_WARNING("Could not record the engine's location in [{}]", file.generic_string());
    return;
  }
  DNH_LOG_INFO("Recorded the engine's location for C# script projects in [{}]", file.generic_string());
}
} // namespace

static MainWindow *window;
static Box<Engine> sEngine; // made once the window exists, destroyed before it
static Box<ImGuiLogWindow> logWindow;
static Rc<ImGuiLogWindow::EventLogPanel> eventLogSink;

// Creates the secondary log window (its own SDL window + GL context) and its tabs. The main
// window's GL context is current on entry and is made current again before returning.
static void createLogWindow() {
  logWindow = std::make_unique<ImGuiLogWindow>(WindowConfiguration{
    .title = "Log ph3cs",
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
  stage::CollisionDebug::parseOptions(args()); // --show-hitboxes, --collision-stats
  danmakufu::stage::ProgramCatalog::parseOptions(args()); // --replay-ignore-program-hash
  const Vec<String> missingScriptDirectories = parseScriptDirectories(args()); // --script-dir (logged once the log is up)
  Vec<String> startFileProblems;
  const Option<StartFile> startFile = replayTest ? None : parseStartFile(args(), startFileProblems);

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
  for (const String &directory : missingScriptDirectories) DNH_LOG_WARNING("--script-dir: [{}] is not a folder", directory);
  for (const String &problem : startFileProblems) DNH_LOG_ERROR("{}", problem);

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

  // libsodium, before the engine opens the package's archives
  if (!ArchiveEncryption::init()) {
    DNH_LOG_ERROR("Failed to initialize the archive encryption library.");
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

  Input::instance();
  applyInputBindings();

  // Files, frame pacing, graphics and the asset managers, the frame renderer, the stage, the script runtimes, the scenes
  sEngine = std::make_unique<Engine>(*window, graphicsConfig, config);

  FpsController &fps = engine().fps();
  fps.fastModeRate(static_cast<size_t>(config.fastModeSpeed) * 60U);
  if (replayTest) fps.isFastMode(true);

  if (eventLogSink) createLogWindow();

  if (replayTest) {
    engine().scenes().change<ReplayTestScene>(*replayTest);
  } else if (isStandaloneGame()) {
    // A game folder: th_dnh.def names the package to run, so the title menu and the script select are skipped.
    engine().scenes().change<PackageLaunchScene>();
  } else if (startFile) {
    // A script file (`dotnet run`): its package runs at once
    engine().scenes().change<ScriptFileScene>(startFile->file, startFile->directory);
  } else if (!ScriptCatalog::extraRoots().empty()) {
    // --script-dir: straight to that folder's scripts; Cancel goes up to the top level, then to the title
    engine().scenes().change<ScriptSelectScene>(ScriptFilter::Directory, ScriptCatalog::extraRoots().front(), String{}, false, true);
  } else {
    engine().scenes().change<TitleScene>();
  }

  // A shipped game (a th_dnh.def package) and the test runs leave the user's profile alone
  if (!replayTest && !isStandaloneGame() && engine().scriptHost().dotNetAvailable()) registerForScriptProjects();

  DNH_LOG_INFO("Application initialized.");

  return window->isInitialized();
}

bool Application::loop() {
  // The game logic runs at a fixed rate (60 per second by default, however fast the display or the machine is) - every other
  // iteration of this loop has nothing to do but wait for the next logic frame.
  // The fast-forward key (Left Ctrl, or the one SetSkipModeKey chose) runs the game at the skip rate while it is held. (A replay test
  // always runs fast.)
  {
    FpsController &fps = engine().fps();
    if (!sReplayTest) {
      const KeyState key = Input::instance().getKeyState(fps.fastModeKey());
      fps.isFastMode(key == KeyState::KEY_PUSH || key == KeyState::KEY_HOLD);
    }
  }

  const auto [renderFrame, updateFrame] = engine().fps().advance();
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
  engine().graphics().assets().update();
  const auto t1 = Clock::now();

  // The active scene (title -> script select -> stage) does its logic and enqueues everything to draw;
  // the stage scene also ticks the scripts and the STG harness. Must happen before window->loop(),
  // because FrameRenderer::render() is the only place a render pass may open.
  engine().scenes().update();
  const auto t2 = Clock::now();

  const bool running = window->loop();
  const auto t3 = Clock::now();
  const auto ms = [](const auto a, const auto b) { return std::chrono::duration<double, std::milli>(b - a).count(); };
  engine().fps().lastFrameTimes(ms(t0, t2), ms(t2, t3));
  if (profileMs > 0.0) {
    if (ms(t0, t3) > profileMs)
      DNH_LOG_INFO("Slow frame {:.1f} ms: assets {:.1f}, scripts {:.1f}, render {:.1f}", ms(t0, t3), ms(t0, t1), ms(t1, t2), ms(t2, t3));
  }

  if (logWindow) {
    if (const auto info = logWindow->infoPanel()) {
      auto &fps = engine().fps();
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
  // The log window's asset tabs point at the asset managers, so it goes before the engine; destroying its context
  // leaves none current, so hand the GL context back to the main window for the engine's teardown.
  logWindow.reset();
  eventLogSink.reset();
  window->makeCurrent();
  // In reverse order of how it was made: the scenes (a running stage tears its scripts down), the mouse steering, the
  // script runtimes, what the scripts made, ..., graphics with the asset managers - all while the GL context is alive.
  sEngine.reset();
  delete window; // destroys the GL context - every GL object must be gone (or leaked) by now
  DNH_LOG_INFO("Application finalized.");
  return true;
}
