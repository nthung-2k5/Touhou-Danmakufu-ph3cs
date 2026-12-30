// The movement step. Like BulletMath.cpp, compiled without floating-point contraction: each line is one rounding.

#include "danmakufu/bullet/Movement.hpp"

#include "danmakufu/bullet/BulletMath.hpp"

#include <cmath>

namespace danmakufu::bullet {
void syncPolar(MovementState &state) {
  const float c = math::cosDeg(state.angle);
  const float s = math::sinDeg(state.angle);
  state.vx = c * state.speed;
  state.vy = s * state.speed;
}

void syncCartesian(MovementState &state) {
  const float xx = state.vx * state.vx;
  const float yy = state.vy * state.vy;
  state.speed = math::sqrt(xx + yy);
  if (state.vx != 0.0f || state.vy != 0.0f) state.angle = math::atan2Deg(state.vy, state.vx);
}

bool stepMovement(MovementState &state) {
  if (!state.cartesian) {
    state.speed = state.speed + state.accel;
    if (state.accel > 0.0f && state.speed > state.maxSpeed) state.speed = state.maxSpeed;
    if (state.accel < 0.0f && state.speed < state.maxSpeed) state.speed = state.maxSpeed;
    state.angle = state.angle + state.turn;
    syncPolar(state);
  } else {
    syncCartesian(state);
  }
  state.x = state.x + state.vx;
  state.y = state.y + state.vy;
  return std::isfinite(state.x) && std::isfinite(state.y) && std::isfinite(state.vx) && std::isfinite(state.vy);
}
} // namespace danmakufu::bullet
