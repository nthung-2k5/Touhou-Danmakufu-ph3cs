#include "ImGuiLogWindow.hpp"

#include "Configuration/RecordBuffer.hpp"
#include "Core/Math.hpp"
#include "Core/Path.hpp"

#include <glbinding/gl/gl.h>

#include <imgui_impl_opengl3.h>
#include <imgui_impl_sdl3.h>

#include <hwinfo/hwinfo.h>
#include <hwinfo/utils/unit.h>

using namespace danmakufu;
using namespace gl;

//*******************************************************************
// Logger
//*******************************************************************
ImGuiLogWindow::ImGuiLogWindow() = default;

ImGuiLogWindow::~ImGuiLogWindow() {
  ImGui_ImplOpenGL3_Shutdown();
  ImGui_ImplSDL3_Shutdown();
  ImGui::DestroyContext();
}

bool ImGuiLogWindow::initialize(SDL_Window *window, const SDL_GLContext glContext) {
  if (!initializeImGui()) return false;

  mIo->ConfigFlags |= ImGuiConfigFlags_ViewportsEnable; // Enable Multi-Viewport / Platform Windows

  if (!ImGui_ImplSDL3_InitForOpenGL(window, glContext)) return false;
  if (!ImGui_ImplOpenGL3_Init("#version 330")) return false;

  initializeSystemFonts();
  setImGuiStyle(1);

  mTabInitialized = false;

  mEventLogPanel.reset(new EventLogPanel);
  mEventLogPanel->setDisplayName("Log");
  this->addPanel(mEventLogPanel, "Log");

  mInfoPanel.reset(new InfoPanel);
  mInfoPanel->setDisplayName("Info");
  this->addPanel(mInfoPanel, "Info");

  return true;
}

void ImGuiLogWindow::setImGuiStyle(const float scale) {
  ImGuiStyle style;
  ImGui::StyleColorsLight(&style);

  style.ChildBorderSize = style.FrameBorderSize = style.PopupBorderSize = style.TabBorderSize = style.WindowBorderSize =
      1.0f;
  style.ChildRounding = style.FrameRounding = style.GrabRounding = style.PopupRounding = style.ScrollbarRounding =
      style.TabRounding = style.WindowRounding = 0.0f;
  style.ScaleAllSizes(scale);

  constexpr ImVec4 lightBlue(0.62f, 0.80f, 1.00f, 1.00f);
  constexpr ImVec4 darkBlue(0.06f, 0.53f, 0.98f, 1.00f);

  style.Colors[ImGuiCol_Button] = ImVec4(0.73f, 0.73f, 0.73f, 0.40f);
  style.Colors[ImGuiCol_ButtonHovered] = lightBlue;
  style.Colors[ImGuiCol_ButtonActive] = darkBlue;

  style.Colors[ImGuiCol_TabActive] = ImVec4(0.70f, 0.70f, 1.00f, 1.00f);
  style.Colors[ImGuiCol_TabHovered] = lightBlue;

  style.Colors[ImGuiCol_ScrollbarGrabHovered] = lightBlue;
  style.Colors[ImGuiCol_FrameBgHovered] = lightBlue;
  style.Colors[ImGuiCol_FrameBgActive] = darkBlue;
  // style.Colors[] = ;

  BaseImGuiWindow::setImGuiStyle(style);
}

void ImGuiLogWindow::processGui() {
  for (auto &logger : listLogger_)
    logger->ProcessGui();
}

//*******************************************************************
// FileLogger
//*******************************************************************
FileLogger::FileLogger() {
  sizeMax_ = 10 * 1024 * 1024; // 10MB
}

void ImGuiLogWindow::SaveState() {
  const path_t path = Path::getModuleDirectory() / "LogWindow.dat";

  RecordBuffer recordMain;
  recordMain.readFromFile(path, 0);

  if (mCurrentPanel) {
    recordMain.setRecordAsString("panelIndex", mCurrentPanel->getName());
  }

  {
    Logger *parent = ImGuiLogWindow::GetTop();
    const HWND hWnd = parent->GetWindowHandle();

    RECT rc{};
    ::GetWindowRect(hWnd, &rc);

    recordMain.setRecord("windowRect", rc);
  }

  /*
  {
          RecordBuffer recordPanel;

          for (auto& iPanel : panels_) {
                  iPanel->WriteRecord(recordPanel);
          }

          recordMain.SetRecordAsRecordBuffer("panel", recordPanel);
  }
  */

  recordMain.writeToFile(path, 0);
}

void ImGuiLogWindow::LoadState() {
  const path_t path = Path::getModuleDirectory() / "LogWindow.dat";

  RecordBuffer recordMain;
  if (!recordMain.readFromFile(path, 0)) return;

  if (const auto lastPanel = recordMain.getRecordAsString("panelIndex")) {
    initialPanel = *lastPanel;
  }

  if (auto oRect = recordMain.getRecordAs<Range2D>("windowRect")) {
    auto &rc = *oRect;

    Logger *parent = ImGuiLogWindow::GetTop();
    const HWND hWnd = parent->GetWindowHandle();

    ::MoveWindow(hWnd, rc.left, rc.top, rc.right - rc.left, rc.bottom - rc.top, true);
  }
}

void ImGuiLogWindow::ProcessGui() {
  const ImGuiViewport *viewport = ImGui::GetMainViewport();

  constexpr ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoSavedSettings;
  ImGui::SetNextWindowPos(viewport->WorkPos);
  ImGui::SetNextWindowSize(viewport->WorkSize);

  ImGui::PushFont(nullptr, 16);

  if (ImGui::Begin("MainWindow", nullptr, flags)) {
    // ImGuiWindowFlags windowFlags = ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse;
    if (constexpr ImGuiWindowFlags windowFlags = 0; ImGui::BeginChild("ChildW_Tabs", ImVec2(0, 0), 0, windowFlags)) {
      constexpr ImGuiTabBarFlags tabBarFlags = ImGuiTabBarFlags_NoCloseWithMiddleMouseButton;
      constexpr ImGuiTabItemFlags baseTabItemFlags =
          ImGuiTabItemFlags_NoCloseWithMiddleMouseButton | ImGuiTabItemFlags_NoTooltip | ImGuiTabItemFlags_NoReorder;

      if (ImGui::BeginTabBar("TabBar_Tabs", tabBarFlags)) {
        mCurrentPanel = nullptr;
        for (const auto &iPanel : mPanels) {
          ImGuiTabItemFlags tabItemFlags = baseTabItemFlags;
          if (!mTabInitialized) {
            if (initialPanel == iPanel->getName()) {
              tabItemFlags |= ImGuiTabItemFlags_SetSelected;
              mTabInitialized = true;
            }
          }

          if (ImGui::BeginTabItem(iPanel->getDisplayName().c_str(), nullptr, tabItemFlags)) {
            iPanel->setActive(true);

            mCurrentPanel = iPanel;

            ImGui::Dummy(ImVec2(0, 2));

            ImGui::Separator();
            iPanel->processGui();

            ImGui::EndTabItem();
          } else {
            iPanel->setActive(false);
          }
        }

        ImGui::EndTabBar();
      }
    }
    ImGui::EndChild();

    ImGui::End();
  }

  ImGui::PopFont();
}

bool ImGuiLogWindow::addPanel(const Rc<ILoggerPanel> &panel, const String &name) {
  panel->initialize(name);

  {
    Lock lock(mMutex);
    mPanels.push_back(panel);
  }

  return true;
}

// ImGuiLogWindow::LogPanel
ImGuiLogWindow::EventLogPanel::EventLogPanel() : mLogDirty(false) {}

ImGuiLogWindow::EventLogPanel::~EventLogPanel() = default;

void ImGuiLogWindow::EventLogPanel::initialize(const String &name) {
  ILoggerPanel::initialize(name);

  mFilter.resize(256);

  mStartTime = stdch::high_resolution_clock::now();
}

void ImGuiLogWindow::EventLogPanel::update() {
  if (mLogDirty) {
    // Copy logs for rendering, can't happen at the same time as AddEvent
    Lock lock(mMutex);

    eventsCopy_ = Vec<LogEntry>(mEvents.begin(), mEvents.end());

    mLogDirty = false;
  }
}

void ImGuiLogWindow::EventLogPanel::processGui() {
  const bool clear = ImGui::Button("Clear");
  ImGui::SameLine();

  const bool copy = ImGui::Button("Copy");
  ImGui::SameLine();

  // TODO: Maybe implement filtering
  ImGui::SetNextItemWidth(-100);
  bool filterTextChanged = ImGui::InputText("Filter", mFilter.data(), mFilter.size() - 1);

  ImGui::Separator();

  if (const float height = ImGui::GetContentRegionAvail().y - 32;
      ImGui::BeginChild("plog_child_logscr", ImVec2(0, height), false, ImGuiWindowFlags_HorizontalScrollbar)) {
    static size_t prevCount = 0;

    bool bScrollToBottom = false;
    if (mEvents.size() > prevCount) {
      bScrollToBottom = true;
      prevCount = mEvents.size();
    }

    if (clear) {
      clearEvents();
    }
    if (copy) {
      copyEventsToClipboard();
    }

    ImGui::PushFont(nullptr, 16);
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, 0));

    float itemHeight = ImGui::GetTextLineHeightWithSpacing();

    {
      const ImVec4 colorInfo = ImColor(0, 0, 64);
      const ImVec4 colorWarn = ImColor(255, 128, 0);
      const ImVec4 colorError = ImColor(255, 24, 24);
      const ImVec4 colorUser1 = ImColor(0, 32, 192);

      size_t count = eventsCopy_.size();

      // Clip display to only visible items
      // TODO: CalcListClipping doesn't work properly due to some entries spanning multiple lines

      int dispStart = 0, dispEnd = count;
      constexpr bool bClipping = false;

      if constexpr (bClipping) {
        // TODO: Replace with ImGuiListClipper
        ImGui::CalcListClipping(count, itemHeight, &dispStart, &dispEnd);

        dispStart = std::max(0, dispStart - 3);
        dispEnd = std::min<int>(count, dispEnd + 1);

        ImGui::SetCursorPosY(ImGui::GetCursorPosY() + dispStart * itemHeight);
      }

      for (size_t i = dispStart; i < dispEnd; ++i) {
        constexpr auto strError = "[error]";
        constexpr auto strWarning = "[warn]";
        const LogEntry &entry = eventsCopy_[i];

        ImVec4 color = ImColor(0, 0, 64);
        const char *label = "";
        bool addIndent = false;

        switch (entry.level) {
        case LogType::Warning:
          color = colorWarn;
          label = strWarning;
          addIndent = true;
          break;
        case LogType::Error:
          color = colorError;
          label = strError;
          addIndent = true;
          break;
        case LogType::User1:
          color = colorUser1;
          break;
        }

        ImGui::PushStyleColor(ImGuiCol_Text, color);

        ImGui::TextUnformatted(entry.time.c_str());
        ImGui::SameLine(92);

        if (addIndent) {
          ImGui::TextUnformatted(label);
          ImGui::SameLine(92 + 48);
        }
        ImGui::TextUnformatted(entry.text.c_str());

        ImGui::PopStyleColor();
      }

      if constexpr (bClipping) {
        ImGui::SetCursorPosY(ImGui::GetCursorPosY() + (count - dispEnd) * itemHeight);
      }
    };

    ImGui::PopStyleVar();
    ImGui::PopFont();

    // Scroll to the bottom when getting new events
    if (bScrollToBottom) ImGui::SetScrollHereY(1.0f);
  }
  ImGui::EndChild();

  ImGui::Dummy(ImVec2(0, 4));
  ImGui::Indent(6);

  {
    const auto elapsedMs =
        stdch::duration_cast<stdch::milliseconds>(stdch::high_resolution_clock::now() - mStartTime).count();

    const size_t s = elapsedMs / 1000;
    const size_t m = s / 60;
    const size_t h = m / 60;

    ImGui::Text("Time elapsed: %u:%u:%u.%04u", h, m % 60, s % 60, elapsedMs % 1000);
  }
}

void ImGuiLogWindow::EventLogPanel::clearEvents() {
  mEvents.clear();
  mLogDirty = true;
}

void ImGuiLogWindow::EventLogPanel::copyEventsToClipboard() {
  StringStream clipboardText;
  for (auto &event : mEvents) {
    clipboardText << std::format("{} {} \r\n", event.time, event.text);
  }

  SDL_SetClipboardText(clipboardText.str().c_str());
}

void ImGuiLogWindow::EventLogPanel::write_log(const quill::MacroMetadata *log_metadata, uint64_t log_timestamp,
                                              Str thread_id, Str thread_name, const String &process_id, Str logger_name,
                                              const quill::LogLevel log_level, Str log_level_description,
                                              Str log_level_short_code, const Vec<Pair<String, String>> *named_args,
                                              const Str log_message, Str log_statement) {
  LogEntry entry;
  entry.level = log_level;
  entry.time = StringUtility::Format("%.2d:%.2d:%.2d.%.3d", data.time.wHour, data.time.wMinute, data.time.wSecond,
                                     data.time.wMilliseconds);
  entry.text = log_message;

  if (mEvents.size() >= 1000) {
    mEvents.pop_front();
  }

  mEvents.push_back(entry);

  mLogDirty = true;
}

// ImGuiLogWindow::InfoPanel
void ImGuiLogWindow::InfoPanel::processGui() {
  const float ht = ImGui::GetContentRegionAvail().y - 32;

  if (ImGui::BeginChild("pinfo_child_table", ImVec2(0, ht), false, ImGuiWindowFlags_HorizontalScrollbar)) {
    const ImGuiTableFlags flags = ImGuiTableFlags_ScrollX | ImGuiTableFlags_ScrollY | ImGuiTableFlags_Resizable |
                                  ImGuiTableFlags_NoHostExtendX | ImGuiTableFlags_SizingStretchProp;

    if (ImGui::BeginTable("pinfo_table", 2, flags)) {
      ImGui::TableSetupScrollFreeze(1, 1);
      ImGui::TableSetupColumn("Info", ImGuiTableColumnFlags_NoHide | ImGuiTableColumnFlags_WidthFixed, 128);
      ImGui::TableSetupColumn("Data");
      ImGui::TableHeadersRow();

      auto itr = mInfoLines.begin();
      for (size_t iRow = 0; itr != mInfoLines.end(); ++iRow) {
        ImGui::TableNextRow();

        auto _SetRow = [](const char *s0, const char *s1) {
          ImGui::TableSetColumnIndex(0);
          ImGui::Text(s0);

          if (ImGui::TableSetColumnIndex(1)) ImGui::Text(s1);
        };

        if (iRow == itr->first) {
          _SetRow(itr->second[0].c_str(), itr->second[1].c_str());
          ++itr;
        } else {
          _SetRow("", "");
        }
      }

      ImGui::EndTable();
    }
  }
  ImGui::EndChild();

  ImGui::Dummy(ImVec2(0, 4));
  ImGui::Indent(6);
}

void ImGuiLogWindow::InfoPanel::setInfo(const int row, const String &label, const String &text) {
  mInfoLines[row] = {label, text};
}

void ImGuiLogWindow::InfoPanel::updateUsageInfo() {
  if (!mActive) return;

  static hwinfo::Memory memory;

  mAvailableRAM = hwinfo::unit::bytes_to_MiB(memory.available_Bytes());
  mMaximumRAM = hwinfo::unit::bytes_to_MiB(memory.total_Bytes());

  // Get CPU info
  mCpuUsageRate = std::clamp<double>(getCpuPerformance(), 0, 100);
}

double ImGuiLogWindow::InfoPanel::getCpuPerformance() {
  static Vec<hwinfo::CPU> cpus = hwinfo::getAllCPUs();
  return cpus.front().currentUtilisation();
}
