#pragma once

// The movement step of the specification, for one bullet: what the host runs after the programs step. Polar bullets: SPEED +=
// ACCEL (held at MAX_SPEED once reached), ANGLE += TURN, then move SPEED along ANGLE. Cartesian bullets move by VELOCITY. Both
// views are left consistent. Returns false if the position or velocity became NaN or infinite (the host deletes the bullet).

namespace danmakufu::bullet {
struct MovementState {
  float x = 0, y = 0;
  float speed = 0, angle = 0, accel = 0, maxSpeed = 0, turn = 0;
  float vx = 0, vy = 0;
  bool cartesian = false;
};

bool stepMovement(MovementState &state);

// Recomputes VELOCITY from SPEED and ANGLE
void syncPolar(MovementState &state);
// Recomputes SPEED and ANGLE from VELOCITY (ANGLE kept when VELOCITY is zero)
void syncCartesian(MovementState &state);
} // namespace danmakufu::bullet
