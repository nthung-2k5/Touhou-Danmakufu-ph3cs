#pragma once

#include "danmakufu/core/Singleton.hpp"
#include "danmakufu/Version.hpp"

#include "danmakufu/core/Types.hpp"

#include <glm/vec2.hpp>

namespace danmakufu {
struct DnhConfiguration final : Singleton<DnhConfiguration> {
private:
  friend class Singleton;
  DnhConfiguration();

public:
  static constexpr size_t MIN_SCREEN_WIDTH{150};
  static constexpr size_t MIN_SCREEN_HEIGHT{150};
  static constexpr size_t MAX_SCREEN_WIDTH{3840};
  static constexpr size_t MAX_SCREEN_HEIGHT{2160};

  ScreenMode screenMode{ScreenMode::WINDOWED};
  ColorMode colorMode{ColorMode::COLOR_MODE_32BIT};
  ScalingMode scalingMode{ScalingMode::BILINEAR}; // how the frame is scaled up to the window (th_dnh.def window.scaling, config.dat)

  String windowTitle;
  int renderWidth{640};
  int renderHeight{480};
  bool enableUnfocusedProcessing{false};

  uint32_t standardFps{60};
  RefreshRate fpsType{RefreshRate::FPS_NORMAL};
  int fastModeSpeed{20};

  Vec<glm::ivec2> windowSizeList;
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
  MouseControl mouseControl{MouseControl::OFF}; // the mouse steers the player in a stage (th_dnh.def input.mouseControl, config.dat)

  path_t packageScriptPath; // th_dnh.def: package.scriptPath - run this DLL's package script instead of the title menu
  bool showFps = true;      // th_dnh.def: window.showFps - false hides the engine's "60.00fps" text (a game with its own counter)
  String packageTypeName;   // th_dnh.def: package.typeName - which script class when the DLL has several packages

  // th_dnh.def: package.archives - .dat archives (made with FileArchiver) whose files the game can open, relative to the
  // executable. A later one wins over an earlier one.
  Vec<String> packageArchives;

  // th_dnh.def: scripting.fileAccess = "sandbox" | "game" | "full". The game's author (or the user, who owns that file)
  // decides how much of the disk the scripts reach; a script cannot raise it. Anything else reads as "sandbox".
  FileAccessLevel scriptFileAccess{FileAccessLevel::SANDBOX};

  // th_dnh.def: scripting.memoryLimitMB / scripting.instructionBudget - what a runaway script may use before it is stopped (the
  // error is logged and only that script's task ends). The budget counts function calls and loop turns per task resume (a
  // frame), not time, so a script is stopped at the same point on every machine and a replay stays the same. 0 = no limit.
  u32 scriptMemoryLimitMB{512};
  u32 scriptInstructionBudget{20'000'000};

  // "sandbox" / "game" / "full" (any case); nothing for any other text.
  [[nodiscard]] static Option<FileAccessLevel> parseFileAccessLevel(Str text);
  [[nodiscard]] static const char *fileAccessLevelName(FileAccessLevel level);

  // "nearest" / "bilinear" / "bicubic" / "integer" / "sharp-bilinear" / "lanczos" / "pixel-art" (any case); nothing for any other text.
  [[nodiscard]] static Option<ScalingMode> parseScalingMode(Str text);
  [[nodiscard]] static const char *scalingModeName(ScalingMode mode);

  // "off" / "on" / "auto-slow" (any case); nothing for any other text.
  [[nodiscard]] static Option<MouseControl> parseMouseControl(Str text);
  [[nodiscard]] static const char *mouseControlName(MouseControl mode);

  bool loadDefinitionFile();

  // The same from the text of a definition file (loadDefinitionFile reads th_dnh.def and passes it here).
  bool loadDefinitionText(Str text);

  bool loadConfigFile();
  bool saveConfigFile();

  Rc<InputMapping> getVirtualKey(VirtualKey id) const;

  glm::ivec2 windowSize() const;
};
} // namespace danmakufu
