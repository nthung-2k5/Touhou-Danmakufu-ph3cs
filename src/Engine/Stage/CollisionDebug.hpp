#pragma once

namespace danmakufu::stage {
//*******************************************************************
// Collision debugging: what can be switched on from the command line, and the timings --collision-stats records.
//	--show-hitboxes            every stage starts with the hitbox display on (a script can still turn it on or off)
//	--collision-stats <file>   time collision each frame and write a summary (JSON) when the stage closes
//*******************************************************************
namespace CollisionDebug {
struct Options {
  bool showHitboxes = false;
  String statsPath; // empty: nothing is timed
};

Options &options();
void parseOptions(const Vec<String> &args);

// One logic frame. Times are in microseconds.
struct Frame {
  float registerUs = 0; // enemies and shots update their hit areas and enter the intersection manager's lists
  float pairUs = 0;     // every pair of each list has its bounding boxes compared
  float hitUs = 0;      // the pairs left over have their shapes tested, and the hits are answered
  float clearUs = 0;    // the lists are emptied
  float stageUs = 0;    // the whole of StageController::Work (the three above included; scripts and drawing are not)
  float frameUs = 0;    // from the start of the previous frame's Work to this one's: scripts, stage and drawing
  float shots = 0;
  float targets = 0;    // list entries (a target in two lists counts twice)
  float candidates = 0; // pairs whose bounding boxes overlap
  float hits = 0;       // pairs that really touch
};

class Recorder {
  Vec<Frame> frames_;

public:
  void add(const Frame &frame) { frames_.push_back(frame); }

  // Mean, median, 95th percentile and maximum of every column, leaving out the first `warmUp` frames
  void write(const String &path, size_t warmUp = 60) const;
};
} // namespace CollisionDebug
} // namespace danmakufu::stage
