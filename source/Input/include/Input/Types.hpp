#pragma once
#include <SDL3/SDL_gamepad.h>
#include <SDL3/SDL_scancode.h>

enum class VirtualKey : int16_t {
  KEY_INVALID = -1,

  KEY_LEFT,
  KEY_RIGHT,
  KEY_UP,
  KEY_DOWN,

  KEY_OK,
  KEY_CANCEL,

  KEY_SHOT,
  KEY_BOMB,
  KEY_SLOWMOVE,
  KEY_USER1,
  KEY_USER2,

  KEY_PAUSE,

  VK_USER_ID_STAGE = 256,
  VK_USER_ID_PLAYER = 512,
};

enum class Direction : uint8_t {
  DIR_UP,
  DIR_DOWN,
  DIR_LEFT,
  DIR_RIGHT,
};

enum MouseButton : uint8_t {
  MOUSE_BUTTON_LEFT,
  MOUSE_BUTTON_RIGHT,
  MOUSE_BUTTON_MIDDLE,
  MOUSE_BUTTON_X1, // Typically the "back" button on a mouse
  MOUSE_BUTTON_X2, // Typically the "forward" button on a mouse
  MOUSE_BUTTON_COUNT
};

enum class KeyState : uint8_t {
  KEY_FREE = 0, // Key is free, both in the previous and current frame
  KEY_PUSH = 1, // Key was free in the previous frame, now pressed
  KEY_PULL = 2, // Key was pressed in the previous frame, now free
  KEY_HOLD = 3, // Key is being pressed, both in the previous and current frame
};

struct InputMapping {
  InputMapping(const SDL_Scancode scancode, const int16_t gamepadIndex, const SDL_GamepadButton gamepadButton)
      : scancode{scancode}, gamepadIndex{gamepadIndex}, gamepadButton{gamepadButton} {}

  SDL_Scancode scancode;              // Keyboard key ID
  int16_t gamepadIndex;               // Gamepad object index
  SDL_GamepadButton gamepadButton;    // Gamepad key ID
  KeyState state{KeyState::KEY_FREE}; // Key state
};
