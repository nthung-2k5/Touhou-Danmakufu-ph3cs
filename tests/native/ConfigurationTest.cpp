#include <doctest/doctest.h>

#include "Configuration/DnhConfiguration.hpp"

#include "Core/Path.hpp"

namespace {
// DnhConfiguration reads and writes config.dat next to the executable. For DnhTests that is the build
// tree, not the game's folder. The singleton is process-wide, so every field a test changes is put back.
class ConfigSandbox {
public:
  ConfigSandbox() {
    fs::remove(path());
    auto &c = DnhConfiguration::instance();
    mScreenMode = c.screenMode;
    mColorMode = c.colorMode;
    mScalingMode = c.scalingMode;
    mFpsType = c.fpsType;
    mWindowSizeIndex = c.windowSizeIndex;
    mUseVSync = c.useVSync;
    mBorderless = c.borderlessFullscreen;
    mMultiSamples = c.multiSamples;
    mLaunchPath = c.executableLaunchPath;
    mGamepadIndex = c.gamepadIndex;
    mGamepadResponse = c.gamepadResponse;
    mShowLog = c.showLogWindow;
    mWriteLog = c.writeLogToFile;
    mShowCursor = c.showCursor;
    mMouseControl = c.mouseControl;
    mKeyMap = c.keyMap;
  }

  ConfigSandbox(const ConfigSandbox &) = delete;
  ConfigSandbox &operator=(const ConfigSandbox &) = delete;

  ~ConfigSandbox() {
    fs::remove(path());
    auto &c = DnhConfiguration::instance();
    c.screenMode = mScreenMode;
    c.colorMode = mColorMode;
    c.scalingMode = mScalingMode;
    c.fpsType = mFpsType;
    c.windowSizeIndex = mWindowSizeIndex;
    c.useVSync = mUseVSync;
    c.borderlessFullscreen = mBorderless;
    c.multiSamples = mMultiSamples;
    c.executableLaunchPath = mLaunchPath;
    c.gamepadIndex = mGamepadIndex;
    c.gamepadResponse = mGamepadResponse;
    c.showLogWindow = mShowLog;
    c.writeLogToFile = mWriteLog;
    c.showCursor = mShowCursor;
    c.mouseControl = mMouseControl;
    c.keyMap = mKeyMap;
  }

  static path_t path() { return Path::getExecutableDirectory() / "config.dat"; }

private:
  ScreenMode mScreenMode{};
  ColorMode mColorMode{};
  ScalingMode mScalingMode{};
  MouseControl mMouseControl{};
  RefreshRate mFpsType{};
  int mWindowSizeIndex{};
  bool mUseVSync{}, mBorderless{}, mShowLog{}, mWriteLog{}, mShowCursor{};
  int mMultiSamples{};
  String mLaunchPath;
  int16_t mGamepadIndex{};
  float mGamepadResponse{};
  BTreeMap<VirtualKey, Rc<InputMapping>> mKeyMap;
};
} // namespace

TEST_CASE("configuration: saved settings are loaded back") {
  const ConfigSandbox sandbox;
  auto &cfg = DnhConfiguration::instance();

  cfg.screenMode = ScreenMode::FULLSCREEN;
  cfg.colorMode = ColorMode::COLOR_MODE_16BIT;
  cfg.scalingMode = ScalingMode::PIXEL_ART;
  cfg.fpsType = RefreshRate::FPS_HALF;
  cfg.windowSizeIndex = 2;
  cfg.useVSync = false;
  cfg.borderlessFullscreen = false;
  cfg.multiSamples = 4;
  cfg.executableLaunchPath = "custom_launcher.exe";
  cfg.gamepadIndex = 3;
  cfg.gamepadResponse = 0.75f;
  cfg.showLogWindow = true;
  cfg.writeLogToFile = true;
  cfg.showCursor = false;
  cfg.mouseControl = MouseControl::AUTO_SLOW;
  cfg.keyMap[VirtualKey::KEY_SHOT] = std::make_shared<InputMapping>(SDL::SCANCODE_A, 3, SDL::GAMEPAD_BUTTON_NORTH);

  REQUIRE(cfg.saveConfigFile());
  REQUIRE(fs::is_regular_file(ConfigSandbox::path()));

  // forget everything, then load it back
  cfg.screenMode = ScreenMode::WINDOWED;
  cfg.colorMode = ColorMode::COLOR_MODE_32BIT;
  cfg.scalingMode = ScalingMode::BILINEAR;
  cfg.fpsType = RefreshRate::FPS_NORMAL;
  cfg.windowSizeIndex = 0;
  cfg.useVSync = true;
  cfg.borderlessFullscreen = true;
  cfg.multiSamples = 0;
  cfg.executableLaunchPath = "other.exe";
  cfg.gamepadIndex = 0;
  cfg.gamepadResponse = 0.5f;
  cfg.showLogWindow = false;
  cfg.writeLogToFile = false;
  cfg.showCursor = true;
  cfg.mouseControl = MouseControl::OFF;
  cfg.keyMap[VirtualKey::KEY_SHOT] = std::make_shared<InputMapping>(SDL::SCANCODE_Z, 0, SDL::GAMEPAD_BUTTON_SOUTH);

  REQUIRE(cfg.loadConfigFile());

  CHECK(cfg.screenMode == ScreenMode::FULLSCREEN);
  CHECK(cfg.colorMode == ColorMode::COLOR_MODE_16BIT);
  CHECK(cfg.scalingMode == ScalingMode::PIXEL_ART);
  CHECK(cfg.fpsType == RefreshRate::FPS_HALF);
  CHECK(cfg.windowSizeIndex == 2);
  CHECK_FALSE(cfg.useVSync);
  CHECK_FALSE(cfg.borderlessFullscreen);
  CHECK(cfg.multiSamples == 4);
  CHECK(cfg.executableLaunchPath == "custom_launcher.exe");
  CHECK(cfg.gamepadIndex == 3);
  CHECK(cfg.gamepadResponse == doctest::Approx(0.75f));
  CHECK(cfg.showLogWindow);
  CHECK(cfg.writeLogToFile);
  CHECK_FALSE(cfg.showCursor);
  CHECK(cfg.mouseControl == MouseControl::AUTO_SLOW);

  const Rc<InputMapping> shot = cfg.getVirtualKey(VirtualKey::KEY_SHOT);
  REQUIRE(shot != nullptr);
  CHECK(shot->scancode == SDL::SCANCODE_A);
  CHECK(shot->gamepadButton == SDL::GAMEPAD_BUTTON_NORTH);
  CHECK(shot->gamepadIndex == 3);
}

TEST_CASE("configuration: loading without a saved file changes nothing") {
  const ConfigSandbox sandbox;
  auto &cfg = DnhConfiguration::instance();
  cfg.multiSamples = 8;

  CHECK_FALSE(cfg.loadConfigFile());
  CHECK(cfg.multiSamples == 8);
}

TEST_CASE("configuration: an empty saved launcher path falls back to the default executable") {
  const ConfigSandbox sandbox;
  auto &cfg = DnhConfiguration::instance();

  cfg.executableLaunchPath = "";
  REQUIRE(cfg.saveConfigFile());
  cfg.executableLaunchPath = "x.exe";
  REQUIRE(cfg.loadConfigFile());

  CHECK(cfg.executableLaunchPath == DNH_EXE_NAME);
}

TEST_CASE("configuration: the window size list scales the render size") {
  const auto &cfg = DnhConfiguration::instance();
  REQUIRE(cfg.windowSizeList.size() == 4);
  CHECK(cfg.windowSizeList[0] == glm::ivec2{640, 480});
  CHECK(cfg.windowSizeList[3] == glm::ivec2{1280, 960});
}

TEST_CASE("configuration: scaling mode names") {
  using Config = DnhConfiguration;
  for (const ScalingMode mode : {ScalingMode::NEAREST, ScalingMode::BILINEAR, ScalingMode::BICUBIC, ScalingMode::INTEGER,
                                 ScalingMode::SHARP_BILINEAR, ScalingMode::LANCZOS, ScalingMode::PIXEL_ART}) {
    CHECK(Config::parseScalingMode(Config::scalingModeName(mode)) == mode);
  }
  CHECK(Config::parseScalingMode("Sharp-Bilinear") == ScalingMode::SHARP_BILINEAR);
  CHECK(Config::parseScalingMode("PIXEL-ART") == ScalingMode::PIXEL_ART);
  CHECK_FALSE(Config::parseScalingMode("xbr").has_value());
}

TEST_CASE("configuration: th_dnh.def names the default scaling mode") {
  const ConfigSandbox sandbox;
  auto &cfg = DnhConfiguration::instance();

  cfg.scalingMode = ScalingMode::BILINEAR;
  REQUIRE(cfg.loadDefinitionText("[window]\nscaling = \"integer\"\n"));
  CHECK(cfg.scalingMode == ScalingMode::INTEGER);

  // an unknown name keeps what was there
  REQUIRE(cfg.loadDefinitionText("[window]\nscaling = \"xbr\"\n"));
  CHECK(cfg.scalingMode == ScalingMode::INTEGER);
}

TEST_CASE("configuration: th_dnh.def's window size list replaces the default sizes") {
  const ConfigSandbox sandbox;
  auto &cfg = DnhConfiguration::instance();
  const auto before = cfg.windowSizeList;

  REQUIRE(cfg.loadDefinitionText("[window]\nsizeList = [\"960x540\", \"1280x720\"]\n"));
  REQUIRE(cfg.windowSizeList.size() == 2);
  CHECK(cfg.windowSizeList[0] == glm::ivec2{960, 540});

  // no list: multiples of the frame size, of this file's frame size
  REQUIRE(cfg.loadDefinitionText("[window]\nwidth = 320\nheight = 240\n"));
  REQUIRE(cfg.windowSizeList.size() == 4);
  CHECK(cfg.windowSizeList[0] == glm::ivec2{320, 240});
  CHECK(cfg.windowSizeList[3] == glm::ivec2{640, 480});

  REQUIRE(cfg.loadDefinitionText("[window]\n"));
  CHECK(cfg.windowSizeList == before);
  CHECK(cfg.renderWidth == 640);
}

TEST_CASE("configuration: mouse control names and th_dnh.def default") {
  using Config = DnhConfiguration;
  for (const MouseControl mode : {MouseControl::OFF, MouseControl::ON, MouseControl::AUTO_SLOW}) {
    CHECK(Config::parseMouseControl(Config::mouseControlName(mode)) == mode);
  }
  CHECK(Config::parseMouseControl("Auto-Slow") == MouseControl::AUTO_SLOW);
  CHECK_FALSE(Config::parseMouseControl("always").has_value());

  const ConfigSandbox sandbox;
  auto &cfg = Config::instance();
  cfg.mouseControl = MouseControl::OFF;
  REQUIRE(cfg.loadDefinitionText("[input]\nmouseControl = \"on\"\n"));
  CHECK(cfg.mouseControl == MouseControl::ON);

  REQUIRE(cfg.loadDefinitionText("[input]\nmouseControl = \"always\"\n"));
  CHECK(cfg.mouseControl == MouseControl::ON); // an unknown name keeps what was there
}
