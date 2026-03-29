#pragma once

#include "System.hpp"
#include "Utility.hpp"
#include <Windowing/ImGuiWindow.hpp>

#include <quill/sinks/Sink.h>

namespace danmakufu {
class ILoggerPanel;

class ImGuiLogWindow final : public BaseImGuiWindow {
  LinkedList<Rc<ILoggerPanel>> mLoggers;

protected:
  void setImGuiStyle(float scale) override;
  Mutex mMutex;

public:
  ImGuiLogWindow();
  ~ImGuiLogWindow() override;

  bool initialize(SDL_Window *window, SDL_GLContext glContext);

  void processGui() override;

  class EventLogPanel;
  class InfoPanel;

private:
  bool mEnabled;

  bool mTabInitialized;
  String initialPanel;

  LinkedList<Rc<ILoggerPanel>> mPanels;
  Rc<ILoggerPanel> mCurrentPanel;

  Rc<EventLogPanel> mEventLogPanel;
  Rc<InfoPanel> mInfoPanel;

  void LoadState();
  void SaveState();

  bool addPanel(const Rc<ILoggerPanel> &panel, const String &name);

  template <class T>
    requires std::is_base_of_v<ILoggerPanel, T>
  Rc<T> getPanel(const String &name);

  Rc<EventLogPanel> GetLogPanel() { return mEventLogPanel; }

  Rc<InfoPanel> GetInfoPanel() { return mInfoPanel; }
};

class ILoggerPanel {
protected:
  String mName;
  String mDisplayName;
  bool mActive;

public:
  ILoggerPanel() = default;
  virtual ~ILoggerPanel() = default;

  virtual void initialize(const String &name) {
    mName = name;
    mActive = false;
  }

  virtual void update() = 0;
  virtual void processGui() = 0;

  bool isActive() const { return mActive; }

  void setActive(const bool b) { mActive = b; }

  const String &getName() const { return mName; }

  const String &getDisplayName() const { return mDisplayName; }

  void setDisplayName(const String &name) { mDisplayName = name; }
};

template <class T>
  requires std::is_base_of_v<ILoggerPanel, T>
Rc<T> ImGuiLogWindow::getPanel(const String &name) {
  for (const auto &panel : mPanels) {
    if (panel->getName() == name) return std::dynamic_pointer_cast<T>(panel);
  }
  return nullptr;
}

class ImGuiLogWindow::EventLogPanel : public ILoggerPanel, public quill::Sink {
  struct LogEntry {
    quill::LogLevel level;
    uint64_t time;
    String text;
  };

  LinkedList<LogEntry> mEvents;
  Vec<LogEntry> eventsCopy_;
  bool mLogDirty;

  String mFilter;

  stdch::high_resolution_clock::time_point mStartTime;

public:
  EventLogPanel();
  ~EventLogPanel() override;

  void initialize(const String &name) override;

  void update() override;
  void processGui() override;

  void clearEvents();
  void copyEventsToClipboard();

protected:
  void write_log(const quill::MacroMetadata *log_metadata, uint64_t log_timestamp, Str thread_id, Str thread_name,
                 const String &process_id, Str logger_name, quill::LogLevel log_level, Str log_level_description,
                 Str log_level_short_code, const Vec<Pair<String, String>> *named_args, Str log_message,
                 Str log_statement) override;

  void flush_sink() override { /* No need to flush */ }
};

class ImGuiLogWindow::InfoPanel : public ILoggerPanel {
  CpuInformation mCpuInfo{System::getCpuInfo()};

  double mAvailableRAM{}, mMaximumRAM{};
  float mCpuUsageRate{};

  BTreeMap<int, Pair<String, String>> mInfoLines;

protected:
  CpuInformation getCpuInformation() const { return mCpuInfo; }

  double getCpuPerformance();

  void updateUsageInfo();

public:
  void processGui() override;

  void setInfo(int row, const String &label, const String &text);

  void update() override {}
};
} // namespace danmakufu
