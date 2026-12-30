#pragma once

#include "danmakufu/core/Math.hpp"
#include "danmakufu/core/Types.hpp"

#include <cmath>

namespace danmakufu {
// Mouse control of the player: the mouse never moves the player itself, it only presses the arrow keys for it (and Slow, Bomb), so the
// player walks to the cursor at its own speed and a replay of the keys is a replay of the mouse.

struct SteerInput {
  glm::dvec2 player{};   // where the player is, in the same coordinates as `target` (the STG frame)
  glm::dvec2 target{};   // where the cursor points
  double speedFast{0.0}; // the player's speeds per frame (the longest step one axis takes)
  double speedSlow{0.0};
  bool slowHeld{false};  // the Slow key is really held: the steps are the slow ones
  bool autoSlow{false};  // creep (slow speed) when near the target, for precise placing
};

struct SteerKeys {
  bool left{false}, right{false}, up{false}, down{false};
  bool slow{false}; // set only for auto-slow; a really held Slow key is not this function's to report

  bool operator==(const SteerKeys &) const = default;
};

// Within this many fast steps of the cursor, auto-slow switches to the slow speed.
inline constexpr double STEER_AUTO_SLOW_STEPS = 4.0;

[[nodiscard]] inline SteerKeys steer(const SteerInput &in) {
  SteerKeys keys;

  const double fast = std::max(in.speedFast, 0.0);
  const double slowSpeed = in.speedSlow > 0.0 ? in.speedSlow : fast;
  const glm::dvec2 delta = in.target - in.player;

  keys.slow = in.autoSlow && glm::length(delta) < fast * STEER_AUTO_SLOW_STEPS;
  const double speed = in.slowHeld || keys.slow ? slowSpeed : fast;

  // A key press is a whole step, so a position closer than half a step to the target has to count as there: otherwise the player
  // steps past it, then back, and shakes.
  const double dead = speed * 0.5;
  keys.left = delta.x < -dead;
  keys.right = delta.x > dead;
  keys.up = delta.y < -dead;
  keys.down = delta.y > dead;
  return keys;
}

// What a key reads as this frame when something other than the keyboard may be holding it as well. `real` is what the keyboard says;
// `heldNow`/`heldBefore` are whether the other source holds it now and held it the frame before.
[[nodiscard]] inline KeyState mergeSyntheticKeyState(const KeyState real, const bool heldNow, const bool heldBefore) {
  const bool realDown = real == KeyState::KEY_PUSH || real == KeyState::KEY_HOLD;
  if (realDown) return real;
  if (heldNow) return heldBefore ? KeyState::KEY_HOLD : KeyState::KEY_PUSH;
  if (heldBefore && real == KeyState::KEY_FREE) return KeyState::KEY_PULL;
  return real;
}
} // namespace danmakufu
