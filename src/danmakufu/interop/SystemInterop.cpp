#include "danmakufu/interop/SystemInterop.hpp"

#include "danmakufu/configuration/DnhConfiguration.hpp"
#include "danmakufu/core/Log.hpp"
#include "danmakufu/core/Types.hpp"
#include "danmakufu/debug_ui/ScriptErrorOverlay.hpp"
#include "danmakufu/Engine.hpp"
#include "danmakufu/graphics/Graphics.hpp"
#include "danmakufu/input/Input.hpp"
#include "danmakufu/main/Application.hpp"
#include "danmakufu/interop/Interop.hpp"
#include "danmakufu/scripting/ScriptHost.hpp"
#include "danmakufu/scripting/ScriptWorld.hpp"
#include "danmakufu/utility/FpsController.hpp"

#include <atomic>
#include <chrono>
#include <cmath>
#include <cstring>

using namespace danmakufu;

void Dnh_Script_Log(const int32_t level, const char *messageUtf8) {
  if (!messageUtf8) return;
  const String message{messageUtf8};
  if (level >= 2) {
    DNH_LOG_ERROR("[script] {}", message);
  } else if (level == 1) {
    DNH_LOG_WARNING("[script] {}", message);
  } else {
    DNH_LOG_INFO("[script] {}", message);
  }
}

void Dnh_Script_ShowError(const char *textUtf8) {
  if (textUtf8) engine().errorOverlay().report(textUtf8);
}

void Dnh_System_SetUnfocusedProcessing(const int32_t enable) { Application::runUnfocused(enable != 0); }

namespace {
// A scancode the keyboard has, or 0 (SDL_SCANCODE_UNKNOWN, which nothing presses)
SDL::ScancodeRaw validScancode(const int32_t scancode) {
  return static_cast<SDL::ScancodeRaw>(scancode > 0 && scancode < SDL::SCANCODE_COUNT ? scancode : 0);
}

bool isKeyState(const int32_t state) { return state >= 0 && state <= 3; }
} // namespace

int32_t Dnh_Input_GetKeyState(const int32_t scancode) {
  return static_cast<int32_t>(Input::instance().getKeyState(validScancode(scancode)));
}

int32_t Dnh_Input_GetMouseState(const int32_t button) {
  if (button < 0 || button >= MOUSE_BUTTON_COUNT) return 0;
  return static_cast<int32_t>(Input::instance().getMouseState(static_cast<MouseButton>(button)));
}

float Dnh_Input_GetMouseX() { return engine().graphics().frameFromMouse(Input::instance().getMousePosition()).x; }

float Dnh_Input_GetMouseY() { return engine().graphics().frameFromMouse(Input::instance().getMousePosition()).y; }

float Dnh_Input_GetMouseMoveZ() { return Input::instance().getMouseMoveZ(); }

void Dnh_Input_SetVirtualKeyState(const int32_t key, const int32_t state) {
  if (!isKeyState(state)) return;
  if (const Rc<InputMapping> mapping = Input::instance().getVirtualKey(static_cast<VirtualKey>(key))) {
    mapping->state = static_cast<KeyState>(state);
  }
}

int32_t Dnh_Input_GetVirtualKeyMapping(const int32_t key, int32_t *out) {
  if (!out) return 0;
  out[0] = -1;
  out[1] = -1;
  if (const Rc<InputMapping> mapping = Input::instance().getVirtualKey(static_cast<VirtualKey>(key))) {
    out[0] = mapping->scancode > 0 ? static_cast<int32_t>(mapping->scancode) : -1;
    out[1] = mapping->gamepadButton >= 0 ? static_cast<int32_t>(mapping->gamepadButton) : -1;
  }
  return 1;
}

void Dnh_Input_AddVirtualKey(const int32_t key, const int32_t scancode, const int32_t padButton) {
  if (key < 0 || key > std::numeric_limits<int16_t>::max()) return;
  const bool validPad = padButton >= 0 && padButton < SDL::GAMEPAD_BUTTON_COUNT;
  Input::instance().addKeyMap(
    static_cast<VirtualKey>(key),
    std::make_shared<InputMapping>(
      validScancode(scancode), DnhConfiguration::instance().gamepadIndex,
      static_cast<SDL_GamepadButton>(validPad ? padButton : -1)
    )
  );
}

int32_t Dnh_Input_AddReplayTargetVirtualKey(const int32_t key) {
  if (key < 0 || key > std::numeric_limits<int16_t>::max()) return 0;
  return Input::instance().addReplayTargetKey(static_cast<VirtualKey>(key)) ? 1 : 0;
}

void Dnh_Input_SetSkipModeKey(const int32_t scancode) { engine().fps().fastModeKey(validScancode(scancode)); }

int64_t Dnh_System_GetTimeMilliseconds() {
  return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count();
}

int64_t Dnh_System_GetTimeNanoseconds() {
  return std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::system_clock::now().time_since_epoch()).count();
}

int32_t Dnh_System_CopyGameName(uint8_t *out, const int32_t capacity) {
  const String &name = engine().scriptHost().gameName();
  if (!out || capacity <= 0) return 0;
  const auto count = std::min<usize>(name.size(), static_cast<usize>(capacity));
  std::memcpy(out, name.data(), count);
  return static_cast<int32_t>(count);
}

int32_t Dnh_System_GetArgumentLength(const int32_t index) {
  if (engine().scriptWorld().activeScope() == ResourceScope::Stage) return -2;
  const Vec<String> &arguments = Application::scriptArguments();
  if (index < 0 || static_cast<usize>(index) >= arguments.size()) return -1;
  return static_cast<int32_t>(arguments[static_cast<usize>(index)].size());
}

int32_t Dnh_System_CopyArgument(const int32_t index, uint8_t *out, const int32_t capacity) {
  const int32_t count = std::min(Dnh_System_GetArgumentLength(index), capacity);
  if (!out || count <= 0) return 0;
  std::memcpy(out, Application::scriptArguments()[static_cast<usize>(index)].data(), static_cast<usize>(count));
  return count;
}

namespace {
std::atomic<int32_t> gSceneResult{0};
} // namespace

void Dnh_SetSceneResult(const int32_t result) { gSceneResult = result; }

int32_t danmakufu::sceneResult() { return gSceneResult; }

void Stg_SetSlowSkip(const int32_t skip) { engine().scriptWorld().harness().setSlowSkip(skip != 0); }

int32_t Stg_GetCurrentFps() { return static_cast<int32_t>(std::lround(engine().fps().currentWorkFps())); }

int32_t Stg_GetCurrentRenderFps() { return static_cast<int32_t>(std::lround(engine().fps().currentRenderFps())); }

int32_t Stg_IsFastMode() { return engine().fps().isFastMode(); }

int32_t Stg_Input_GetVirtualKeyState(const int32_t key) {
  return static_cast<int32_t>(Input::instance().getVirtualKeyState(static_cast<VirtualKey>(key)));
}

void Stg_Replay_Start(const int32_t mode, const uint32_t *frames, const int32_t count) {
  stage::programCatalog().replayStart(mode);
  Input &input = Input::instance();
  if (mode == 0) {
    input.replayStop();
    return;
  }

  Vec<uint32_t> data;
  if (mode == 2 && frames && count > 0) data.assign(frames, frames + count);
  input.replayStart(mode == 2 ? Input::ReplayMode::Play : Input::ReplayMode::Record, MOVE(data));
}

int32_t Stg_Replay_GetFrameCount() { return static_cast<int32_t>(Input::instance().replayFrames().size()); }

int32_t Stg_Replay_CopyFrames(uint32_t *out, const int32_t capacity) {
  const Vec<uint32_t> &frames = Input::instance().replayFrames();
  const auto count = static_cast<int32_t>(std::min<size_t>(frames.size(), std::max(capacity, 0)));
  if (out && count > 0) std::copy_n(frames.begin(), count, out);
  return count;
}

int32_t Stg_Replay_ProgramRecordLength() { return static_cast<int32_t>(stage::programCatalog().replayRecord().size()); }

int32_t Stg_Replay_CopyProgramRecord(uint8_t *out, const int32_t capacity) {
  const String record = stage::programCatalog().replayRecord();
  const auto count = static_cast<int32_t>(std::min<size_t>(record.size(), std::max(capacity, 0)));
  if (out && count > 0) std::copy_n(reinterpret_cast<const uint8_t *>(record.data()), count, out);
  return count;
}

int32_t Stg_Replay_CheckPrograms(const uint8_t *record, const int32_t count, const int32_t hasRecord, const char *stage) {
  Option<String> programs;
  if (hasRecord) programs = String(reinterpret_cast<const char *>(record), record ? static_cast<size_t>(std::max(count, 0)) : 0);
  return stage::programCatalog().checkReplay(programs, stage ? stage : "the stage", true).empty() ? 1 : 0;
}

int32_t Stg_Replay_IsExhausted() { return Input::instance().replayExhausted() ? 1 : 0; }

double Stg_GetLastFrameUpdateMs() { return engine().fps().lastUpdateMs(); }

double Stg_GetLastFrameRenderMs() { return engine().fps().lastRenderMs(); }
