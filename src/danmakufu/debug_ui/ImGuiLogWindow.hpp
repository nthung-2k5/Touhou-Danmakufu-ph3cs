#pragma once

#include "danmakufu/core/Sync.hpp"
#include "danmakufu/core/Time.hpp"

#include "danmakufu/utility/System.hpp"
#include "danmakufu/windowing/ImGuiWindow.hpp"
#include <utility>

#include <quill/sinks/Sink.h>

namespace danmakufu {
class LogPanel;

//****************************************************************************
// ImGuiLogWindow
//	The executor's secondary debug window: its own SDL window + GL context (separate from the
//	game window's), hosting tabbed LogPanels - the quill-fed event log, an info table, and
//	whatever panels the application registers (system info, asset managers, ...).
//
//	Frame contract (Application drives it): loop() once per game frame after the main window's
//	frame - it throttles itself, renders only while visible, and always leaves the previously
//	current GL context current again. Closing the window hides it instead of quitting the app.
//****************************************************************************
class ImGuiLogWindow final : public BaseWindow, public BaseImGuiWindow {
  Mutex mMutex;

protected:
  using BaseImGuiWindow::glContext;
  using BaseImGuiWindow::window;

  void setImGuiStyle(float scale) override;
  void processGui() override;

public:
  explicit ImGuiLogWindow(const WindowConfiguration &config)
      : BaseWindow{config}, BaseImGuiWindow{BaseWindow::window(), BaseWindow::glContext()} {}

  ~ImGuiLogWindow() override;

  class EventLogPanel;
  class InfoPanel;

  // Creates the quill sink that feeds the event-log tab. Must be called BEFORE Log::initialize()
  // so its sink list can include it (quill loggers fix their sinks at creation) - messages
  // logged before the window exists are buffered in the panel and shown once it does.
  static Rc<EventLogPanel> createEventLogSink();

  // Sets up ImGui on this window's GL context and adds the built-in tabs. `eventLog` is the sink
  // from createEventLogSink().
  bool initialize(const Rc<EventLogPanel> &eventLog);

  // Registers an extra tab (system info, asset managers, ...). Thread-safe.
  bool addPanel(const Rc<LogPanel> &panel);

  Rc<InfoPanel> infoPanel() { return mInfoPanel; }

private:
  bool mEnabled{false};

  bool mTabInitialized{false};
  String initialPanel;

  LinkedList<Rc<LogPanel>> mPanels;
  Rc<LogPanel> mCurrentPanel;

  Rc<EventLogPanel> mEventLogPanel;
  Rc<InfoPanel> mInfoPanel;

  void loadState();
  void saveState() const;

  template <class T>
    requires std::is_base_of_v<LogPanel, T>
  Rc<T> getPanel(const String &name);

  Rc<EventLogPanel> logPanel() { return mEventLogPanel; }

public:
  bool loop() override;
  bool onEvent(const SDL::Event &event) override;

private:
  stdch::steady_clock::time_point mLastRender{};
};

class LogPanel {
  String mName;
  String mDisplayName;
  bool mActive{false};

protected:
  LogPanel(String name, String displayName) : mName{MOVE(name)}, mDisplayName{MOVE(displayName)} {}

  explicit LogPanel(const String &mName) : mName{mName}, mDisplayName{mName} {}

public:
  virtual ~LogPanel() = default;

  virtual void update() = 0;
  virtual void processGui() = 0;

  bool isActive() const { return mActive; }

  void isActive(const bool b) { mActive = b; }

  const String &name() const { return mName; }

  const String &displayName() const { return mDisplayName; }

  void displayName(const String &name) { mDisplayName = name; }
};

template <class T>
  requires std::is_base_of_v<LogPanel, T>
Rc<T> ImGuiLogWindow::getPanel(const String &name) {
  for (const auto &panel : mPanels) {
    if (panel->name() == name) return std::static_pointer_cast<T>(panel);
  }
  return nullptr;
}

class ImGuiLogWindow::EventLogPanel : public LogPanel, public quill::Sink {
  struct LogEntry {
    const quill::LogLevel level;
    const String text;
  };

  Mutex mMutex;

  LinkedList<LogEntry> mEvents;
  Vec<LogEntry> mEventsCopy;
  AtomicBool mLogDirty;

  String mFilter;

  stdch::high_resolution_clock::time_point mStartTime;

public:
  EventLogPanel();
  ~EventLogPanel() override;

  void update() override;
  void processGui() override;

  void clearEvents();
  void copyEventsToClipboard() const;

protected:
  void write_log(
    const quill::MacroMetadata *log_metadata, uint64_t log_timestamp, Str thread_id, Str thread_name,
    const String &process_id, Str logger_name, quill::LogLevel log_level, Str log_level_description,
    Str log_level_short_code, const Vec<Pair<String, String>> *named_args, Str log_message, Str log_statement
  ) override;

  void flush_sink() override { /* No need to flush */ }
};

class ImGuiLogWindow::InfoPanel : public LogPanel {
  double mAvailableRAM{}, mMaximumRAM{};
  float mCpuUsageRate{};

  BTreeMap<int, Pair<String, String>> mInfoLines;

public:
  explicit InfoPanel();

  void processGui() override;

  void info(int row, const String &label, const String &text);

  void update() override;
};
} // namespace danmakufu
