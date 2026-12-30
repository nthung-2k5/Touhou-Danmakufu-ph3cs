#pragma once

// Bullet programs on the stage (docs: "Bullet program language - specification"). The library (src/danmakufu/bullet) compiles
// and runs programs over columns of bullet state; this is the engine's side of it:
//
//  - ProgramBinding: what a programmed shot carries (its program, batch, group, AGE, SEED and state)
//  - ProgramRunner: the programs step of the stage frame, and the graze, leave and spawn-buffer steps after collision. Each
//    step gathers the built-ins a program touches from its shots into columns, runs the hook, and writes back what changed.
//
// Programmed shots still move by the engine's own angle pattern (the movement step): a program reads and writes its speed,
// angle, acceleration, max speed and turn. Only values a hook changed are written back, so a shot no program touches moves
// exactly as it would have without one.

#include "danmakufu/bullet/Library.hpp"
#include "danmakufu/bullet/Vm.hpp"

#include <cstdint>
#include <map>
#include <set>
#include <functional>

namespace danmakufu::stage {
class StageController;
class ShotObject;

struct FireUniform;

struct ProgramBinding {
  uint64_t serial = 0;  // tells this binding from a later one on a reused object id
  int32_t program = -1; // ProgramLibrary id
  int32_t batch = 0;    // row of the program's batch-uniform table
  int32_t group = 0;
  int32_t age = 0;
  uint32_t seed = 0;
  int32_t index = 0;
  int32_t count = 1;
  float originX = 0;
  float originY = 0;
  bool spawned = false;   // spawn() ran
  bool hasLeave = false;  // the program has a leave() hook
  bool grazed = false;    // grazed this frame: graze() runs after collision
  bool leaving = false;   // left the auto-delete area this frame: leave() runs after collision
  bool outside = false;   // outside the area after a leave() that kept it alive (leave() runs once per exit)
  bool cartesian = false; // last moved by VELOCITY: ACCEL and TURN are kept here, not applied
  bool controlled = false; // a script took control (takeControl): the program is paused, AGE and state kept, until release
  float accel = 0;
  float turn = 0;
  // Lasers (laser programs): which kind, and what the engine has no place for
  enum class Laser : uint8_t { None, Straight, Loose } laser = Laser::None;
  float length = 0;         // LENGTH with its fraction (the engine keeps whole pixels)
  float grow = 0;           // straight lasers: GROW, added to LENGTH each frame
  bool warningHeld = false; // straight lasers: WARNING written true, so the warning line stays until it is written false
  uint16_t emitted = 0;      // bullets emitted in frame emittedFrame (the emit limit is per frame)
  uint32_t emittedFrame = 0;
  Array<uint32_t, bullet::maxStateSlots> state{};
};

// The program library of the scripts, and the names programs give shot styles (scripts register them: @std/bullets/program registers
// every DS name). Lives as long as the scripting world, across stages.
class ProgramCatalog {
public:
  ProgramCatalog();

  // Shows the player a problem with a replay's programs (also in the log); set by the owner
  std::function<void(const String &)> onProblem;

  bullet::ProgramLibrary &library() { return mLibrary; }

  void defineStyle(const String &name, int32_t id) { mStyles[name] = id; }

  Option<int32_t> style(const String &name) const;

  // The errors of the last failed load, one per line
  const String &lastErrors() const { return mLastErrors; }

  // Loads a program file, or compiles source text: the id, or -1 with the errors in lastErrors() and the log
  int32_t load(const String &path);
  int32_t source(const String &text);

  // The built-in program of the Motion presets (Motion.linear, Motion.accel): no hooks, so the engine's movement does it all;
  // their later changes stay the engine's own patterns, which keeps them exact. Every bullet fired without a program runs it.
  int32_t motionPreset();
  static constexpr const char *motionPresetSource =
    "bullet_type motion;\n"
    "// built-in: the Motion presets. SPEED, ANGLE, ACCEL, MAX_SPEED and TURN come from the motion at fire time;\n"
    "// the engine's movement step does the rest, so the program has no hooks.\n";

  // --- Replays: a recording keeps, per stage, which programs its bullets ran (each as "<hash> <path>", one a line: the record);
  // playing it back is refused when a program file no longer compiles to the same code, since the replay would drift. ---

  // From Stg_Replay_Start: 1 starts recording (the record starts empty), 2 starts playing back, 0 stops either
  void replayStart(int32_t mode);
  // The record of the programs used since recording started
  String replayRecord() const;
  // Checks a stage's record against the program files as they are now. Empty if the replay may play; else why not (also logged and
  // shown). With --replay-ignore-program-hash a mismatch is only a warning that the replay may drift. With `expect`, the playback
  // that follows also checks the programs bound as it goes (inline ones cannot be checked before the script runs). No record (a
  // replay older than programs) checks nothing.
  String checkReplay(const Option<String> &record, const String &stage, bool expect);
  // A bullet was bound to program `id`
  void noteBound(int32_t id);

  // A fire gave program `id` a motion with later changes (:after), which the program replaces: warned once per program
  void warnDroppedChanges(int32_t id);

  // Reads --replay-ignore-program-hash
  static void parseOptions(const Vec<String> &args);
  static bool ignoreReplayHash();

private:
  int32_t finish(Option<int> id, const Vec<bullet::Diagnostic> &errors, const String &what);
  String recordLine(int32_t id) const;

  int32_t mMotionPreset = -1;
  int32_t mReplayMode = 0;
  std::set<String> mUsed;           // recording: the record's lines
  Option<std::set<String>> mExpect; // playing back: the recorded lines, when the replay has a record
  std::set<String> mDriftReported;
  std::set<int32_t> mWarnedChanges;

  bullet::ProgramLibrary mLibrary;
  std::map<String, int32_t> mStyles;
  String mLastErrors;
};

class ProgramRunner {
public:
  ProgramRunner();
  ~ProgramRunner();

  // Gives `shots` (one batch, fired from (x, y)) the program `program`, its batch uniforms and a group (0: a new one, when the
  // program has group uniforms). Their motion's later changes are dropped (the program's to make), except for the Motion preset.
  // A bullet draws its SEED from the stage's generator only if the program reads it. Returns false (and binds nothing) if the
  // program cannot run here, with the reason in the log.
  bool bind(StageController &stage, int32_t program, int32_t group, const Vec<FireUniform> &uniforms,
            const Vec<ShotObject *> &shots, float x, float y);

  // The programs step: spawn() and update() of every program, before the shots move
  void runPrograms(StageController &stage);
  // After collision: graze() and leave(), then the bullets emitted this frame become shots
  void afterCollision(StageController &stage);

  // Groups: handles scripts keep to steer the group uniforms of every bullet in them
  int32_t createGroup();
  void setGroupValue(int32_t group, const String &name, const Vec<double> &values);
  // The lanes of the last value set (0 if none), into `out`
  int32_t getGroupValue(int32_t group, const String &name, double *out) const;
  // Deletes every bullet of the group (with the delete effect, or at once); returns how many
  int32_t deleteGroup(StageController &stage, int32_t group, bool effect);
  int32_t groupCount(StageController &stage, int32_t group);

  // Counters for the debug overlay and the tests
  struct Stats {
    uint64_t droppedEmits = 0;
    uint64_t invalidPositions = 0;
    uint64_t unknownStyles = 0;
    size_t bullets = 0; // running ones (not waiting out a delay or fading), as of the last programs step
  };

  const Stats &stats() const { return mStats; }

private:
  struct Program;
  struct Group {
    std::map<String, Vec<double>> values;
    uint64_t version = 1;
  };

  Program &programSlot(int32_t id);
  // bind(); for the children of an emit, `emit` gives their seeds and uniforms (no draw from the stage's generator)
  bool bindShots(StageController &stage, int32_t program, int32_t group, const Vec<FireUniform> &uniforms,
                 const bullet::EmitRequest *emit, const Vec<ShotObject *> &shots, float x, float y);
  int32_t newGroup();
  void runHook(StageController &stage, Program &program, bullet::Hook hook, Vec<ShotObject *> &shots);
  void spawnEmits(StageController &stage);

  Vec<Box<Program>> mPrograms; // in the order they were first used: the order programs run and emit in
  std::map<int32_t, size_t> mProgramIndex;
  std::map<int32_t, Group> mGroups;
  int32_t mNextGroup = 1;
  bullet::Vm mVm;
  struct PendingEmit {
    int32_t program; // the emitting program's library id
    int32_t group;
    int32_t owner;
    bullet::EmitRequest request;
  };
  Vec<PendingEmit> mEmits;
  Stats mStats;
};

// The scripts' catalog, engine().scriptWorld().programs(); defined there, as the stage does not know who runs the scripts
ProgramCatalog &programCatalog();
} // namespace danmakufu::stage
