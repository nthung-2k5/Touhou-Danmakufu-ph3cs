#pragma once

namespace danmakufu {
// How a stage ended. The names are what the trace report prints.
enum class StageResult : u8 {
  Running,    // still going
  Cleared,    // the stage script finished (or closed the stage) with the player still alive
  PlayerDown, // the player ran out of lives
  BrokenOff,  // ended from outside (the frame limit of a test run, an unloaded script)
};

[[nodiscard]] const char *stageResultName(StageResult result);

//****************************************************************************
// StageTrace
//	Records what a stage did, frame by frame, so a replay can be played back headless and compared with a known-good report
//	(the engine's regression test: see tests/replays). A stage is deterministic given its seed and keys, so any change in
//	behaviour - a collision, a bullet pattern, the random sequence - changes the rolling hash.
//
//	Everything here decides the bytes of that report, so it follows the managed StageTrace exactly: FNV-1a 64 over the eight
//	little-endian bytes of [frame, score, graze, shots, px, py, life] each frame, positions rounded to 1/16 px and life to
//	1/100 (both half-to-even), one sample line every 60 frames, and the same JSON layout.
//****************************************************************************
class StageTrace {
public:
  // One sample every this many frames goes into the report, to show where two runs start to differ.
  static constexpr int SAMPLE_INTERVAL = 60;

  // Positions are rounded to 1/16 px: far finer than anything visible, coarse enough to ignore float noise.
  static constexpr f32 POSITION_SCALE = 16.0F;

  // What the stage looked like at the end of one frame.
  struct Frame {
    i32 frame{0};
    i64 score{0};
    i64 graze{0};
    i32 shots{0};
    bool hasPlayer{false};
    f32 playerX{0}; // the player's own coordinates; ignored without a player
    f32 playerY{0};
    f64 playerLife{0};
  };

  // The report is written to `reportPath` by complete(); a `maxFrames` above 0 ends the stage from outside after that many.
  StageTrace(path_t reportPath, const int maxFrames) : mReportPath{MOVE(reportPath)}, mMaxFrames{maxFrames} {}

  // True once the frame limit has been reached; the stage is then ended from outside.
  [[nodiscard]] bool frameLimitReached() const { return mMaxFrames > 0 && mFrames >= mMaxFrames; }

  // Called once per stage frame, after the framework and the script have run.
  void sample(const Frame &frame);

  // The report text for a stage that ended with `result`, `score` and `graze`.
  [[nodiscard]] String report(StageResult result, i64 score, i64 graze) const;

  // Writes the report. False, with the reason logged, if it could not be written.
  [[nodiscard]] bool complete(StageResult result, i64 score, i64 graze) const;

  [[nodiscard]] u64 hash() const { return mHash; }
  [[nodiscard]] i32 frames() const { return mFrames; }
  [[nodiscard]] i32 peakShots() const { return mPeakShots; }

private:
  void mix(i64 value);

  path_t mReportPath;
  int mMaxFrames;
  Vec<String> mSamples;
  u64 mHash{14695981039346656037ULL}; // the FNV offset basis
  i32 mPeakShots{0};
  i32 mFrames{0};
};
} // namespace danmakufu
