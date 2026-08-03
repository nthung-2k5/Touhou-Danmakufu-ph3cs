#pragma once

#include "System.hpp"
#include <Windowing/ImGuiWindow.hpp>
#include <utility>

#include <quill/sinks/Sink.h>

namespace danmakufu {
class LogPanel;

class ImGuiLogWindow final : public BaseImGuiWindow {
  Mutex mMutex;

protected:
  void setImGuiStyle(float scale) override;
  void processGui() override;

public:
  ImGuiLogWindow(const SDL::WindowRef window, const SDL::GPUDeviceRef gpuDevice) : BaseImGuiWindow{window, gpuDevice} {}

  ~ImGuiLogWindow() override;

  bool initialize();

  class EventLogPanel;
  class InfoPanel;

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

  bool addPanel(const Rc<LogPanel> &panel);

  template <class T>
    requires std::is_base_of_v<LogPanel, T>
  Rc<T> getPanel(const String &name);

  Rc<EventLogPanel> logPanel() { return mEventLogPanel; }

  Rc<InfoPanel> infoPanel() { return mInfoPanel; }

public:
  bool loop() override;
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
  void write_log(const quill::MacroMetadata *log_metadata, uint64_t log_timestamp, Str thread_id, Str thread_name,
                 const String &process_id, Str logger_name, quill::LogLevel log_level, Str log_level_description,
                 Str log_level_short_code, const Vec<Pair<String, String>> *named_args, Str log_message,
                 Str log_statement) override;

  void flush_sink() override { /* No need to flush */ }
};

class ImGuiLogWindow::InfoPanel : public LogPanel {
  const CpuInformation &mCpuInfo{System::getCpuInfo()};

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
