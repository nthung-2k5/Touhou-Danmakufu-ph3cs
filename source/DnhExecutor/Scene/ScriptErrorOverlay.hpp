#pragma once

#include <deque>
#include <mutex>

#include "Graphics/RenderObject.hpp"
#include "Label.hpp"

//****************************************************************************
// ScriptErrorOverlay
//	Script errors on the screen. A script that fails otherwise just stops doing something, and the log that says why is a
//	console window nobody has open (it only goes to a file with writeLogToFile). The panel belongs to the engine, not to a
//	stage: it stays up when the stage is torn down or a script did not even start.
//
//	An error is a short text (what failed, why, where). The same text again counts up instead of adding a line, so an
//	error thrown every frame stays one entry. Each entry goes away a while after it was last reported.
//****************************************************************************
namespace danmakufu {
class ScriptErrorOverlay {
  static constexpr int FRAMES_SHOWN = 60 * 15;
  static constexpr size_t MAX_ENTRIES = 3;       // the newest
  static constexpr size_t MAX_ENTRY_BYTES = 500; // a message can be as long as it likes; the log has all of it
  static constexpr int REBUILD_INTERVAL = 15;    // counting up does not rebuild the glyphs every frame

  struct Entry {
    String text;
    int count{1};
    int framesLeft{FRAMES_SHOWN};
  };

  std::mutex mMutex; // errors can be reported from any thread
  std::deque<Entry> mEntries;
  bool mListChanged{false};  // an entry came or went: show it at once
  bool mCountChanged{false}; // only a number: at the next interval
  int mFramesSinceRebuild{0};

  Vec<Box<Label>> mLines; // one label a line: the text renderer drops newlines
  Box<Sprite2D> mBackdrop;

  ScriptErrorOverlay() = default;

public:
  static ScriptErrorOverlay &instance();

  void report(const String &text);

  // Once a frame, from the render thread: ages the entries and queues the panel above everything else
  void update();

  // Forgets everything and releases the graphics objects (before the renderer goes)
  void shutdown();
};
} // namespace danmakufu
