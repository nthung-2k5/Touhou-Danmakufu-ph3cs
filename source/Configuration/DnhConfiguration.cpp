#include "DnhConfiguration.hpp"

#include "Input/Input.hpp"
#include "Util/Path.hpp"

#include "RecordBuffer.hpp"

#define TOML_EXCEPTIONS 0
#include <toml++/toml.h>

#include "Util/Memory.hpp"

#include <Corrade/Utility/Debug.h>
#include <Corrade/Utility/DebugStlStringView.h>
#include <SDL3/SDL.h>

using namespace Magnum;
using namespace Corrade::Utility;
using namespace std::string_view_literals;

//*******************************************************************
// DnhConfiguration
//*******************************************************************
DnhConfiguration::DnhConfiguration() {
  auto addKey = [&](const VirtualKey key, InputMapping &&pVk) {
    keyMap[key] = std::make_shared<InputMapping>(MOVE(pVk));
  };

  addKey(VirtualKey::KEY_LEFT, InputMapping(SDL_SCANCODE_LEFT, 0, SDL_GAMEPAD_BUTTON_DPAD_LEFT));
  addKey(VirtualKey::KEY_RIGHT, InputMapping(SDL_SCANCODE_RIGHT, 0, SDL_GAMEPAD_BUTTON_DPAD_RIGHT));
  addKey(VirtualKey::KEY_UP, InputMapping(SDL_SCANCODE_UP, 0, SDL_GAMEPAD_BUTTON_DPAD_UP));
  addKey(VirtualKey::KEY_DOWN, InputMapping(SDL_SCANCODE_DOWN, 0, SDL_GAMEPAD_BUTTON_DPAD_DOWN));

  addKey(VirtualKey::KEY_OK, InputMapping(SDL_SCANCODE_Z, 0, SDL_GAMEPAD_BUTTON_SOUTH));
  addKey(VirtualKey::KEY_CANCEL, InputMapping(SDL_SCANCODE_X, 0, SDL_GAMEPAD_BUTTON_EAST));

  addKey(VirtualKey::KEY_SHOT, InputMapping(SDL_SCANCODE_Z, 0, SDL_GAMEPAD_BUTTON_SOUTH));
  addKey(VirtualKey::KEY_BOMB, InputMapping(SDL_SCANCODE_X, 0, SDL_GAMEPAD_BUTTON_EAST));
  addKey(VirtualKey::KEY_SLOWMOVE, InputMapping(SDL_SCANCODE_LSHIFT, 0, SDL_GAMEPAD_BUTTON_WEST));
  addKey(VirtualKey::KEY_USER1, InputMapping(SDL_SCANCODE_C, 0, SDL_GAMEPAD_BUTTON_NORTH));
  addKey(VirtualKey::KEY_USER2, InputMapping(SDL_SCANCODE_V, 0, SDL_GAMEPAD_BUTTON_LEFT_SHOULDER));

  addKey(VirtualKey::KEY_PAUSE, InputMapping(SDL_SCANCODE_ESCAPE, 0, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER));

  for (const float mult : {1.0f, 1.25f, 1.5f, 2.0f}) {
    windowSizeList.push_back({static_cast<int>(screenWidth * mult), static_cast<int>(screenHeight * mult)});
  }

  loadConfigFile();
  loadDefinitionFile();
}

bool DnhConfiguration::loadDefinitionFile() {
  FileInputStream file{Path::getModuleDirectory() / "th_dnh.def"};
  if (!file.isOpen()) {
    Error{} << "Failed to open definition file th_dnh.def";
    return false;
  }

  toml::parse_result result = toml::parse(file.baseStream());
  if (!result) {
    Error{} << "Failed to parse definition file th_dnh.def" << result.error().description();
    return false;
  }

  auto table = MOVE(result).table();

  packageScriptPath = table.at_path("package.scriptPath")
                          .value<Str>()
                          .transform([](const Str &path) { return Path::getModuleDirectory() / path; })
                          .value_or("");

  windowTitle = table.at_path("window.title").value_or("");
  screenWidth = table.at_path("window.width")
                    .value<int>()
                    .transform([](const int w) { return std::clamp<int>(w, MinScreenWidth, MaxScreenWidth); })
                    .value_or(640);

  screenHeight = table.at_path("window.height")
                     .value<int>()
                     .transform([](const int h) { return std::clamp<int>(h, MinScreenHeight, MaxScreenHeight); })
                     .value_or(480);

  standardFps =
      table.at_path("window.fps").value<int>().transform([](const int fps) { return std::max(fps, 1); }).value_or(60);

  fastModeSpeed = table.at_path("window.skipRate")
                      .value<int>()
                      .transform([](const int speed) { return std::clamp<int>(speed, 1, 50); })
                      .value_or(20);

  enableUnfocusedProcessing = table.at_path("window.unfocusedProcessing").value_or(false);

  auto addWindowSize = [&](Vec<Vector2i> &listSize, const int width, const int height) {
    const Vector2i size = {std::clamp<int>(width, MinScreenWidth, MaxScreenWidth),
                           std::clamp<int>(height, MinScreenHeight, MaxScreenHeight)};
    listSize.push_back(size);
  };

  if (auto sizeList = table.at_path("window.sizeList").as_array()) {
    for (const auto &item : *sizeList) {
      if (auto str = item.value<String>()) {
        static const Regex reg("([0-9]+)x([0-9]+)");

        if (Match match; std::regex_match(*str, match, reg)) {
          addWindowSize(windowSizeList, std::stoi(match[1].str(), nullptr, 10), std::stoi(match[2].str(), nullptr, 10));
        }
      }
    }
  }

  if (windowSizeList.size() == 0) {
    for (const float mult : {1.0f, 1.25f, 1.5f, 2.0f}) {
      addWindowSize(windowSizeList, screenWidth * mult, screenHeight * mult);
    }
  }

  return true;
}

bool DnhConfiguration::loadConfigFile() {
  RecordBuffer record;
  if (!record.readFromFile(Path::getModuleDirectory() / "config.dat", DATA_VERSION_CONFIG, "DNHCNFG\0")) {
    Warning{} << "Failed to read saved config file config.dat";
    return false;
  }

  record.getRecord(nameof(screenMode), screenMode);
  record.getRecord(nameof(colorMode), colorMode);

  record.getRecord(nameof(fpsType), fpsType);

  record.getRecord(nameof(windowSizeIndex), windowSizeIndex);

  record.getRecord(nameof(useVSync), useVSync);
  record.getRecord(nameof(borderlessFullscreen), borderlessFullscreen);

  record.getRecord(nameof(multiSamples), multiSamples);

  if (const auto data = record.getRecordAsString(nameof(executableLaunchPath))) {
    executableLaunchPath = *data;
  }

  if (executableLaunchPath.size() == 0) executableLaunchPath = DNH_EXE_NAME;

  gamepadIndex = record.getRecordOr(nameof(gamepadIndex), gamepadIndex);
  gamepadResponse = record.getRecordOr(nameof(gamepadResponse), gamepadResponse);

  if (auto data = record.getRecordAsRecordBuffer(nameof(keyMap))) {
    auto &keyMappingRecord = *data;

    if (const auto count = keyMappingRecord.getRecordAs<uint32_t>("count")) {
      if (const size_t mapKeyCount = *count; mapKeyCount == keyMap.size()) {
        MemoryStream keyMapBuffer = MOVE(*keyMappingRecord.getRecordAsByteBuffer("data"));
        BinaryReader reader{keyMapBuffer};

        for (size_t iKey = 0; iKey < mapKeyCount; iKey++) {
          VirtualKey id;
          reader >> id;

          SDL_Scancode scancode;
          reader >> scancode;

          int16_t index;
          reader >> index;

          SDL_GamepadButton button;
          reader >> button;

          keyMap[id].reset(new InputMapping(scancode, index, button));
        }
      }
    }
  }

  record.getRecord(nameof(showLogWindow), showLogWindow);
  record.getRecordAsBoolean(nameof(writeLogToFile), writeLogToFile);
  record.getRecordAsBoolean(nameof(showCursor), showCursor);

  return true;
}

bool DnhConfiguration::saveConfigFile() {
  RecordBuffer record;

  record.setRecord(nameof(screenMode), screenMode);
  record.setRecord(nameof(colorMode), colorMode);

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

    keyMappingRecord.setRecord<uint32_t>("count", keyMap.size());

    MemoryStream bufData;
    BinaryWriter writer{bufData};
    for (auto &[id, vk] : keyMap) {
      writer << id << vk->scancode << gamepadIndex << vk->gamepadButton;
    }

    keyMappingRecord.setRecordAsByteBuffer("data", MOVE(bufData));

    record.setRecordAsRecordBuffer("mapKey", keyMappingRecord);
  }

  record.setRecord(nameof(showLogWindow), showLogWindow);
  record.setRecord(nameof(writeLogToFile), writeLogToFile);
  record.setRecord(nameof(showCursor), showCursor);

  return record.writeToFile(Path::getModuleDirectory() / "config.dat", DATA_VERSION_CONFIG, "DNHCNFG\0");
}

Rc<InputMapping> DnhConfiguration::getVirtualKey(const VirtualKey id) {
  const auto itr = keyMap.find(id);
  if (itr == keyMap.end()) return nullptr;
  return itr->second;
}
