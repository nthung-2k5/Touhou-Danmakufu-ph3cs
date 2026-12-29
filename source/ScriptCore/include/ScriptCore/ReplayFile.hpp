#pragma once

#include <map>

namespace danmakufu {
// What a stage can hand on to the next one: the numbers of the stage and of its player. The defaults are what a stage starts with
// when nothing is carried over.
struct StageState {
  i64 score{0};
  i64 graze{0};
  i64 point{0};
  double life{2};
  double spell{3};
  double power{1};
  i32 deathbombFrames{15}; // the deathbomb window, which may shrink with every bomb used in it
  // Where the player is, in playfield coordinates. Without one, the player starts where its script puts it.
  Option<double> x;
  Option<double> y;

  bool operator==(const StageState &) const = default;
};

// What it takes to replay one stage: the random seed it started with and the keys (arrows, shot, bomb, slow move, user 1/2)
// held on every one of its frames. A stage is deterministic given those two, so playing them back reproduces it exactly.
struct StageReplay {
  u32 seed{0};
  Vec<u32> keys; // one packed word per frame: 2 bits of key state per replay key
  i64 score{0};  // the score at the end of the stage
  bool playing{false}; // set by the stage while it plays this back
  // The stage was continued after the player went out (StageRunner::continueStage): what happened after that is not in the keys, so
  // a replay holding it cannot be saved. Not part of the file.
  bool continued{false};

  // Common data areas the stage saved into the replay (SaveCommonDataAreaToReplayFile), by area name: what the script gave, kept as
  // it came (the engine never looks inside).
  std::map<String, String> commonData;

  // The bullet programs the stage ran, as the engine records them (opaque here): checked before the stage plays back, since a
  // changed program would make it drift. Nothing for a replay older than programs.
  Option<String> programs;

  // What the stage started with, when it was carried over from another (StageState): played back with the same, whatever the package
  // carries then. Nothing for a stage that started afresh, and for a replay older than this.
  Option<StageState> start;

  // The common data areas the package named for the stage (carryAreas), by name, as they were when it started: put back before it plays
  // back. Apart from `commonData`, which the stage's own scripts fill and read.
  std::map<String, String> startAreas;

  // The score made in this stage alone: `score` goes on from the score carried in.
  [[nodiscard]] i64 earnedScore() const { return score - (start ? start->score : 0); }

  [[nodiscard]] usize frames() const { return keys.size(); }
  [[nodiscard]] bool isRecorded() const { return !keys.empty(); }
};

// One saved replay: who played, what the result was, and the recording of each stage played.
//
// The file is this engine's own: magic "DNHR", a version, the three strings, the date as .NET ticks, the total score, then per
// stage the seed, score, frame count and the key words deflated (version 2 goes on with the stage's common data areas) and, in
// version 2, the user data of the file after the stages, then each stage's bullet program record (i32 length, -1 for none, and
// the text; a version 2 file written before programs ends before them). Version 3 ends with what each stage started with (a bool, and
// if true score, graze and point as i64, life, spell and power as f64, the deathbomb frames as i32, then x and y, each a bool and if true an f64), followed by its starting areas, written like
// the common data areas. Strings and numbers are in .NET BinaryWriter's format. Files of versions 1
// and 2 (without those) still read.
struct ReplayFile {
  // Sanity limits for what a file may claim (a package has a handful of stages; 2^24 frames is 77 hours at 60 fps).
  static constexpr i32 MAX_STAGES = 256;
  static constexpr i32 MAX_FRAMES_PER_STAGE = 1 << 24;
  // ... and for the data scripts keep in it: areas per stage, and bytes in any one blob.
  static constexpr i32 MAX_AREAS_PER_STAGE = 256;
  static constexpr i32 MAX_BLOB_BYTES = 1 << 24;

  String userName;
  String playerName;
  String comment;
  i64 dateTicks{0}; // .NET DateTime ticks: 100 ns units since 0001-01-01 (local time when saved by the game)
  i64 totalScore{0};
  Vec<StageReplay> stages; // in the order they were played

  // What a script kept with the replay besides the stages (SetReplayUserData): an area of common data, as the script gave it.
  String userData;

  int index{0};  // the slot (1-99) this was loaded from, 0 when it has not been saved
  String path;

  // False when a stage of it was continued (StageReplay::continued): its keys stop at the game over, so it would not play back.
  [[nodiscard]] bool canSave() const {
    return ranges::none_of(stages, [](const StageReplay &stage) { return stage.continued; });
  }

  // Now, as .NET ticks in local time.
  [[nodiscard]] static i64 nowTicks();

  // A date as the replay lists show it: "2026/11/08 15:07".
  [[nodiscard]] static String formatTicks(i64 ticks);

  // Writes the file (creating its folder). False, with the reason logged, if that failed.
  [[nodiscard]] bool save(const path_t &file) const;

  // Reads a replay, or nothing if the file is missing or not a replay (damaged, truncated, from a newer version ...).
  [[nodiscard]] static Option<ReplayFile> load(const path_t &file);

  // The same in memory, for tests and tools.
  [[nodiscard]] Vec<byte> serialize() const;
  [[nodiscard]] static Option<ReplayFile> parse(ReadOnlySpan<byte> data);
};

// The replay slots of one script (a package): replay/<name>_replay01.rpy ... _replay99.rpy next to the executable, like the
// original's. Paths are relative to the working directory, which the engine keeps at the executable's folder.
class ReplayStore {
public:
  static constexpr int FIRST_INDEX = 1;
  static constexpr int LAST_INDEX = 99;
  static constexpr Str DIRECTORY = "replay/";

  explicit ReplayStore(String name) : mName{MOVE(name)} {}

  [[nodiscard]] String pathOf(int index) const;

  // The replay in slot `index`, or nothing if it is empty.
  [[nodiscard]] Option<ReplayFile> load(int index) const;

  // Every slot that holds a replay.
  [[nodiscard]] Vec<ReplayFile> loadAll() const;

  // Saves `file` into slot `index` (and records the slot in it).
  [[nodiscard]] bool save(ReplayFile &file, int index) const;

private:
  String mName;
};
} // namespace danmakufu
