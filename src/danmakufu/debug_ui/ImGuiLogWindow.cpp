#include "danmakufu/debug_ui/ImGuiLogWindow.hpp"

#include "danmakufu/core/Sync.hpp"
#include "danmakufu/core/Time.hpp"

#include "danmakufu/configuration/RecordBuffer.hpp"
#include "danmakufu/core/Math.hpp"
#include "danmakufu/core/Path.hpp"

#include <imgui_impl_sdl3.h>
#include <imgui_impl_opengl3.h>

#include <hwinfo/hwinfo.h>
#include <hwinfo/utils/unit.h>

#include <quill/Frontend.h>

#include <sstream>

using namespace danmakufu;

//*******************************************************************
// Logger
//*******************************************************************
ImGuiLogWindow::~ImGuiLogWindow() {
  // Only tear down what initialize() actually brought up; ImGui's backends need this window's
  // GL context current while they delete their GL objects.
  if (ImGui::GetCurrentContext()) {
    SDL_GL_MakeCurrent(window().get(), glContext());
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplSDL3_Shutdown();
    ImGui::DestroyContext();
  }
}

Rc<ImGuiLogWindow::EventLogPanel> ImGuiLogWindow::createEventLogSink() {
  return std::static_pointer_cast<EventLogPanel>(
    quill::Frontend::create_or_get_sink<EventLogPanel>("ImGuiLogWindow")
  );
}

bool ImGuiLogWindow::initialize(const Rc<EventLogPanel> &eventLog) {
  if (!isInitialized()) return false;

  if (!initializeImGui()) return false;

  SDL_GL_MakeCurrent(window().get(), glContext());

  if (!ImGui_ImplSDL3_InitForOpenGL(window().get(), glContext())) return false;

  if (!ImGui_ImplOpenGL3_Init("#version 460")) return false;

  initializeSystemFonts();
  setImGuiStyle(1);

  mTabInitialized = false;

  mEventLogPanel = eventLog;
  this->addPanel(mEventLogPanel);

  mInfoPanel = std::make_shared<InfoPanel>();
  this->addPanel(mInfoPanel);

  return true;
}

void ImGuiLogWindow::setImGuiStyle(const float scale) {
  ImGuiStyle style;
  ImGui::StyleColorsLight(&style);

  style.ChildBorderSize = style.FrameBorderSize = style.PopupBorderSize = style
                                                                            .TabBorderSize = style
                                                                                               .WindowBorderSize = 1.0f;
  style.ChildRounding = style.FrameRounding = style.GrabRounding = style.PopupRounding = style.ScrollbarRounding =
    style.TabRounding = style.WindowRounding = 0.0f;
  style.ScaleAllSizes(scale);

  constexpr ImVec4 lightBlue(0.62f, 0.80f, 1.00f, 1.00f);
  constexpr ImVec4 darkBlue(0.06f, 0.53f, 0.98f, 1.00f);

  style.Colors[ImGuiCol_Button] = ImVec4(0.73f, 0.73f, 0.73f, 0.40f);
  style.Colors[ImGuiCol_ButtonHovered] = lightBlue;
  style.Colors[ImGuiCol_ButtonActive] = darkBlue;

  style.Colors[ImGuiCol_TabSelected] = ImVec4(0.70f, 0.70f, 1.00f, 1.00f);
  style.Colors[ImGuiCol_TabHovered] = lightBlue;

  style.Colors[ImGuiCol_ScrollbarGrabHovered] = lightBlue;
  style.Colors[ImGuiCol_FrameBgHovered] = lightBlue;
  style.Colors[ImGuiCol_FrameBgActive] = darkBlue;
  // style.Colors[] = ;

  BaseImGuiWindow::setImGuiStyle(style);
}

void ImGuiLogWindow::saveState() const {
  const path_t path = Path::getExecutableDirectory() / "logger.dat";

  RecordBuffer record;
  record.readFromFile(path, 0);

  if (mCurrentPanel) {
    record.setRecordAsString("panelIndex", mCurrentPanel->name());
  }

  const ImVec2 pos = ImGui::GetWindowPos();
  const ImVec2 size = ImGui::GetWindowSize();

  record.setRecord<ImVec2>("windowPositon", pos);
  record.setRecord<ImVec2>("windowSize", size);

  record.writeToFile(path, 0);
}

void ImGuiLogWindow::loadState() {
  const path_t path = Path::getExecutableDirectory() / "logger.dat";

  RecordBuffer record;
  if (!record.readFromFile(path, 0)) return;

  if (const auto lastPanel = record.getRecordAsString("panelIndex")) {
    initialPanel = *lastPanel;
  }

  if (const auto position = record.getRecordAs<ImVec2>("windowPositon")) {
    ImGui::SetNextWindowPos(*position);
  }

  if (const auto size = record.getRecordAs<ImVec2>("windowSize")) {
    ImGui::SetNextWindowSize(*size);
  }
}

void ImGuiLogWindow::processGui() {
  const ImGuiViewport *viewport = ImGui::GetMainViewport();

  constexpr ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoSavedSettings;
  ImGui::SetNextWindowPos(viewport->WorkPos);
  ImGui::SetNextWindowSize(viewport->WorkSize);

  ImGui::PushFont(nullptr, 16);

  if (ImGui::Begin("MainWindow", nullptr, flags)) {
    // ImGuiWindowFlags windowFlags = ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse;
    if (constexpr ImGuiWindowFlags windowFlags = 0; ImGui::BeginChild("ChildW_Tabs", ImVec2(0, 0), 0, windowFlags)) {
      constexpr ImGuiTabBarFlags tabBarFlags = ImGuiTabBarFlags_NoCloseWithMiddleMouseButton;
      constexpr ImGuiTabItemFlags baseTabItemFlags = ImGuiTabItemFlags_NoCloseWithMiddleMouseButton |
                                                     ImGuiTabItemFlags_NoTooltip | ImGuiTabItemFlags_NoReorder;

      if (ImGui::BeginTabBar("TabBar_Tabs", tabBarFlags)) {
        mCurrentPanel = nullptr;
        for (const auto &iPanel : mPanels) {
          ImGuiTabItemFlags tabItemFlags = baseTabItemFlags;
          if (!mTabInitialized) {
            if (initialPanel == iPanel->name()) {
              tabItemFlags |= ImGuiTabItemFlags_SetSelected;
              mTabInitialized = true;
            }
          }

          if (ImGui::BeginTabItem(iPanel->displayName().c_str(), nullptr, tabItemFlags)) {
            iPanel->isActive(true);

            mCurrentPanel = iPanel;

            ImGui::Dummy(ImVec2(0, 2));

            ImGui::Separator();
            iPanel->processGui();

            ImGui::EndTabItem();
          } else {
            iPanel->isActive(false);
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

bool ImGuiLogWindow::addPanel(const Rc<LogPanel> &panel) {
  Lock lock(mMutex);
  mPanels.push_back(panel);

  return true;
}

bool ImGuiLogWindow::loop() {
  // Closing the window only hides it; nothing to draw (or update) while hidden.
  if (!isWindowVisible()) return true;

  // Debug UI doesn't need the game's frame rate - ~30 Hz keeps the second swap chain cheap.
  const auto now = stdch::steady_clock::now();
  if (now - mLastRender < stdch::milliseconds(33)) return true;
  mLastRender = now;

  for (const auto &panel : mPanels) {
    panel->update();
  }

  return BaseImGuiWindow::loop();
}

bool ImGuiLogWindow::onEvent(const SDL::Event &event) {
  // The window's own close button hides it instead of ending the application.
  if (event.type == SDL::EVENT_WINDOW_CLOSE_REQUESTED &&
      event.window.windowID == BaseWindow::window().GetID()) {
    setWindowVisible(false);
    return true;
  }

  // ImGui's SDL backend ignores events addressed to other windows (the game window).
  if (ImGui::GetCurrentContext()) BaseImGuiWindow::onEvent(event);
  return true;
}

ImGuiLogWindow::EventLogPanel::EventLogPanel() : LogPanel{"Log"}, mLogDirty(false) {
  mFilter.resize(256);

  mStartTime = stdch::high_resolution_clock::now();
}

ImGuiLogWindow::EventLogPanel::~EventLogPanel() = default;

void ImGuiLogWindow::EventLogPanel::update() {
  if (mLogDirty.load(std::memory_order::acquire)) {
    // Copy logs for rendering, can't happen at the same time as AddEvent
    Lock lock(mMutex);

    mEventsCopy = Vec<LogEntry>(mEvents.begin(), mEvents.end());

    mLogDirty.store(false, std::memory_order::release);
  }
}

void ImGuiLogWindow::EventLogPanel::processGui() {
  const bool clear = ImGui::Button("Clear");
  ImGui::SameLine();

  const bool copy = ImGui::Button("Copy");
  ImGui::SameLine();

  // TODO: Maybe implement filtering
  // ImGui::SetNextItemWidth(-100);
  // bool filterTextChanged = ImGui::InputText("Filter", mFilter.data(), mFilter.size() - 1);

  ImGui::Separator();

  if (const float height = ImGui::GetContentRegionAvail().y - 32;
      ImGui::BeginChild("plog_child_logscr", ImVec2(0, height), false, ImGuiWindowFlags_HorizontalScrollbar)) {
    static size_t prevCount = 0;

    bool scrollToBottom = false;
    if (mEvents.size() > prevCount) {
      scrollToBottom = true;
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

    {
      // Clip display to only visible items
      ImGuiListClipper clipper;
      clipper.Begin(static_cast<int>(mEventsCopy.size()));
      while (clipper.Step()) {
        for (int i = clipper.DisplayStart; i < clipper.DisplayEnd; ++i) {
          const auto &[level, text] = mEventsCopy[i];

          ImVec4 color = ImGui::GetStyleColorVec4(ImGuiCol_Text);

          switch (level) {
          case quill::LogLevel::TraceL3:
          case quill::LogLevel::TraceL2:
          case quill::LogLevel::TraceL1:
          case quill::LogLevel::Notice:
            color = ImColor(255, 255, 255);
            break;
          case quill::LogLevel::Debug:
            color = ImColor(0, 204, 204);
            break;
          case quill::LogLevel::Info:
            color = ImColor(0, 204, 0);
            break;
          case quill::LogLevel::Warning:
            color = ImColor(255, 255, 0);
            break;
          case quill::LogLevel::Error:
            color = ImColor(255, 0, 0);
            break;
          case quill::LogLevel::Critical:
            color = ImColor(255, 0, 0, 204);
            break;
          case quill::LogLevel::Backtrace:
            color = ImColor(204, 0, 204);
            break;
          default:
            break;
          }

          ImGui::PushStyleColor(ImGuiCol_Text, color);

          ImGui::TextUnformatted(text.c_str());

          ImGui::PopStyleColor();
        }
      }
    }

    ImGui::PopStyleVar();
    ImGui::PopFont();

    // Scroll to the bottom when getting new events
    if (scrollToBottom) ImGui::SetScrollHereY(1.0f);
    ImGui::EndChild();
  }

  ImGui::Dummy(ImVec2(0, 4));
  ImGui::Indent(6);

  {
    const auto elapsedMs = stdch::duration_cast<stdch::milliseconds>(stdch::high_resolution_clock::now() - mStartTime)
                             .count();

    const size_t s = elapsedMs / 1000;
    const size_t m = s / 60;
    const size_t h = m / 60;

    // size_t is unsigned long on Linux and macOS, so %zu rather than %llu
    ImGui::Text("Time elapsed: %zu:%zu:%zu.%04zu", h, m % 60, s % 60, static_cast<size_t>(elapsedMs % 1000));
  }
}

void ImGuiLogWindow::EventLogPanel::clearEvents() {
  Lock lock(mMutex);
  mEvents.clear();
  mLogDirty.store(true, std::memory_order::release);
}

void ImGuiLogWindow::EventLogPanel::copyEventsToClipboard() const {
  std::stringstream clipboardText;
  for (const auto &[level, text] : mEvents) {
    clipboardText << text << "\r\n";
  }

  SDL_SetClipboardText(clipboardText.str().c_str());
}

void ImGuiLogWindow::EventLogPanel::write_log(
  const quill::MacroMetadata * /*log_metadata*/, uint64_t /*log_timestamp*/, Str /*thread_id*/, Str /*thread_name*/,
  const String & /*process_id*/, Str /*logger_name*/, const quill::LogLevel log_level, Str /*log_level_description*/,
  Str /*log_level_short_code*/, const Vec<Pair<String, String>> * /*named_args*/, const Str /*log_message*/,
  const Str log_statement
) {
  const LogEntry entry{.level = log_level, .text = String(log_statement)};

  {
    Lock lock(mMutex);
    if (mEvents.size() >= 1000) {
      mEvents.pop_front();
    }

    mEvents.push_back(entry);
  }

  mLogDirty.store(true, std::memory_order::release);
}

// ImGuiLogWindow::InfoPanel
ImGuiLogWindow::InfoPanel::InfoPanel() : LogPanel{"Info"} {}

void ImGuiLogWindow::InfoPanel::processGui() {
  if (const float ht = ImGui::GetContentRegionAvail().y - 32;
      ImGui::BeginChild("pinfo_child_table", ImVec2(0, ht), false, ImGuiWindowFlags_HorizontalScrollbar)) {
    constexpr ImGuiTableFlags flags = ImGuiTableFlags_ScrollX | ImGuiTableFlags_ScrollY | ImGuiTableFlags_Resizable |
                                      ImGuiTableFlags_NoHostExtendX | ImGuiTableFlags_SizingStretchProp;

    if (ImGui::BeginTable("pinfo_table", 2, flags)) {
      ImGui::TableSetupScrollFreeze(1, 1);
      ImGui::TableSetupColumn("Info", ImGuiTableColumnFlags_NoHide | ImGuiTableColumnFlags_WidthFixed, 128);
      ImGui::TableSetupColumn("Data");
      ImGui::TableHeadersRow();

      auto itr = mInfoLines.begin();
      for (size_t row = 0; itr != mInfoLines.end(); ++row) {
        ImGui::TableNextRow();

        auto setRow = [](const char *s0, const char *s1) {
          ImGui::TableSetColumnIndex(0);
          ImGui::TextUnformatted(s0);

          if (ImGui::TableSetColumnIndex(1)) ImGui::TextUnformatted(s1);
        };

        if (row == itr->first) {
          setRow(itr->second.first.c_str(), itr->second.second.c_str());
          ++itr;
        } else {
          setRow("", "");
        }
      }

      ImGui::EndTable();
    }
  }
  ImGui::EndChild();

  ImGui::Dummy(ImVec2(0, 4));
  ImGui::Indent(6);
}

void ImGuiLogWindow::InfoPanel::info(const int row, const String &label, const String &text) {
  mInfoLines[row] = {label, text};
}

void ImGuiLogWindow::InfoPanel::update() {
  if (!isActive()) return;

  static hwinfo::Memory memory;

  mAvailableRAM = hwinfo::unit::bytes_to_MiB(memory.available_Bytes());
  mMaximumRAM = hwinfo::unit::bytes_to_MiB(memory.total_Bytes());

  // Get CPU info
  static Vec<hwinfo::CPU> cpus = hwinfo::getAllCPUs();

  mCpuUsageRate = static_cast<float>(std::clamp<double>(cpus.front().currentUtilisation(), 0, 100));
}
