#include <doctest/doctest.h>

#include "danmakufu/core/DisplayScaling.hpp"
#include "danmakufu/core/Steering.hpp"

#include <numbers>

using namespace danmakufu;

namespace {
SteerInput at(const double px, const double py, const double tx, const double ty) {
  return SteerInput{.player = {px, py}, .target = {tx, ty}, .speedFast = 4.0, .speedSlow = 1.5};
}

// Plays the steering out the way the stage moves the player (Move(): a key is a whole step, a diagonal is 1/sqrt(2) of it on
// each axis), so the tests can say where the player ends up rather than just which keys are pressed.
glm::dvec2 step(const glm::dvec2 player, const SteerKeys &keys, const double speed) {
  double sx = 0, sy = 0;
  if (keys.left && !keys.right) sx -= speed;
  if (!keys.left && keys.right) sx += speed;
  if (keys.up && !keys.down) sy -= speed;
  if (!keys.up && keys.down) sy += speed;
  if (sx != 0 && sy != 0) {
    sx /= std::numbers::sqrt2;
    sy /= std::numbers::sqrt2;
  }
  return {player.x + sx, player.y + sy};
}
} // namespace

TEST_CASE("mouse steering: the keys point from the player to the cursor") {
  CHECK(steer(at(100, 100, 200, 100)) == SteerKeys{.right = true});
  CHECK(steer(at(100, 100, 0, 100)) == SteerKeys{.left = true});
  CHECK(steer(at(100, 100, 100, 0)) == SteerKeys{.up = true});
  CHECK(steer(at(100, 100, 100, 300)) == SteerKeys{.down = true});
  CHECK(steer(at(100, 100, 150, 20)) == SteerKeys{.right = true, .up = true});
}

TEST_CASE("mouse steering: no key when the player is as good as there") {
  CHECK(steer(at(100, 100, 100, 100)) == SteerKeys{});
  CHECK(steer(at(100, 100, 101.9, 98.1)) == SteerKeys{}); // under half a fast step (2) on each axis
  CHECK(steer(at(100, 100, 102.5, 100)).right);
}

TEST_CASE("mouse steering: the player walks to the cursor and settles there") {
  for (const glm::dvec2 target : {glm::dvec2{300, 40}, glm::dvec2{12, 400}, glm::dvec2{137.3, 211.9}}) {
    glm::dvec2 player{100, 100};
    SteerKeys last;
    int frames = 0;
    for (; frames < 500; ++frames) {
      last = steer(SteerInput{.player = player, .target = target, .speedFast = 4.0, .speedSlow = 1.5});
      if (last == SteerKeys{}) break;
      player = step(player, last, 4.0);
    }
    INFO("target " << target.x << "," << target.y);
    CHECK(frames < 500);                           // it stops: no shaking around the cursor
    CHECK(glm::distance(player, target) <= 4.0);   // within one step of it
  }
}

TEST_CASE("mouse steering: the player does not walk through the cursor and back") {
  glm::dvec2 player{0, 0};
  const glm::dvec2 target{50, 0};
  int turnarounds = 0;
  bool wasRight = false;
  for (int i = 0; i < 100; ++i) {
    const SteerKeys keys = steer(SteerInput{.player = player, .target = target, .speedFast = 4.0, .speedSlow = 1.5});
    if (keys.left && wasRight) ++turnarounds;
    wasRight = keys.right;
    player = step(player, keys, 4.0);
  }
  CHECK(turnarounds == 0);
}

TEST_CASE("mouse steering: a held Slow key makes the steps smaller, so the dead zone too") {
  SteerInput in = at(100, 100, 102.0, 100);
  CHECK_FALSE(steer(in).right); // 2.0 is not more than half of 4
  in.slowHeld = true;
  CHECK(steer(in).right);       // but is more than half of 1.5
  CHECK_FALSE(steer(in).slow);  // (the held key is the keyboard's, not reported here)
}

TEST_CASE("mouse steering: auto-slow creeps near the cursor and only then") {
  SteerInput in = at(100, 100, 108, 100);
  in.autoSlow = true;
  CHECK(steer(in).slow); // 8 is within 4 fast steps (16)

  in.target = {200, 100};
  CHECK_FALSE(steer(in).slow);
  CHECK(steer(in).right);

  in.autoSlow = false;
  in.target = {108, 100};
  CHECK_FALSE(steer(in).slow);
}

TEST_CASE("mouse steering: a player without a slow speed uses the fast one") {
  SteerInput in{.player = {0, 0}, .target = {1.5, 0}, .speedFast = 4.0, .speedSlow = 0.0, .slowHeld = true};
  CHECK_FALSE(steer(in).right); // 1.5 < 2
  in.target = {2.5, 0};
  CHECK(steer(in).right);
}

TEST_CASE("synthetic keys: held by the other source reads as push, hold, pull") {
  using enum KeyState;
  CHECK(mergeSyntheticKeyState(KEY_FREE, true, false) == KEY_PUSH);
  CHECK(mergeSyntheticKeyState(KEY_FREE, true, true) == KEY_HOLD);
  CHECK(mergeSyntheticKeyState(KEY_FREE, false, true) == KEY_PULL);
  CHECK(mergeSyntheticKeyState(KEY_FREE, false, false) == KEY_FREE);
}

TEST_CASE("synthetic keys: a key the keyboard holds stays the keyboard's") {
  using enum KeyState;
  CHECK(mergeSyntheticKeyState(KEY_PUSH, true, false) == KEY_PUSH);
  CHECK(mergeSyntheticKeyState(KEY_HOLD, true, true) == KEY_HOLD);
  CHECK(mergeSyntheticKeyState(KEY_HOLD, false, true) == KEY_HOLD);
  // the keyboard's own release is not hidden by a source that let go the frame before
  CHECK(mergeSyntheticKeyState(KEY_PULL, false, true) == KEY_PULL);
  // ... and a source that still holds it after the keyboard let go keeps it pressed
  CHECK(mergeSyntheticKeyState(KEY_PULL, true, true) == KEY_HOLD);
}

TEST_CASE("frame from window: through the letterbox") {
  const glm::ivec2 frame{640, 480};

  // a 16:9 window: the picture is 1440x1080 starting at x = 240
  const DisplayFit wide = fitDisplay({1920, 1080}, frame, ScalingMode::BILINEAR);
  CHECK(frameFromWindow(wide, {240, 0}, frame) == glm::dvec2{0, 0});
  CHECK(frameFromWindow(wide, {1680, 1080}, frame) == glm::dvec2{640, 480});
  CHECK(frameFromWindow(wide, {960, 540}, frame) == glm::dvec2{320, 240});

  // in a bar it is outside the frame
  CHECK(frameFromWindow(wide, {100, 540}, frame).x < 0);

  // integer scaling at 2x
  const DisplayFit integer = fitDisplay({1920, 1080}, frame, ScalingMode::INTEGER);
  CHECK(frameFromWindow(integer, {320 + 100, 60 + 100}, frame) == glm::dvec2{50, 50});

  // nothing drawn: no division by zero
  CHECK(frameFromWindow(DisplayFit{}, {10, 10}, frame) == glm::dvec2{0, 0});
}
