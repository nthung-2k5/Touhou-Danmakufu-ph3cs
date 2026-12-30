#pragma once

#include "danmakufu/core/Singleton.hpp"

#include "danmakufu/core/Types.hpp"

#include <glm/vec2.hpp>

namespace danmakufu {
class Input final : public Singleton<Input> {
  friend class Singleton;

  Input();
  ~Input() override;

public:
  struct KeyboardInputDevice {
    struct Metadata {
      SDL::KeyboardID id{};
      const char *name{};
    };

    Vec<Metadata> keyboardList;

    BitArray<SDL::SCANCODE_COUNT> state{};
  };

  struct MouseInputDevice {
    struct Metadata {
      SDL::MouseID id{};
      const char *name{};
    };

    Vec<Metadata> mouseList;

    glm::vec2 position;
    float deltaZ{};
    BitArray<MOUSE_BUTTON_COUNT> state{};
  };

  struct GamepadInputDevice {
    SDL::JoystickID id{};
    SDL::Gamepad gamepad;

    const char *name{};
    SDL::GUID productGuid{};
    uint16_t vendorID{};
    uint16_t productID{};

    glm::ivec2 axisRaw{};   // Raw axis values (-32768 to 32767)
    glm::vec2 axisVector{}; // Normalized axis vector (-1.0 to 1.0, 0.0 means < deadzone)
    BitArray<SDL::GAMEPAD_BUTTON_COUNT> buttons{};

    float responseThreshold;
  };

  struct GamepadState {
    Array<KeyState, 4> axisState{};
    Array<KeyState, 4> dPadState{};
    Array<KeyState, SDL::GAMEPAD_BUTTON_COUNT> buttonState{};
  };

private:
  KeyboardInputDevice mKeyboardDevice;
  MouseInputDevice mMouseDevice;
  Vec<GamepadInputDevice> mGamepadDeviceList;

  Array<KeyState, SDL::SCANCODE_COUNT> mKeyboardState{}; // Keyboard key states
  Array<KeyState, MOUSE_BUTTON_COUNT> mMouseState{};     // Mouse key states
  Vec<GamepadState> mGamepadState;                       // Gamepad key states

  bool pollKeyboard();
  bool pollMouse();
  bool pollGamepad();

  KeyState getKeyboardKeyState(SDL::Scancode code, KeyState state) const;
  KeyState getMouseButtonState(MouseButton button, KeyState state) const;

  static KeyState getGamepadButtonState(const GamepadInputDevice &device, int16_t button, KeyState state);
  static KeyState getGamepadAxisState(const GamepadInputDevice &device, Direction dir, KeyState state);
  static KeyState getGamepadDPadDirection(const GamepadInputDevice &device, Direction direction, KeyState state);

  static KeyState getKeyState(bool pressed, KeyState prevState);

  BTreeMap<VirtualKey, Rc<InputMapping>> mKeyMap;

public:
  // Replay support. The keys a stage reacts to (the arrows, shot, bomb, slow move, user 1/2) are recorded once per stage
  // frame, or played back from such a recording instead of the real keyboard; everything else (OK/Cancel/Pause) always
  // stays real. replayAdvance() is the per-frame step and must run before anything of the frame reads a key.
  enum class ReplayMode : uint8_t { Off, Record, Play };

  // Starts recording / playing. Until the first replayAdvance() every replay key reads as free, so the first frame is the
  // same whatever the player happens to be holding. `frames` is the recording to play (ignored when recording).
  void replayStart(ReplayMode mode, Vec<uint32_t> frames = {});
  void replayStop();
  // With `record` false (a paused stage) a recording keeps reading the real keyboard - a menu over the stage needs the
  // arrows - but adds no frame, so the recording stays in step with the stage's own frames.
  void replayAdvance(bool record = true);

  ReplayMode replayMode() const { return mReplayMode; }

  // One packed word per frame (2 bits of KeyState per replay key).
  const Vec<uint32_t> &replayFrames() const { return mReplayFrames; }

  // AddReplayTargetVirtualKey: records (and plays back) another key besides the nine of a stage. The slots are taken in the order the
  // keys are added, so a replay plays back only for scripts that add the same keys in the same order. There is room for 7; false
  // if the key is already recorded (one of the nine counts), is invalid, or the slots are used up.
  static constexpr size_t MAX_EXTRA_REPLAY_KEYS = 7;
  bool addReplayTargetKey(VirtualKey id);

  // True once a played recording has no frames left.
  bool replayExhausted() const { return mReplayMode == ReplayMode::Play && mReplayPosition >= mReplayFrames.size(); }

private:
  ReplayMode mReplayMode{ReplayMode::Off};
  Vec<uint32_t> mReplayFrames;
  size_t mReplayPosition{0};
  uint32_t mReplayCurrent{0};
  uint32_t mSyntheticHeld{0}; // applySyntheticKeys() of the frame before
  Array<KeyState, 32> mRealKeyState{}; // by replay slot: the keyboard's say, before applySyntheticKeys()

  static int replaySlot(VirtualKey id);       // the nine keys of a stage: slots 0 to 8, -1 for any other
  Vec<VirtualKey> mExtraReplayKeys;           // slots 9 and on, in the order they were added
  int slotOf(VirtualKey id) const;            // either kind of slot, -1 for a key that is not recorded
  uint32_t packReplayKeys();

public:
  void update();
  void onEvent(const SDL::Event &event);

  KeyState getKeyState(SDL::Scancode key) const;
  KeyState getMouseState(MouseButton button) const;
  KeyState getGamepadState(int16_t padNo, SDL::GamepadButton button) const;

  float getMouseMoveZ() const { return mMouseDevice.deltaZ; }

  glm::vec2 getMousePosition() const { return mMouseDevice.position; }

  void resetInputState();
  void resetMouseState();
  void resetKeyState();
  void resetGamepadState(int16_t gamepadIndex = -1);

  const KeyboardInputDevice *getKeyboardDevice() const { return &mKeyboardDevice; }

  const MouseInputDevice *getMouseDevice() const { return &mMouseDevice; }

  size_t getGamepadDeviceCount() const { return mGamepadDeviceList.size(); }

  GamepadInputDevice *getGamepadDevice(int16_t padIndex);
  const GamepadInputDevice *getGamepadDevice(int16_t padIndex) const;

  void clearKeyState();

  void addKeyMap(const VirtualKey id, const Rc<InputMapping> &key) { mKeyMap[id] = key; }

  void deleteKeyMap(const VirtualKey id) { mKeyMap.erase(id); };

  void clearKeyMap() { mKeyMap.clear(); };

  // Keys something other than the keyboard holds this frame (the mouse steering the player). `held` has the bits of
  // keyBit(): they read as pressed (push, then hold, then pull when let go) unless the keyboard holds them itself. Call it
  // every frame while it is in use - with 0 when nothing is held, to let the keys go - after update() and before
  // replayAdvance(), so a recording takes them for what they are: key presses.
  void applySyntheticKeys(uint32_t held);

  // The bit of a replay key (the arrows, shot, bomb, slow move, user 1/2) in applySyntheticKeys(); 0 for any other key.
  static uint32_t keyBit(VirtualKey id);

  // What the keyboard (or pad) alone says of a key this frame, whatever a replay or applySyntheticKeys() made of it.
  KeyState getRealVirtualKeyState(VirtualKey id);

  KeyState getVirtualKeyState(VirtualKey id);
  Rc<InputMapping> getVirtualKey(VirtualKey id);
  bool isTargetKeyCode(int16_t keyCode);
};
} // namespace danmakufu
