#pragma once

#include "Core/Std.hpp"

#include <cstdint>

class StgStageController;

// Sprite animation as an asset: a texture, named frames of it, clips (frames played in turn), and rules that pick the clip from the
// object's movement and from values the script sets. A script attaches the asset to an object once and from then on only sets
// values (boss.anim.concentrate = true); the stage picks and shows the frame every frame, after everything has moved. It only
// changes what is drawn, never the game.
//
// The file (text, '#' starts a comment):
//
//   texture ExRumia.png                    # relative to this file
//   frame stand   64 1 127 64              # left top right bottom, in texture pixels
//   frame left    128 1 191 64
//   clip  stand   stand                    # a clip: its frames in order
//   clip  spin    a b c rate 6             # each frame shown 6 frames (default 1); loops unless `once`
//   when speed == 0 and calm -> stand      # rules, tried in order: the first that holds picks the clip
//   when vx < 0 -> left
//
// A condition is `name <op> number` (op: == != < > <= >=), `name` (not 0) or `not name` (0). Values not set are 0. Built in, from the
// object's movement: speed, angle, vx, vy; and from the keys, 1 while pushed or held: key.left, key.right, key.up, key.down, key.shot,
// key.bomb, key.focus. When no rule holds the clip stays as it is; before any has held, it is the first clip.
// A clip that changes starts again from its first frame. The sprite is centred on its frame (as SetDestCenter).
namespace danmakufu::stg {

struct AnimationAsset {
  struct Frame {
    String name;
    int left = 0, top = 0, right = 0, bottom = 0;
  };
  struct Clip {
    String name;
    Vec<int> frames; // indexes into `frames`
    int rate = 1;    // game frames each is shown
    bool loop = true;
  };
  struct Condition {
    enum Op : u8 { Eq, Ne, Lt, Gt, Le, Ge };
    String name;
    Op op = Ne;
    double value = 0;

    bool holds(double actual) const;
  };
  struct Rule {
    Vec<Condition> conditions; // all of them
    int clip = 0;
  };

  String texture; // as written in the file
  Vec<Frame> frames;
  Vec<Clip> clips;
  Vec<Rule> rules;

  // Parses the file's text; false (and why, with the line) if it is malformed.
  static bool parse(const String &text, AnimationAsset &out, String *error);

  int findClip(const String &name) const;
};

// The animated objects of a stage.
class AnimatorList {
public:
  // Animates object `handle` with the asset at `path` (its texture set at once); replaces an earlier one. False if the file cannot be
  // read or is malformed (logged).
  bool attach(StgStageController &stage, int32_t handle, const String &path);
  void detach(int32_t handle);
  // Sets one of the values the rules read.
  void set(int32_t handle, const String &name, double value);
  // The clip it shows now ("" if not animated).
  String clip(int32_t handle) const;
  void clear() { mAnimators.clear(); }
  // Once a frame, after everything has moved: picks every object's clip and frame and shows it. Forgets deleted objects.
  void work(StgStageController &stage);

private:
  struct Animator {
    int32_t handle = 0;
    Rc<const AnimationAsset> asset;
    Vec<std::pair<String, double>> values;
    int clip = -1;
    int time = 0;  // game frames into the clip
    int shown = -1; // the frame shown now
  };

  Vec<Animator> mAnimators;
  HashMap<String, Rc<const AnimationAsset>> mAssets;

  Animator *find(int32_t handle);
};

} // namespace danmakufu::stg
