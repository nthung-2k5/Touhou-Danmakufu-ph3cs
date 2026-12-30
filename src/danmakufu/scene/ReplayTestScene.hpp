#pragma once

#include "danmakufu/scene/Scene.hpp"

namespace danmakufu {
// What the command line asks of a headless replay run (see ReplayTestScene).
struct ReplayTestOptions {
  String script;  // script file, relative to the executable's folder or absolute
  String type;    // which script inside it (unused by Luau)
  String player;     // player script file, relative to the executable (empty = the default player)
  String playerType; // which script inside the player file
  String replay;  // .rpy to play back
  String report;  // where the trace report is written
  int maxFrames{0}; // 0 = until the stage ends on its own
  // --invincible: the player cannot be hit (topped up every frame), so a run plays on past where the keys would lose it all
  bool invincible{false};
};

// Reads `--replay-test <rpy> --script <file> [--type <class>] [--player <file> --player-type <class>] [--report <json>]
// [--max-frames <n>] [--invincible]`. Returns nothing when
// --replay-test is absent, or when a required option is missing or malformed (reported on stderr).
[[nodiscard]] Option<ReplayTestOptions> parseReplayTestOptions(const Vec<String> &args);

//****************************************************************************
// ReplayTestScene
//	The engine's regression test: plays one stage back from a replay file with no menus in between, ticks the scripts
//	and the STG harness exactly as StageScene does, then quits. The stage runner (StageTrace) writes the report that
//	tests/replays compares with a known-good one.
//****************************************************************************
class ReplayTestScene final : public Scene {
  ReplayTestOptions mOptions;
  int32_t mHandle{0};
  bool mDone{false};

  void finish();
  void keepPlayerInvincible();

public:
  explicit ReplayTestScene(ReplayTestOptions options);
  ~ReplayTestScene() override;

  void update() override;
};
} // namespace danmakufu
