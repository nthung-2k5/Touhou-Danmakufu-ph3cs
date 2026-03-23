#pragma once
#include "Types.hpp"

#include "Util/MagnumMath.hpp"

#include <SDL3/SDL_events.h>
#include <SDL3/SDL_keyboard.h>
#include <SDL3/SDL_mouse.h>

class Input final : public Singleton<Input> {
  friend class Singleton;

public:
  struct KeyboardInputDevice {
    struct Metadata {
      SDL_KeyboardID id{};
      const char* name{};
    };

    Vec<Metadata> keyboardList;

    BitArray<SDL_SCANCODE_COUNT> state{};
  };

  struct MouseInputDevice {
    struct Metadata {
      SDL_MouseID id{};
      const char* name{};
    };

    Vec<Metadata> mouseList;

    Magnum::Vector2 position;
    float deltaZ{};
    BitArray<MOUSE_BUTTON_COUNT> state{};
  };

  struct GamepadInputDevice {
    SDL_JoystickID id{};
    Box<SDL_Gamepad, decltype(&SDL_CloseGamepad)> gamepad{nullptr, &SDL_CloseGamepad};

    const char* name{};
    SDL_GUID productGuid{};
    uint16_t vendorID{};
    uint16_t productID{};

    Magnum::Vector2i axisRaw{};    // Raw axis values (-32768 to 32767)
    Magnum::Vector2 axisVector{}; // Normalized axis vector (-1.0 to 1.0, 0.0 means < deadzone)
    BitArray<SDL_GAMEPAD_BUTTON_COUNT> buttons{};

    float responseThreshold;
  };

  struct GamepadState {
    Array<KeyState, 4> axisState{};
    Array<KeyState, 4> dPadState{};
    Array<KeyState, SDL_GAMEPAD_BUTTON_COUNT> buttonState{};
  };

private:
  KeyboardInputDevice mKeyboardDevice;
  MouseInputDevice mMouseDevice;
  Vec<GamepadInputDevice> mGamepadDeviceList;

  Array<KeyState, SDL_SCANCODE_COUNT> mKeyboardState{}; // Keyboard key states
  Array<KeyState, MOUSE_BUTTON_COUNT> mMouseState{};    // Mouse key states
  Vec<GamepadState> mGamepadState;                      // Gamepad key states

  bool pollKeyboard();
  bool pollMouse();
  bool pollGamepad();

  [[nodiscard]] KeyState getKeyboardKeyState(SDL_Scancode code, KeyState state) const;
  [[nodiscard]] KeyState getMouseButtonState(MouseButton button, KeyState state) const;

  static KeyState getGamepadButtonState(const GamepadInputDevice &device, int16_t button, KeyState state);
  static KeyState getGamepadAxisState(const GamepadInputDevice &device, Direction dir, KeyState state);
  static KeyState getGamepadDPadDirection(const GamepadInputDevice &device, Direction direction, KeyState state);

  static KeyState getKeyState(bool pressed, KeyState prevState);

  BTreeMap<VirtualKey, Rc<InputMapping>> mKeyMap;

public:
  Input();
  ~Input() override;

  void update();
  void onEvent(const SDL_Event &event);

  [[nodiscard]] KeyState getKeyState(SDL_Scancode key) const;
  [[nodiscard]] KeyState getMouseState(MouseButton button) const;
  [[nodiscard]] KeyState getGamepadState(int16_t padNo, SDL_GamepadButton button) const;

  [[nodiscard]] float getMouseMoveZ() const { return mMouseDevice.deltaZ; }

  [[nodiscard]] Magnum::Vector2 getMousePosition() const { return mMouseDevice.position; }

  void resetInputState();
  void resetMouseState();
  void resetKeyState();
  void resetGamepadState(int16_t gamepadIndex = -1);

  [[nodiscard]] const KeyboardInputDevice *getKeyboardDevice() const { return &mKeyboardDevice; }

  [[nodiscard]] const MouseInputDevice *getMouseDevice() const { return &mMouseDevice; }

  [[nodiscard]] size_t getGamepadDeviceCount() const { return mGamepadDeviceList.size(); }

  [[nodiscard]] GamepadInputDevice *getGamepadDevice(int16_t padIndex);
  [[nodiscard]] const GamepadInputDevice *getGamepadDevice(int16_t padIndex) const;

  void clearKeyState();

  void addKeyMap(const VirtualKey id, const Rc<InputMapping> &key) { mKeyMap[id] = key; }

  void deleteKeyMap(const VirtualKey id) { mKeyMap.erase(id); };

  void clearKeyMap() { mKeyMap.clear(); };

  KeyState getVirtualKeyState(VirtualKey id);
  Rc<InputMapping> getVirtualKey(VirtualKey id);
  bool isTargetKeyCode(int16_t keyCode);
};
