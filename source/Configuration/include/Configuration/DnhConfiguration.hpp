#pragma once

#include "Core/Types.hpp"

#include <Version.hpp>

#include <Core/MagnumMath.hpp>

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
