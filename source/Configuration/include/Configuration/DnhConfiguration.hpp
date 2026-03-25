#pragma once

#include <Version.hpp>
#include "Input/Types.hpp"

#include <Core/MagnumMath.hpp>

enum class ColorMode : uint8_t {
  COLOR_MODE_32BIT,
  COLOR_MODE_16BIT,
};

enum class ScreenMode : uint8_t {
  SCREENMODE_FULLSCREEN,
  SCREENMODE_WINDOW,
};

enum class BlendMode : uint8_t {
  MODE_BLEND_NONE,        // No blending
  MODE_BLEND_ALPHA,       // Alpha blending
  MODE_BLEND_ADD_RGB,     // Add blending, alpha ignored
  MODE_BLEND_ADD_ARGB,    // Add blending
  MODE_BLEND_MULTIPLY,    // Multiply blending
  MODE_BLEND_SUBTRACT,    // Reverse-subtract blending
  MODE_BLEND_SHADOW,      // Invert-multiply blending
  MODE_BLEND_INV_DESTRGB, // Difference blending in Ph*tosh*p
  MODE_BLEND_ALPHA_INV,   // Alpha blending, but the source color is inverted

  RESET = 0xff,
};

enum class RefreshRate: uint8_t {
  FPS_NORMAL = 0, // 1/1
  FPS_HALF,       // 1/2
  FPS_THIRD,      // 1/3
  FPS_VARIABLE,
};

//*******************************************************************
// DnhConfiguration
//*******************************************************************
struct DnhConfiguration final : Singleton<DnhConfiguration> {
private:
  friend class Singleton;
  DnhConfiguration();
public:

  static constexpr size_t MIN_SCREEN_WIDTH{150};
  static constexpr size_t MIN_SCREEN_HEIGHT{150};
  static constexpr size_t MAX_SCREEN_WIDTH{3840};
  static constexpr size_t MAX_SCREEN_HEIGHT{2160};

  ScreenMode screenMode{ScreenMode::SCREENMODE_WINDOW};
  ColorMode colorMode{ColorMode::COLOR_MODE_32BIT};

  String windowTitle;
  int screenWidth{640};
  int screenHeight{480};
  bool enableUnfocusedProcessing{false};

  uint32_t standardFps{60};
  RefreshRate fpsType{RefreshRate::FPS_NORMAL};
  int fastModeSpeed{20};

  Vec<Magnum::Vector2i> windowSizeList;
  int windowSizeIndex{0};

  bool useVSync{true};
  bool borderlessFullscreen{true};
  int multiSamples{0};

  int16_t gamepadIndex{0};
  BTreeMap<VirtualKey, Rc<InputMapping>> keyMap;
  float gamepadResponse{0.5f};

  String executableLaunchPath{DNH_EXE_NAME};

  bool showLogWindow{false};
  bool writeLogToFile{false};
  bool showCursor{true};

  path_t packageScriptPath;

  bool loadDefinitionFile();

  bool loadConfigFile();
  bool saveConfigFile();

  Rc<InputMapping> getVirtualKey(VirtualKey id);
};
