#pragma once

namespace danmakufu {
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

enum class ColorMode : uint8_t {
  COLOR_MODE_32BIT,
  COLOR_MODE_16BIT,
};

enum class ScreenMode : uint8_t {
  FULLSCREEN,
  WINDOWED,
};

// How the fixed-size frame is scaled up to the window (the last pass of a frame).
enum class ScalingMode : uint8_t {
  NEAREST,         // hard pixels, any size
  BILINEAR,        // smooth, any size (what the engine always did)
  BICUBIC,         // Catmull-Rom: smooth but sharper than bilinear
  INTEGER,         // nearest at the largest whole multiple that fits (black bars for the rest)
  SHARP_BILINEAR,  // nearest at the whole multiple below the real scale, then linear (same as bilinear below 2x)
  LANCZOS,         // Lanczos3: the sharpest of the smooth filters (slight ringing at hard edges)
  PIXEL_ART,       // texels stay flat, their edges one output pixel wide at any size
};

// Whether the mouse steers the player while a stage runs (by pressing the arrow keys for it, so replays stay valid).
enum class MouseControl : uint8_t {
  OFF,
  ON,        // the player walks to the cursor; left button = bomb, right button = turn the mouse control off/on
  AUTO_SLOW, // the same, and the player creeps (slow speed) when it is near the cursor
};

enum class BlendMode : uint8_t {
  NONE,        // No blending
  ALPHA,       // Alpha blending
  ADD_RGB,     // Add blending, alpha ignored
  ADD_ARGB,    // Add blending
  MULTIPLY,    // Multiply blending
  SUBTRACT,    // Reverse-subtract blending
  SHADOW,      // Invert-multiply blending
  INV_DESTRGB, // Difference blending in Ph*tosh*p
  ALPHA_INV,   // Alpha blending, but the source color is inverted

  RESET = 0xff,
};

enum class RefreshRate : uint8_t {
  FPS_NORMAL = 0, // 1/1
  FPS_HALF,       // 1/2
  FPS_THIRD,      // 1/3
  FPS_VARIABLE,
};

// What the files a script may reach: granted by the game's th_dnh.def (scripting.fileAccess), never by the script itself.
enum class FileAccessLevel : uint8_t {
  SANDBOX, // reads inside the game folder, writes nothing (engine-owned save files aside)
  GAME,    // reads and writes inside the game folder
  FULL,    // reads and writes anywhere the user can
};
} // namespace danmakufu
