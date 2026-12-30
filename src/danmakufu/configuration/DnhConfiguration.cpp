#include "danmakufu/configuration/DnhConfiguration.hpp"

#include "danmakufu/core/Macros.hpp"

#include <limits>
#include <regex>

#include "danmakufu/configuration/RecordBuffer.hpp"

#include "danmakufu/core/Log.hpp"
#include "danmakufu/core/Path.hpp"

#define TOML_EXCEPTIONS 0
#include <toml++/toml.h>

#include <memory>

using namespace danmakufu;

using namespace std::string_view_literals;
using namespace glm;

DnhConfiguration::DnhConfiguration() {
  auto addKey = [&](const VirtualKey key, InputMapping &&map) {
    keyMap[key] = std::make_shared<InputMapping>(MOVE(map));
  };

  addKey(VirtualKey::KEY_LEFT, InputMapping(SDL::SCANCODE_LEFT, 0, SDL::GAMEPAD_BUTTON_DPAD_LEFT));
  addKey(VirtualKey::KEY_RIGHT, InputMapping(SDL::SCANCODE_RIGHT, 0, SDL::GAMEPAD_BUTTON_DPAD_RIGHT));
  addKey(VirtualKey::KEY_UP, InputMapping(SDL::SCANCODE_UP, 0, SDL::GAMEPAD_BUTTON_DPAD_UP));
  addKey(VirtualKey::KEY_DOWN, InputMapping(SDL::SCANCODE_DOWN, 0, SDL::GAMEPAD_BUTTON_DPAD_DOWN));

  addKey(VirtualKey::KEY_OK, InputMapping(SDL::SCANCODE_Z, 0, SDL::GAMEPAD_BUTTON_SOUTH));
  addKey(VirtualKey::KEY_CANCEL, InputMapping(SDL::SCANCODE_X, 0, SDL::GAMEPAD_BUTTON_EAST));

  addKey(VirtualKey::KEY_SHOT, InputMapping(SDL::SCANCODE_Z, 0, SDL::GAMEPAD_BUTTON_SOUTH));
  addKey(VirtualKey::KEY_BOMB, InputMapping(SDL::SCANCODE_X, 0, SDL::GAMEPAD_BUTTON_EAST));
  addKey(VirtualKey::KEY_SLOWMOVE, InputMapping(SDL::SCANCODE_LSHIFT, 0, SDL::GAMEPAD_BUTTON_WEST));
  addKey(VirtualKey::KEY_USER1, InputMapping(SDL::SCANCODE_C, 0, SDL::GAMEPAD_BUTTON_NORTH));
  addKey(VirtualKey::KEY_USER2, InputMapping(SDL::SCANCODE_V, 0, SDL::GAMEPAD_BUTTON_LEFT_SHOULDER));

  addKey(VirtualKey::KEY_PAUSE, InputMapping(SDL::SCANCODE_ESCAPE, 0, SDL::GAMEPAD_BUTTON_RIGHT_SHOULDER));

  for (const float mult : {1.0f, 1.25f, 1.5f, 2.0f}) {
    windowSizeList.push_back({static_cast<int>(renderWidth * mult), static_cast<int>(renderHeight * mult)});
  }
}

Option<FileAccessLevel> DnhConfiguration::parseFileAccessLevel(const Str text) {
  const auto is = [&](const Str name) {
    return ranges::equal(text, name, [](const char a, const char b) {
      return std::tolower(static_cast<unsigned char>(a)) == b;
    });
  };

  if (is("sandbox")) return FileAccessLevel::SANDBOX;
  if (is("game")) return FileAccessLevel::GAME;
  if (is("full")) return FileAccessLevel::FULL;
  return {};
}

const char *DnhConfiguration::fileAccessLevelName(const FileAccessLevel level) {
  switch (level) {
  case FileAccessLevel::SANDBOX:
    return "sandbox";
  case FileAccessLevel::GAME:
    return "game";
  case FileAccessLevel::FULL:
    return "full";
  }
  return "sandbox";
}

Option<ScalingMode> DnhConfiguration::parseScalingMode(const Str text) {
  const auto is = [&](const Str name) {
    return ranges::equal(text, name, [](const char a, const char b) {
      return std::tolower(static_cast<unsigned char>(a)) == b;
    });
  };

  if (is("nearest")) return ScalingMode::NEAREST;
  if (is("bilinear")) return ScalingMode::BILINEAR;
  if (is("bicubic")) return ScalingMode::BICUBIC;
  if (is("integer")) return ScalingMode::INTEGER;
  if (is("sharp-bilinear")) return ScalingMode::SHARP_BILINEAR;
  if (is("lanczos")) return ScalingMode::LANCZOS;
  if (is("pixel-art")) return ScalingMode::PIXEL_ART;
  return {};
}

const char *DnhConfiguration::scalingModeName(const ScalingMode mode) {
  switch (mode) {
  case ScalingMode::NEAREST:
    return "nearest";
  case ScalingMode::BILINEAR:
    return "bilinear";
  case ScalingMode::BICUBIC:
    return "bicubic";
  case ScalingMode::INTEGER:
    return "integer";
  case ScalingMode::SHARP_BILINEAR:
    return "sharp-bilinear";
  case ScalingMode::LANCZOS:
    return "lanczos";
  case ScalingMode::PIXEL_ART:
    return "pixel-art";
  }
  return "bilinear";
}

Option<MouseControl> DnhConfiguration::parseMouseControl(const Str text) {
  const auto is = [&](const Str name) {
    return ranges::equal(text, name, [](const char a, const char b) {
      return std::tolower(static_cast<unsigned char>(a)) == b;
    });
  };

  if (is("off")) return MouseControl::OFF;
  if (is("on")) return MouseControl::ON;
  if (is("auto-slow")) return MouseControl::AUTO_SLOW;
  return {};
}

const char *DnhConfiguration::mouseControlName(const MouseControl mode) {
  switch (mode) {
  case MouseControl::OFF:
    return "off";
  case MouseControl::ON:
    return "on";
  case MouseControl::AUTO_SLOW:
    return "auto-slow";
  }
  return "off";
}

bool DnhConfiguration::loadDefinitionFile() {
  std::ifstream file{Path::getExecutableDirectory() / "th_dnh.def", std::ios::binary};
  if (!file) {
    DNH_LOG_WARNING("Failed to open definition file th_dnh.def");
    return false;
  }

  const String text{std::istreambuf_iterator<char>{file}, std::istreambuf_iterator<char>{}};
  return loadDefinitionText(text);
}

bool DnhConfiguration::loadDefinitionText(const Str text) {
  toml::parse_result result = toml::parse(text);
  if (!result) {
    DNH_LOG_ERROR("Failed to parse definition file th_dnh.def: {}", result.error().description());
    return false;
  }

  auto table = MOVE(result).table();

  // Fail closed: a typo must not widen what scripts can touch.
  scriptFileAccess = FileAccessLevel::SANDBOX;
  if (const auto level = table.at_path("scripting.fileAccess").value<Str>()) {
    if (const auto parsed = parseFileAccessLevel(*level)) {
      scriptFileAccess = *parsed;
    } else {
      DNH_LOG_WARNING("th_dnh.def: scripting.fileAccess = \"{}\" is not sandbox, game or full; using sandbox", *level);
    }
  }

  const auto readLimit = [&](const char *key, const u32 fallback) {
    const auto value = table.at_path(key).value<int64_t>();
    if (!value) return fallback;
    if (*value < 0 || *value > std::numeric_limits<u32>::max()) {
      DNH_LOG_WARNING("th_dnh.def: {} = {} is out of range; using {}", key, *value, fallback);
      return fallback;
    }
    return static_cast<u32>(*value);
  };
  scriptMemoryLimitMB = readLimit("scripting.memoryLimitMB", 512);
  scriptInstructionBudget = readLimit("scripting.instructionBudget", 20'000'000);

  packageScriptPath = table.at_path("package.scriptPath")
                        .value<Str>()
                        .transform([](const Str &path) { return Path::getExecutableDirectory() / path; })
                        .value_or("");

  packageTypeName = table.at_path("package.typeName").value_or("");

  packageArchives.clear();
  if (const auto archives = table.at_path("package.archives")) {
    const auto *list = archives.as_array();
    if (!list) DNH_LOG_WARNING("th_dnh.def: package.archives is not a list of file names; no archive is loaded");
    for (size_t i = 0; list && i < list->size(); ++i) {
      if (const auto name = (*list)[i].value<String>()) {
        packageArchives.push_back(*name);
      } else {
        DNH_LOG_WARNING("th_dnh.def: package.archives: item {} is not a file name", i + 1);
      }
    }
  }

  windowTitle = table.at_path("window.title").value_or("");
  showFps = table.at_path("window.showFps").value_or(true);
  renderWidth = table.at_path("window.width")
                  .value<int>()
                  .transform([](const int w) { return std::clamp<int>(w, MIN_SCREEN_WIDTH, MAX_SCREEN_WIDTH); })
                  .value_or(640);

  renderHeight = table.at_path("window.height")
                   .value<int>()
                   .transform([](const int h) { return std::clamp<int>(h, MIN_SCREEN_HEIGHT, MAX_SCREEN_HEIGHT); })
                   .value_or(480);

  standardFps = table.at_path("window.fps")
                  .value<int>()
                  .transform([](const int fps) { return std::max(fps, 1); })
                  .value_or(60);

  fastModeSpeed = table.at_path("window.skipRate")
                    .value<int>()
                    .transform([](const int speed) { return std::clamp<int>(speed, 1, 50); })
                    .value_or(20);

  enableUnfocusedProcessing = table.at_path("window.unfocusedProcessing").value_or(false);

  // The game's default; the player's own choice (config.dat, read after this) wins.
  if (const auto name = table.at_path("input.mouseControl").value<Str>()) {
    if (const auto parsed = parseMouseControl(*name)) {
      mouseControl = *parsed;
    } else {
      DNH_LOG_WARNING("th_dnh.def: input.mouseControl = \"{}\" is not off, on or auto-slow; using off", *name);
    }
  }

  if (const auto name = table.at_path("window.scaling").value<Str>()) {
    if (const auto parsed = parseScalingMode(*name)) {
      scalingMode = *parsed;
    } else {
      DNH_LOG_WARNING(
        "th_dnh.def: window.scaling = \"{}\" is not nearest, bilinear, bicubic, integer, sharp-bilinear, lanczos or pixel-art; using bilinear", *name
      );
    }
  }

  auto addWindowSize = [&](Vec<ivec2> &listSize, const int width, const int height) {
    const ivec2 size = {std::clamp<int>(width, MIN_SCREEN_WIDTH, MAX_SCREEN_WIDTH),
                        std::clamp<int>(height, MIN_SCREEN_HEIGHT, MAX_SCREEN_HEIGHT)};
    listSize.push_back(size);
  };

  // The constructor's list is for a 640x480 frame: this file's own list (or the multiples of its frame size) replaces it,
  // rather than being appended after it.
  windowSizeList.clear();

  if (auto sizeList = table.at_path("window.sizeList").as_array()) {
    for (const auto &item : *sizeList) {
      if (auto str = item.value<String>()) {
        static const std::regex reg("([0-9]+)x([0-9]+)");

        if (std::smatch match; std::regex_match(*str, match, reg)) {
          addWindowSize(windowSizeList, std::stoi(match[1].str(), nullptr, 10), std::stoi(match[2].str(), nullptr, 10));
        }
      }
    }
  }

  if (windowSizeList.empty()) {
    for (const float mult : {1.0f, 1.25f, 1.5f, 2.0f}) {
      addWindowSize(windowSizeList, static_cast<int>(renderWidth * mult), static_cast<int>(renderHeight * mult));
    }
  }

  return true;
}

bool DnhConfiguration::loadConfigFile() {
  RecordBuffer record;
  if (!record.readFromFile(Path::getExecutableDirectory() / "config.dat", DATA_VERSION_CONFIG)) {
    DNH_LOG_WARNING("Failed to read saved config file config.dat");
    return false;
  }

  record.getRecord(nameof(screenMode), screenMode);
  record.getRecord(nameof(colorMode), colorMode);
  if (ScalingMode saved{}; record.getRecord(nameof(scalingMode), saved) && saved <= ScalingMode::PIXEL_ART) {
    scalingMode = saved; // (a file from before this setting has no such record: the default stays)
  }

  record.getRecord(nameof(fpsType), fpsType);

  record.getRecord(nameof(windowSizeIndex), windowSizeIndex);

  record.getRecord(nameof(useVSync), useVSync);
  record.getRecord(nameof(borderlessFullscreen), borderlessFullscreen);

  record.getRecord(nameof(multiSamples), multiSamples);

  if (const auto data = record.getRecordAsString(nameof(executableLaunchPath))) {
    executableLaunchPath = *data;
  }

  if (executableLaunchPath.empty()) executableLaunchPath = DNH_EXE_NAME;

  gamepadIndex = record.getRecordOr(nameof(gamepadIndex), gamepadIndex);
  gamepadResponse = record.getRecordOr(nameof(gamepadResponse), gamepadResponse);

  if (auto data = record.getRecordAsRecordBuffer(nameof(keyMap))) {
    auto &keyMappingRecord = *data;

    if (const auto count = keyMappingRecord.getRecordAs<uint32_t>("count")) {
      if (const size_t mapKeyCount = *count; mapKeyCount == keyMap.size()) {
        MemoryStream keyMapBuffer = MOVE(*keyMappingRecord.getRecordAsByteBuffer("data"));
        BinaryReader reader{keyMapBuffer};

        for (size_t i = 0; i < mapKeyCount; i++) {
          auto id = reader.read<VirtualKey>();
          const auto scancode = reader.read<SDL::Scancode>();
          const auto index = reader.read<int16_t>();
          const auto button = reader.read<SDL::GamepadButton>();

          keyMap[id] = std::make_shared<InputMapping>(scancode, index, button);
        }
      }
    }
  }

  showLogWindow = record.getRecordAsBoolean(nameof(showLogWindow), showLogWindow);
  writeLogToFile = record.getRecordAsBoolean(nameof(writeLogToFile), writeLogToFile);
  showCursor = record.getRecordAsBoolean(nameof(showCursor), showCursor);
  if (MouseControl saved{}; record.getRecord(nameof(mouseControl), saved) && saved <= MouseControl::AUTO_SLOW) {
    mouseControl = saved;
  }

  return true;
}

bool DnhConfiguration::saveConfigFile() {
  RecordBuffer record;

  record.setRecord(nameof(screenMode), screenMode);
  record.setRecord(nameof(colorMode), colorMode);
  record.setRecord(nameof(scalingMode), scalingMode);

  record.setRecord(nameof(fpsType), fpsType);

  record.setRecord(nameof(windowSizeIndex), windowSizeIndex);

  record.setRecord(nameof(useVSync), useVSync);
  record.setRecord(nameof(borderlessFullscreen), borderlessFullscreen);

  record.setRecord(nameof(multiSamples), multiSamples);

  record.setRecordAsString(nameof(executableLaunchPath), executableLaunchPath);

  record.setRecord(nameof(gamepadIndex), gamepadIndex);
  record.setRecord(nameof(gamepadResponse), gamepadResponse);

  {
    RecordBuffer keyMappingRecord;

    keyMappingRecord.setRecord<uint32_t>("count", static_cast<uint32_t>(keyMap.size()));

    MemoryStream bufData;
    BinaryWriter writer{bufData};
    for (auto &[id, vk] : keyMap) {
      writer << id << vk->scancode << gamepadIndex << vk->gamepadButton;
    }

    keyMappingRecord.setRecordAsByteBuffer("data", MOVE(bufData));

    record.setRecordAsRecordBuffer(nameof(keyMap), keyMappingRecord);
  }

  record.setRecord(nameof(showLogWindow), showLogWindow);
  record.setRecord(nameof(writeLogToFile), writeLogToFile);
  record.setRecord(nameof(showCursor), showCursor);
  record.setRecord(nameof(mouseControl), mouseControl);

  return record.writeToFile(Path::getExecutableDirectory() / "config.dat", DATA_VERSION_CONFIG);
}

Rc<InputMapping> DnhConfiguration::getVirtualKey(const VirtualKey id) const { return findOptional(keyMap, id); }

ivec2 DnhConfiguration::windowSize() const { return windowSizeList.at(windowSizeIndex); }
