#include "Input.hpp"

#include "Core/Exception.hpp"
#include "Core/Log.hpp"

//*******************************************************************
// Input
//*******************************************************************
Input::Input() {
  DNH_LOG_DEBUG("Input: Initializing");

  if (!SDL_InitSubSystem(SDL_INIT_JOYSTICK | SDL_INIT_GAMEPAD)) {
    throw Exception(std::format("Input: Failed to initialize SDL joystick subsystem. [{}]", SDL_GetError()));
  }

  DNH_LOG_DEBUG("Input: Initialized");
}

Input::~Input() {
  DNH_LOG_DEBUG("Input: Finalizing");
  SDL_QuitSubSystem(SDL_INIT_JOYSTICK | SDL_INIT_GAMEPAD);
  DNH_LOG_DEBUG("Input: Finalized");
}

KeyState Input::getKeyboardKeyState(const SDL_Scancode code, const KeyState state) const {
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

KeyState Input::getGamepadDPadDirection(const GamepadInputDevice &device, const Direction direction,
                                        const KeyState state) {
  return getKeyState(device.buttons.test(SDL_GAMEPAD_BUTTON_DPAD_UP + +direction), state);
}

KeyState Input::getKeyState(const bool pressed, const KeyState prevState) {
  if (pressed) {
    return prevState == KeyState::KEY_FREE ? KeyState::KEY_PUSH : KeyState::KEY_HOLD;
  }
  return prevState == KeyState::KEY_PUSH || prevState == KeyState::KEY_HOLD ? KeyState::KEY_PULL : KeyState::KEY_FREE;
}

bool Input::pollKeyboard() {
  int num{};
  const bool *state = SDL_GetKeyboardState(&num);

  for (const int i : views::iota(0, num)) {
    mKeyboardDevice.state.set(i, state[i]);
  }

  return true;
}

bool Input::pollMouse() {
  const BitArray<32> state = SDL_GetMouseState(&mMouseDevice.position.x, &mMouseDevice.position.y);

  for (const size_t i : views::iota(0ULL, mMouseDevice.state.size())) {
    mMouseDevice.state.set(i, state.test(i));
  }

  return true;
}

static ivec2 getGamepadAxisVector(const ivec2 axis, const float deadzone) {
  const float nx = static_cast<float>(axis.x) / SDL_JOYSTICK_AXIS_MAX;
  const float ny = static_cast<float>(axis.y) / SDL_JOYSTICK_AXIS_MAX;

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
      int rawX = SDL_GetGamepadAxis(device.gamepad.get(), SDL_GAMEPAD_AXIS_LEFTX);
      int rawY = SDL_GetGamepadAxis(device.gamepad.get(), SDL_GAMEPAD_AXIS_LEFTY);
      device.axisRaw = {rawX, rawY};
      device.axisVector = getGamepadAxisVector(device.axisRaw, device.responseThreshold);

      for (size_t button : views::iota(0, SDL_GAMEPAD_BUTTON_COUNT)) {
        device.buttons.set(button, SDL_GetGamepadButton(device.gamepad.get(), static_cast<SDL_GamepadButton>(button)));
      }
    } else if (!SDL_GamepadConnected(device.gamepad.get())) {
      device.gamepad.reset(SDL_OpenGamepad(device.id));
    }
  }
  return true;
}

void Input::update() {
  this->pollKeyboard();
  this->pollMouse();
  this->pollGamepad();

  for (auto [key, state] : mKeyboardState | views::enumerate) {
    state = getKeyboardKeyState(static_cast<SDL_Scancode>(key), state);
  }

  for (auto [button, state] : mMouseState | views::enumerate) {
    state = getMouseButtonState(static_cast<MouseButton>(button), state);
  }

  for (auto [i, gamepad] : views::zip(mGamepadDeviceList, mGamepadState) | views::enumerate) {
    auto &[device, state] = gamepad;

#define GET_AXIS_STATE(dir)                                                                                            \
  state.axisState.at(+Direction::DIR_##dir) = getGamepadAxisState(device,                                              \
                                                                  Direction::DIR_##dir,                                \
                                                                  state.axisState.at(+Direction::DIR_##dir))

    GET_AXIS_STATE(UP);
    GET_AXIS_STATE(DOWN);
    GET_AXIS_STATE(LEFT);
    GET_AXIS_STATE(RIGHT);
#undef GET_AXIS_STATE

#define GET_DPAD_STATE(dir)                                                                                            \
  state.dPadState.at(+Direction::DIR_##dir) = getGamepadDPadDirection(device,                                          \
                                                                      Direction::DIR_##dir,                            \
                                                                      state.dPadState.at(+Direction::DIR_##dir))

    GET_DPAD_STATE(UP);
    GET_DPAD_STATE(DOWN);
    GET_DPAD_STATE(LEFT);
    GET_DPAD_STATE(RIGHT);
#undef GET_DPAD_STATE

    for (const int16_t button : views::iota(0, SDL_GAMEPAD_BUTTON_COUNT)) {
      state.buttonState.at(button) = getGamepadButtonState(device, button, state.buttonState.at(button));
    }
  }

  for (const auto &vk : mKeyMap | views::values) {
    auto state = KeyState::KEY_FREE;
    if (std::is_between<true>(vk->scancode, 0, SDL_SCANCODE_COUNT)) state = mKeyboardState.at(vk->scancode);
    if (state == KeyState::KEY_FREE) {
      if (const int16_t indexPad = vk->gamepadIndex; std::is_between<true>(indexPad, 0, mGamepadDeviceList.size())) {
        if (std::is_between<true>(vk->gamepadButton, 0, mGamepadState.at(indexPad).buttonState.size()))
          state = mGamepadState.at(indexPad).buttonState.at(vk->gamepadButton);
      }
    }

    vk->state = state;
  }
}

void Input::onEvent(const SDL_Event &event) {
  switch (event.type) {
  case SDL_EVENT_KEYBOARD_ADDED: {
    const auto id = event.kdevice.which;
    mKeyboardDevice.keyboardList.push_back(KeyboardInputDevice::Metadata{.id = id,
                                                                         .name = SDL_GetKeyboardNameForID(id)});
    break;
  }
  case SDL_EVENT_KEYBOARD_REMOVED: {
    auto id = event.kdevice.which;
    std::erase_if(mKeyboardDevice.keyboardList, [id](const auto &meta) { return meta.id == id; });
    break;
  }
  case SDL_EVENT_MOUSE_ADDED: {
    const auto id = event.mdevice.which;
    mMouseDevice.mouseList.push_back(MouseInputDevice::Metadata{.id = id, .name = SDL_GetMouseNameForID(id)});
    break;
  }
  case SDL_EVENT_MOUSE_REMOVED: {
    auto id = event.mdevice.which;
    std::erase_if(mMouseDevice.mouseList, [id](const auto &meta) { return meta.id == id; });
    break;
  }
  case SDL_EVENT_GAMEPAD_ADDED: {
    const auto id = event.gdevice.which;
    GamepadInputDevice device;
    device.gamepad.reset(SDL_OpenGamepad(id));
    if (!device.gamepad) {
      DNH_LOG_WARNING("Input: Failed to open gamepad device with ID {}. [{}]", id, SDL_GetError());
      break;
    }
    device.id = id;

    device.name = SDL_GetGamepadNameForID(id);
    device.vendorID = SDL_GetGamepadVendorForID(id);
    device.productID = SDL_GetGamepadProductForID(id);
    device.productGuid = SDL_GetGamepadGUIDForID(id);

    // TODO: Firmware Version (SDL_GetJoystickProductVersionForID)
    // TODO: Serial Number (SDL_GetJoystickSerial (after opening))
    // TODO: Device Path (SDL_GetJoystickPathForID)

    device.axisRaw = {};
    device.axisVector = {};
    device.buttons.reset();
    device.responseThreshold = 0.5f;
    mGamepadDeviceList.push_back(MOVE(device));
    break;
  }
  case SDL_EVENT_GAMEPAD_REMOVED: {
    auto id = event.gdevice.which;
    std::erase_if(mGamepadDeviceList, [id](const auto &device) { return device.id == id; });
    break;
  }
  default:
    break;
  }
}

KeyState Input::getKeyState(const SDL_Scancode key) const {
  if (key >= SDL_SCANCODE_COUNT) return KeyState::KEY_FREE;
  return mKeyboardState.at(key);
}

KeyState Input::getMouseState(const MouseButton button) const {
  if (button >= MOUSE_BUTTON_COUNT) return KeyState::KEY_FREE;
  return mMouseState.at(button);
}

KeyState Input::getGamepadState(const int16_t padNo, const SDL_GamepadButton button) const {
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
  const Rc<InputMapping> key = getVirtualKey(id);
  return key ? key->state : KeyState::KEY_FREE;
}

Rc<InputMapping> Input::getVirtualKey(const VirtualKey id) { return findOptional(mKeyMap, id); }

bool Input::isTargetKeyCode(const int16_t keyCode) {
  return ranges::any_of(mKeyMap | views::values, [&](const Rc<InputMapping> &key) { return keyCode == key->scancode; });
}
