#include "danmakufu/input/Input.hpp"

#include <cmath>

#include "danmakufu/core/Exception.hpp"
#include "danmakufu/core/Log.hpp"
#include "danmakufu/core/Steering.hpp"

using namespace danmakufu;

using namespace glm;

Input::Input() {
  DNH_LOG_DEBUG("Input: Initializing");

  try {
    SDL::InitSubSystem(SDL::INIT_JOYSTICK | SDL::INIT_GAMEPAD);
  } catch (const SDL::Error &err) {
    throw Exception(std::format("Input: Failed to initialize SDL joystick subsystem. [{}]", err.str()));
  }

  DNH_LOG_DEBUG("Input: Initialized");
}

// No logging here: Input is a function-local static, destroyed at exit after the main thread's thread_local state, Quill's
// per-thread queue included, is gone (MSVC's debug runtime aborts on the stale queue).
Input::~Input() { SDL::QuitSubSystem(SDL::INIT_JOYSTICK | SDL::INIT_GAMEPAD); }

KeyState Input::getKeyboardKeyState(const SDL::Scancode code, const KeyState state) const {
  return getKeyState(mKeyboardDevice.state.test(code), state);
}

KeyState Input::getMouseButtonState(const MouseButton button, const KeyState state) const {
  return getKeyState(mMouseDevice.state.test(button), state);
}

KeyState Input::getGamepadButtonState(const GamepadInputDevice &device, const int16_t button, const KeyState state) {
  return getKeyState(device.buttons.test(button), state);
}

KeyState Input::getGamepadAxisState(const GamepadInputDevice &device, const Direction dir, const KeyState state) {
  switch (dir) {
  case Direction::DIR_UP:
    return getKeyState(device.axisVector.y < 0, state);
  case Direction::DIR_DOWN:
    return getKeyState(device.axisVector.y > 0, state);
  case Direction::DIR_LEFT:
    return getKeyState(device.axisVector.x < 0, state);
  case Direction::DIR_RIGHT:
    return getKeyState(device.axisVector.x > 0, state);
  }

  std::unreachable();
}

KeyState
Input::getGamepadDPadDirection(const GamepadInputDevice &device, const Direction direction, const KeyState state) {
  return getKeyState(device.buttons.test(SDL::GAMEPAD_BUTTON_DPAD_UP + +direction), state);
}

KeyState Input::getKeyState(const bool pressed, const KeyState prevState) {
  if (pressed) {
    return prevState == KeyState::KEY_FREE ? KeyState::KEY_PUSH : KeyState::KEY_HOLD;
  }
  return prevState == KeyState::KEY_PUSH || prevState == KeyState::KEY_HOLD ? KeyState::KEY_PULL : KeyState::KEY_FREE;
}

bool Input::pollKeyboard() {
  for (auto [i, state] : SDL::GetKeyboardState() | views::enumerate) {
    mKeyboardDevice.state.set(i, state);
  }

  return true;
}

bool Input::pollMouse() {
  const SDL::MouseButtonFlags state = SDL::GetMouseState(&mMouseDevice.position.x, &mMouseDevice.position.y);

  // SDL numbers the buttons left, middle, right; MouseButton is left, right, middle. (Copying the bits one to one made the
  // engine's "right button" the middle one.)
  static constexpr Array<SDL::MouseButton, MOUSE_BUTTON_COUNT> SDL_BUTTONS{
    SDL::BUTTON_LEFT, SDL::BUTTON_RIGHT, SDL::BUTTON_MIDDLE, SDL::BUTTON_X1, SDL::BUTTON_X2,
  };
  for (const size_t i : views::iota(size_t{0}, SDL_BUTTONS.size())) {
    mMouseDevice.state.set(i, (state & SDL::ButtonMask(SDL_BUTTONS[i])) != 0);
  }

  return true;
}

static ivec2 getGamepadAxisVector(const ivec2 axis, const float deadzone) {
  const float nx = static_cast<float>(axis.x) / SDL::JOYSTICK_AXIS_MAX;
  const float ny = static_cast<float>(axis.y) / SDL::JOYSTICK_AXIS_MAX;

  const float magnitude = std::hypot(nx, ny);

  constexpr float maxRange = 0.95f; // 95% outer limit (treats "mostly pushed" as "fully pushed")

  if (magnitude < deadzone) {
    return {0.0f, 0.0f};
  }

  const float normalizedMagnitude = std::clamp((magnitude - deadzone) / (maxRange - deadzone), 0.0f, 1.0f);

  return {nx / magnitude * normalizedMagnitude, ny / magnitude * normalizedMagnitude};
}

bool Input::pollGamepad() {
  for (auto &device : mGamepadDeviceList) {
    if (device.gamepad) {
      int rawX = device.gamepad.GetAxis(SDL::GAMEPAD_AXIS_LEFTX);
      int rawY = device.gamepad.GetAxis(SDL::GAMEPAD_AXIS_LEFTY);
      device.axisRaw = {rawX, rawY};
      device.axisVector = getGamepadAxisVector(device.axisRaw, device.responseThreshold);

      for (size_t button : views::iota(0, SDL::GAMEPAD_BUTTON_COUNT)) {
        device.buttons.set(button, device.gamepad.GetButton(static_cast<SDL::GamepadButton>(button)));
      }
    } else if (!device.gamepad.Connected()) {
      device.gamepad = SDL::OpenGamepad(device.id);
    }
  }
  return true;
}

void Input::update() {
  this->pollKeyboard();
  this->pollMouse();
  this->pollGamepad();

  for (auto [key, state] : mKeyboardState | views::enumerate) {
    state = getKeyboardKeyState(static_cast<SDL::ScancodeRaw>(key), state);
  }

  for (auto [button, state] : mMouseState | views::enumerate) {
    state = getMouseButtonState(static_cast<MouseButton>(button), state);
  }

  for (auto [i, gamepad] : views::zip(mGamepadDeviceList, mGamepadState) | views::enumerate) {
    auto &[device, state] = gamepad;

#define GET_AXIS_STATE(dir)                                                                                            \
  state.axisState.at(+Direction::DIR_##dir) = getGamepadAxisState(                                                     \
    device, Direction::DIR_##dir, state.axisState.at(+Direction::DIR_##dir)                                            \
  )

    GET_AXIS_STATE(UP);
    GET_AXIS_STATE(DOWN);
    GET_AXIS_STATE(LEFT);
    GET_AXIS_STATE(RIGHT);
#undef GET_AXIS_STATE

#define GET_DPAD_STATE(dir)                                                                                            \
  state.dPadState.at(+Direction::DIR_##dir) = getGamepadDPadDirection(                                                 \
    device, Direction::DIR_##dir, state.dPadState.at(+Direction::DIR_##dir)                                            \
  )

    GET_DPAD_STATE(UP);
    GET_DPAD_STATE(DOWN);
    GET_DPAD_STATE(LEFT);
    GET_DPAD_STATE(RIGHT);
#undef GET_DPAD_STATE

    for (const int16_t button : views::iota(0, SDL::GAMEPAD_BUTTON_COUNT)) {
      state.buttonState.at(button) = getGamepadButtonState(device, button, state.buttonState.at(button));
    }
  }

  for (const auto &vk : mKeyMap | views::values) {
    auto state = KeyState::KEY_FREE;
    if (vk->scancode >= 0 && vk->scancode < SDL::SCANCODE_COUNT) state = mKeyboardState.at(vk->scancode);
    if (state == KeyState::KEY_FREE) {
      if (const int16_t indexPad = vk->gamepadIndex; std::is_between<true>(indexPad, 0, mGamepadDeviceList.size())) {
        if (std::is_between<true>(vk->gamepadButton, 0, mGamepadState.at(indexPad).buttonState.size()))
          state = mGamepadState.at(indexPad).buttonState.at(vk->gamepadButton);
      }
    }

    vk->state = state;
  }

  // (the keyboard's say, kept for getRealVirtualKeyState: applySyntheticKeys changes the mappings' states afterwards)
  for (const auto &[id, vk] : mKeyMap) {
    if (const int slot = slotOf(id); slot >= 0) mRealKeyState[static_cast<size_t>(slot)] = vk->state;
  }
}

void Input::onEvent(const SDL::Event &event) {
  switch (event.type) {
  case SDL::EVENT_KEYBOARD_ADDED: {
    const auto id = event.kdevice.which;
    mKeyboardDevice.keyboardList.push_back(
      KeyboardInputDevice::Metadata{.id = id, .name = SDL::GetKeyboardNameForID(id)}
    );
    break;
  }
  case SDL::EVENT_KEYBOARD_REMOVED: {
    auto id = event.kdevice.which;
    std::erase_if(mKeyboardDevice.keyboardList, [id](const auto &meta) { return meta.id == id; });
    break;
  }
  case SDL::EVENT_MOUSE_ADDED: {
    const auto id = event.mdevice.which;
    mMouseDevice.mouseList.push_back(MouseInputDevice::Metadata{.id = id, .name = SDL::GetMouseNameForID(id)});
    break;
  }
  case SDL::EVENT_MOUSE_REMOVED: {
    auto id = event.mdevice.which;
    std::erase_if(mMouseDevice.mouseList, [id](const auto &meta) { return meta.id == id; });
    break;
  }
  case SDL::EVENT_GAMEPAD_ADDED: {
    const auto id = event.gdevice.which;
    GamepadInputDevice device;
    device.gamepad = SDL::OpenGamepad(id);
    if (!device.gamepad) {
      DNH_LOG_WARNING("Input: Failed to open gamepad device with ID {}. [{}]", id, SDL::GetError());
      break;
    }
    device.id = id;

    device.name = SDL::GetGamepadNameForID(id);
    device.vendorID = SDL::GetGamepadVendorForID(id);
    device.productID = SDL::GetGamepadProductForID(id);
    device.productGuid = SDL::GetGamepadGUIDForID(id);

    // TODO: Firmware Version (SDL::GetJoystickProductVersionForID)
    // TODO: Serial Number (SDL::GetJoystickSerial (after opening))
    // TODO: Device Path (SDL::GetJoystickPathForID)

    device.axisRaw = {};
    device.axisVector = {};
    device.buttons.reset();
    device.responseThreshold = 0.5f;
    mGamepadDeviceList.push_back(MOVE(device));
    mGamepadState.emplace_back(); // one state slot per device (indexed alongside mGamepadDeviceList)
    break;
  }
  case SDL::EVENT_GAMEPAD_REMOVED: {
    auto id = event.gdevice.which;
    if (const auto it = ranges::find_if(mGamepadDeviceList, [id](const GamepadInputDevice &device) { return device.id == id; }); it != mGamepadDeviceList.end()) {
      const auto index = it - mGamepadDeviceList.begin();
      mGamepadDeviceList.erase(it);
      if (static_cast<size_t>(index) < mGamepadState.size()) mGamepadState.erase(mGamepadState.begin() + index);
    }
    break;
  }
  default:
    break;
  }
}

KeyState Input::getKeyState(const SDL::Scancode key) const {
  if (key >= SDL::SCANCODE_COUNT) return KeyState::KEY_FREE;
  return mKeyboardState.at(key);
}

KeyState Input::getMouseState(const MouseButton button) const {
  if (button >= MOUSE_BUTTON_COUNT) return KeyState::KEY_FREE;
  return mMouseState.at(button);
}

KeyState Input::getGamepadState(const int16_t padNo, const SDL::GamepadButton button) const {
  auto res = KeyState::KEY_FREE;
  if (padNo < mGamepadState.size()) res = mGamepadState.at(padNo).buttonState.at(button);
  return res;
}

void Input::resetInputState() {
  resetKeyState();
  resetMouseState();
  resetGamepadState();
}

void Input::resetKeyState() {
  mKeyboardState.fill(KeyState::KEY_FREE);
  mKeyboardDevice.state.reset();
}

void Input::resetMouseState() {
  mMouseState.fill(KeyState::KEY_FREE);
  mMouseDevice.state.reset();
}

void Input::resetGamepadState(const int16_t gamepadIndex) {
  auto resetGamepadState = [&](const int16_t index) {
    auto &[axisState, dPadState, buttonState] = mGamepadState.at(index);
    auto &device = mGamepadDeviceList.at(index);

    axisState.fill(KeyState::KEY_FREE);
    buttonState.fill(KeyState::KEY_FREE);
    dPadState.fill(KeyState::KEY_FREE);

    device.axisRaw = {};
    device.axisVector = {};
    device.buttons.reset();
  };

  if (gamepadIndex < 0) {
    ranges::for_each(views::iota(0, static_cast<int>(mGamepadDeviceList.size())), resetGamepadState);
  } else {
    resetGamepadState(gamepadIndex);
  }
}

Input::GamepadInputDevice *Input::getGamepadDevice(const int16_t padIndex) {
  if (padIndex >= mGamepadDeviceList.size()) return nullptr;
  return &mGamepadDeviceList.at(padIndex);
}

const Input::GamepadInputDevice *Input::getGamepadDevice(const int16_t padIndex) const {
  if (padIndex >= mGamepadDeviceList.size()) return nullptr;
  return &mGamepadDeviceList.at(padIndex);
}

void Input::clearKeyState() {
  resetInputState();

  for (const auto &vk : mKeyMap | views::values) {
    vk->state = KeyState::KEY_FREE;
  }
}

KeyState Input::getVirtualKeyState(const VirtualKey id) {
  if (mReplayMode != ReplayMode::Off) {
    if (const int slot = slotOf(id); slot >= 0) return static_cast<KeyState>((mReplayCurrent >> (slot * 2)) & 3u);
  }

  const Rc<InputMapping> key = getVirtualKey(id);
  return key ? key->state : KeyState::KEY_FREE;
}

int Input::replaySlot(const VirtualKey id) {
  switch (id) {
  case VirtualKey::KEY_LEFT: return 0;
  case VirtualKey::KEY_RIGHT: return 1;
  case VirtualKey::KEY_UP: return 2;
  case VirtualKey::KEY_DOWN: return 3;
  case VirtualKey::KEY_SHOT: return 4;
  case VirtualKey::KEY_BOMB: return 5;
  case VirtualKey::KEY_SLOWMOVE: return 6;
  case VirtualKey::KEY_USER1: return 7;
  case VirtualKey::KEY_USER2: return 8;
  default: return -1;
  }
}

int Input::slotOf(const VirtualKey id) const {
  if (const int slot = replaySlot(id); slot >= 0) return slot;
  const auto found = ranges::find(mExtraReplayKeys, id);
  return found == mExtraReplayKeys.end() ? -1 : 9 + static_cast<int>(found - mExtraReplayKeys.begin());
}

bool Input::addReplayTargetKey(const VirtualKey id) {
  if (id == VirtualKey::KEY_INVALID || slotOf(id) >= 0 || mExtraReplayKeys.size() >= MAX_EXTRA_REPLAY_KEYS) return false;
  mExtraReplayKeys.push_back(id);
  return true;
}

uint32_t Input::packReplayKeys() {
  static constexpr VirtualKey KEYS[] = {
    VirtualKey::KEY_LEFT,  VirtualKey::KEY_RIGHT,    VirtualKey::KEY_UP,    VirtualKey::KEY_DOWN, VirtualKey::KEY_SHOT,
    VirtualKey::KEY_BOMB,  VirtualKey::KEY_SLOWMOVE, VirtualKey::KEY_USER1, VirtualKey::KEY_USER2,
  };

  uint32_t packed = 0;
  for (const VirtualKey id : KEYS) {
    const Rc<InputMapping> key = getVirtualKey(id);
    const auto state = static_cast<uint32_t>(key ? key->state : KeyState::KEY_FREE);
    packed |= state << (replaySlot(id) * 2);
  }
  for (const auto [index, id] : mExtraReplayKeys | views::enumerate) {
    const Rc<InputMapping> key = getVirtualKey(id);
    packed |= static_cast<uint32_t>(key ? key->state : KeyState::KEY_FREE) << ((9 + index) * 2);
  }
  return packed;
}

void Input::replayStart(const ReplayMode mode, Vec<uint32_t> frames) {
  mReplayMode = mode;
  mReplayFrames = mode == ReplayMode::Play ? MOVE(frames) : Vec<uint32_t>{};
  mReplayPosition = 0;
  mReplayCurrent = 0; // everything free until the first frame
}

void Input::replayStop() {
  mReplayMode = ReplayMode::Off;
  mReplayCurrent = 0;
}

void Input::replayAdvance(const bool record) {
  switch (mReplayMode) {
  case ReplayMode::Off: return;
  case ReplayMode::Record: {
    // Record what the keyboard really says, then let the stage see exactly that
    mReplayMode = ReplayMode::Off;
    const uint32_t packed = packReplayKeys();
    mReplayMode = ReplayMode::Record;
    if (record) mReplayFrames.push_back(packed);
    mReplayCurrent = packed;
    return;
  }
  case ReplayMode::Play:
    mReplayCurrent = mReplayPosition < mReplayFrames.size() ? mReplayFrames[mReplayPosition++] : 0;
    return;
  }
}

uint32_t Input::keyBit(const VirtualKey id) {
  const int slot = replaySlot(id);
  return slot >= 0 ? 1u << slot : 0u;
}

KeyState Input::getRealVirtualKeyState(const VirtualKey id) {
  const int slot = slotOf(id);
  if (slot >= 0) return mRealKeyState[static_cast<size_t>(slot)];
  const Rc<InputMapping> key = getVirtualKey(id);
  return key ? key->state : KeyState::KEY_FREE;
}

void Input::applySyntheticKeys(const uint32_t held) {
  for (const auto &[id, vk] : mKeyMap) {
    const uint32_t bit = keyBit(id);
    if (bit == 0) continue;
    vk->state = mergeSyntheticKeyState(vk->state, (held & bit) != 0, (mSyntheticHeld & bit) != 0);
  }
  mSyntheticHeld = held;
}

Rc<InputMapping> Input::getVirtualKey(const VirtualKey id) { return findOptional(mKeyMap, id); }

bool Input::isTargetKeyCode(const int16_t keyCode) {
  return ranges::any_of(mKeyMap | views::values, [&](const Rc<InputMapping> &key) { return keyCode == key->scancode; });
}
