#include "danmakufu/scene/MouseSteering.hpp"

#include "danmakufu/scripting/ScriptWorld.hpp"
#include "danmakufu/stage/Player.hpp"
#include "danmakufu/configuration/DnhConfiguration.hpp"
#include "danmakufu/core/Log.hpp"
#include "danmakufu/core/Steering.hpp"
#include "danmakufu/graphics/Graphics.hpp"
#include "danmakufu/input/Input.hpp"
#include "danmakufu/Engine.hpp"

using namespace danmakufu;

namespace {
bool isDown(const KeyState state) { return state == KeyState::KEY_PUSH || state == KeyState::KEY_HOLD; }

constexpr VirtualKey ARROWS[] = {VirtualKey::KEY_LEFT, VirtualKey::KEY_RIGHT, VirtualKey::KEY_UP, VirtualKey::KEY_DOWN};
} // namespace

void MouseSteering::capture(const bool wanted) {
  if (wanted == mCaptured) return;
  mCaptured = wanted;
  engine().graphics().captureMouse(wanted, true);
}

void MouseSteering::release() {
  capture(false);
  mSteering = false;
  mLastMouse.reset();
  Input::instance().applySyntheticKeys(0);
}

void MouseSteering::update() {
  Input &input = Input::instance();
  const MouseControl mode = DnhConfiguration::instance().mouseControl;

  stage::StageWorld &harness = engine().scriptWorld().harness();
  stage::StageController *stage = harness.stage();
  const Rc<stage::PlayerObject> player = stage ? stage->GetPlayerObject() : nullptr;

  // Whether there is a stage with a player in it at all (a title screen has none). Pausing or losing the focus only suspends the
  // steering; the stage ending (or the setting turned off) forgets it.
  if (mode == MouseControl::OFF || !player) {
    if (mCaptured || mSteering || mLastMouse) release();
    return;
  }

  Graphics &graphics = engine().graphics();
  const bool active = !harness.isPaused() && graphics.windowHasFocus() && input.replayMode() != Input::ReplayMode::Play;

  // The right button turns the mouse control off and on again (for the rest of the run): off, the cursor is the ordinary one,
  // free and visible, and the mouse does nothing in the stage.
  if (active && input.getMouseState(MOUSE_BUTTON_RIGHT) == KeyState::KEY_PUSH) {
    mEnabled = !mEnabled;
    mSteering = false; // (a mouse that has stood still does not walk the player to where it rests)
    mLastMouse.reset();
    DNH_LOG_INFO("MouseSteering: mouse control {}", mEnabled ? "on" : "off");
  }

  const bool live = active && mEnabled;
  capture(live);
  if (!live) {
    input.applySyntheticKeys(0);
    return;
  }

  const glm::vec2 mouse = input.getMousePosition();
  if (!mLastMouse) {
    mLastMouse = mouse;
  } else if (glm::distance(mouse, *mLastMouse) >= 1.0f) {
    mLastMouse = mouse;
    mSteering = true;
  }

  // The keyboard takes over for as long as it is used.
  for (const VirtualKey arrow : ARROWS) {
    if (isDown(input.getRealVirtualKeyState(arrow))) mSteering = false;
  }

  uint32_t held = 0;
  if (isDown(input.getMouseState(MOUSE_BUTTON_LEFT))) held |= Input::keyBit(VirtualKey::KEY_BOMB);

  if (mSteering) {
    const glm::vec2 target = graphics.stageFromMouse(mouse);
    const SteerKeys keys = steer(
      SteerInput{
        .player = {player->position[0], player->position[1]},
        .target = {target.x, target.y},
        .speedFast = player->GetFastSpeed(),
        .speedSlow = player->GetSlowSpeed(),
        .slowHeld = isDown(input.getRealVirtualKeyState(VirtualKey::KEY_SLOWMOVE)),
        .autoSlow = mode == MouseControl::AUTO_SLOW,
      }
    );

    if (keys.left) held |= Input::keyBit(VirtualKey::KEY_LEFT);
    if (keys.right) held |= Input::keyBit(VirtualKey::KEY_RIGHT);
    if (keys.up) held |= Input::keyBit(VirtualKey::KEY_UP);
    if (keys.down) held |= Input::keyBit(VirtualKey::KEY_DOWN);
    if (keys.slow) held |= Input::keyBit(VirtualKey::KEY_SLOWMOVE);
  }

  input.applySyntheticKeys(held);
}
