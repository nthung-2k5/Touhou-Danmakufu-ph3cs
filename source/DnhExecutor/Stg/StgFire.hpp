#pragma once

#include "Core/Std.hpp"

#include <cstdint>

class StgStageController;
class StgMoveObject;

// Bullets described as data and fired natively: a style (shot data id, delay), a shape (where the bullets go and at which angles),
// a motion (how each moves, and what it changes to later). Scripts build a description once and fire it in one call, whatever the
// bullet count; an emitter fires one on its own every few frames from an object that carries it.
//
// The description crosses from the scripts as a flat array of doubles (see FireSpec::parse for the layout). Numbers in a motion may
// be random ranges: each bullet draws its own from the stage's random generator when it is fired, in a fixed order (bullets in
// shape order; for each, the start values speed, angle, acceleration, max speed, angular velocity, then those of each later change).
// A shot made this way is the same as one made by CreateShotA1 / A2 (and AddPatternA1 / AddPattern) with the same numbers.
namespace danmakufu::stg {

// One number of a motion: a constant, a random range drawn per bullet, or "leave as it is" (only meaningful in a later change)
struct FireValue {
  enum Mode : u8 { Constant = 0, Random = 1, Unset = 2 };
  Mode mode = Unset;
  double a = 0;
  double b = 0;

  bool isSet() const { return mode != Unset; }
};

struct FireMotion {
  // Start: Linear = CreateShotA1 (speed, angle); Accelerating = CreateShotA2 (also acceleration, max speed, angular velocity).
  // Later changes: Reset = AddPatternA1 (everything else zeroed), Change = AddPattern (only what is set).
  enum Kind : u8 { Linear = 0, Accelerating = 1, Reset = 2, Change = 3 };
  Kind kind = Linear;
  int frame = 0;      // a later change: frames after the shot is fired
  bool aim = false;   // the start: the angle is from the line to the player; a change: relative to the player as it starts
  FireValue speed, angle, acceleration, maxSpeed, angularVelocity;
};

struct FireShape {
  enum Kind : u8 { Single = 0, Ring = 1, Spread = 2 };
  Kind kind = Single;
  int ways = 1;           // bullets around the ring or across the spread
  double arc = 0;         // spread: degrees from the first bullet to the last
  double angle = 0;       // added to every bullet's angle
  double radius = 0;      // bullets start this far from the fire point, along their angle
  int stack = 1;          // copies of every way, each `stackSpeed` faster than the one before
  double stackSpeed = 0;
};

// A batch uniform of a bullet program, set when the bullets are fired: the uniform's index in the program's declarations and
// its lanes (a vec2 has two, a style holds its id)
struct FireUniform {
  int index = 0;
  int lanes = 1;
  Array<double, 3> values{};
};

struct FireSpec {
  static constexpr int VERSION = 2;
  static constexpr int HEADER = 11;     // version, shot data id, delay, owner, shape (7)
  static constexpr int PROGRAM = 3;     // version 2: program, group, length of the uniforms that follow
  static constexpr int MOTION = 18;     // kind, frame, aim, five values of (mode, a, b)
  static constexpr int MAX_CHANGES = 16;

  int shotDataId = 0;
  int delay = 0;
  int ownerType = 1; // StgShotObject::OWNER_ENEMY
  FireShape shape;
  FireMotion start;
  Vec<FireMotion> changes;
  int program = -1; // a bullet program (ProgramLibrary id), or -1
  int group = 0;    // its group: 0 = a new group for this fire
  Vec<FireUniform> uniforms;

  // [0] version, [1] shot data id, [2] delay, [3] owner (0 player, 1 enemy),
  // [4] shape kind, [5] ways, [6] arc, [7] angle, [8] radius, [9] stack, [10] stack speed,
  // version 2 only: [11] program (-1 none), [12] group (0 a new one), [13] L, then L doubles of uniforms, each
  // (index, lanes, value...),
  // then the start motion and each change, MOTION doubles each: kind, frame, aim, then (mode, a, b) for speed, angle,
  // acceleration, max speed and angular velocity. False (with the reason in `error`) for anything malformed.
  static bool parse(const double *data, int32_t count, FireSpec &out, String *error = nullptr);
  // The program section alone ([11] onwards above: program, group, L, then the uniforms); `used` is how many doubles it took
  static bool parseProgram(const double *data, int32_t count, int &program, int &group, Vec<FireUniform> &uniforms, int &used,
                           String *error = nullptr);
  // A motion alone (the part after the header): the start, then each change. Same rules as in parse.
  static bool parseMotion(const double *data, int32_t count, FireMotion &start, Vec<FireMotion> &changes,
                          String *error = nullptr);

  // How many shots one fire makes
  int bulletCount() const { return shape.ways * shape.stack; }
};

// Fires `spec` from (x, y): returns how many shots were made (fewer when the shot cap is reached); their handles go to `idsOut`
// (up to `capacity`, which may be 0).
int32_t fire(StgStageController &stage, const FireSpec &spec, float x, float y, int32_t *idsOut, int32_t capacity);

// Gives `object` a motion from now on, in place of how it moved and of the changes it still had coming: the start applies at
// once (aimed from where the object is), each change `frame` frames from now. Random numbers are drawn as for one bullet.
void move(StgStageController &stage, StgMoveObject &object, const FireMotion &start, const Vec<FireMotion> &changes);

// The same as CreateShotA1 / CreateShotA2: -1 if the shot cap is reached.
int32_t createShotA1(StgStageController &stage, float x, float y, float speed, float angle, int32_t shotDataId, int32_t delay,
                     int32_t ownerType);
// The same as CreateLooseLaserA1 / CreateStraightLaserA1: -1 if the shot cap is reached.
int32_t createLooseLaserA1(StgStageController &stage, float x, float y, float speed, float angle, int32_t length, int32_t width,
                           int32_t shotDataId, int32_t delay, int32_t ownerType);
int32_t createStraightLaserA1(StgStageController &stage, float x, float y, float angle, int32_t length, int32_t width,
                              int32_t deleteFrame, int32_t shotDataId, int32_t delay, int32_t ownerType);
int32_t createShotA2(StgStageController &stage, float x, float y, float speed, float angle, float acceleration, float maxSpeed,
                     float angularVelocity, int32_t shotDataId, int32_t delay, int32_t ownerType);

// Emitters: each fires its spec from an object's position every `every` frames, `times` times (0 = until stopped), until the
// object is deleted. They run at the start of the stage's frame, right after the scripts: where a script task firing from the same
// object would have, with the object where the script saw it.
class EmitterList {
public:
  // An id (> 0) for Stop / IsActive. The first fire is in this frame's step (a script that creates one fires in the same frame).
  int32_t create(FireSpec spec, int32_t sourceHandle, int32_t every, int32_t times);
  void stop(int32_t id);
  // False once it fired its last, was stopped, or its object is gone
  bool isActive(StgStageController &stage, int32_t id) const;
  size_t count() const { return mEmitters.size(); }
  void clear() { mEmitters.clear(); }

  void work(StgStageController &stage);

private:
  struct Emitter {
    int32_t id;
    FireSpec spec;
    int32_t source;
    int32_t every;
    int32_t remaining; // < 0: no limit
    int32_t countdown;
    bool active;
  };

  Vec<Emitter> mEmitters;
  int32_t mNextId = 1;
};

} // namespace danmakufu::stg
