#include "danmakufu/debug_ui/SystemPanel.hpp"

#include "danmakufu/core/Time.hpp"

#include "danmakufu/core/Log.hpp"
#include "danmakufu/utility/System.hpp"

#include <glad/gl.h>

using namespace danmakufu;

namespace {
constexpr size_t CPU_HISTORY_DISPLAY_MAX = 80;

String glString(const GLenum name) {
  const auto *text = reinterpret_cast<const char *>(glGetString(name));
  return text ? String{text} : String{"(unknown)"};
}

// Label on the left, value at a fixed column on the right.
void line(const char *title, const String &text, const float column) {
  ImGui::TextUnformatted(title);
  ImGui::SameLine(column);
  ImGui::TextUnformatted(text.c_str());
}
} // namespace

//****************************************************************************
// SystemInfoPanel
//****************************************************************************
void SystemInfoPanel::Processor::addHistory(const double value) {
  if (history.size() >= CPU_HISTORY_DISPLAY_MAX * 2) {
    history.erase(history.begin(), history.begin() + CPU_HISTORY_DISPLAY_MAX);
  }
  history.push_back(value);
}

SystemInfoPanel::SystemInfoPanel() : LogPanel{"System"} {
  mGl = GlInfo{
    .vendor = glString(GL_VENDOR),
    .renderer = glString(GL_RENDERER),
    .version = glString(GL_VERSION),
    .glslVersion = glString(GL_SHADING_LANGUAGE_VERSION),
  };

  for (auto &cpu : hwinfo::getAllCPUs()) {
    mProcessors.push_back(Processor{.info = MOVE(cpu)});
  }

  mGpus = hwinfo::getAllGPUs();

  queryAudioDevices();
}

void SystemInfoPanel::queryAudioDevices() {
  // SDL_INIT_AUDIO is initialised in main(), so the device lists are available here.
  const auto collect = [](SDL_AudioDeviceID *(*list)(int *), const SDL_AudioDeviceID defaultId, Vec<AudioDevice> &out) {
    const char *defaultName = SDL_GetAudioDeviceName(defaultId);

    int count = 0;
    SDL_AudioDeviceID *ids = list(&count);
    if (!ids) return;

    for (int i = 0; i < count; ++i) {
      const char *name = SDL_GetAudioDeviceName(ids[i]);
      if (!name) continue;
      out.push_back({name, defaultName && String{name} == defaultName});
    }
    SDL_free(ids);
  };

  collect(SDL_GetAudioPlaybackDevices, SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, mPlaybackDevices);
  collect(SDL_GetAudioRecordingDevices, SDL_AUDIO_DEVICE_DEFAULT_RECORDING, mCaptureDevices);
}

void SystemInfoPanel::update() {
  // Only sample while the tab is visible, and at most once a second - hwinfo's counters are not free.
  if (!isActive()) return;

  const auto now = stdch::steady_clock::now();
  if (now - mLastSample < stdch::seconds(1)) return;
  mLastSample = now;

  constexpr double MiB = 1024.0 * 1024.0;
  mFreeRamMiB = static_cast<double>(mMemory.available_Bytes()) / MiB;
  mTotalRamMiB = static_cast<double>(mMemory.total_Bytes()) / MiB;

  if (!mProcessors.empty()) {
    Processor &cpu = mProcessors.front();
    cpu.utilization = std::clamp(cpu.info.currentUtilisation() * 100.0, 0.0, 100.0);
    cpu.addHistory(cpu.utilization);
  }
}

void SystemInfoPanel::processGui() {

  ImGui::PushStyleColor(ImGuiCol_PlotHistogram, static_cast<ImU32>(ImColor(32, 144, 255)));
  ImGui::PushStyleColor(ImGuiCol_PlotLines, static_cast<ImU32>(ImColor(32, 144, 255)));

  if (ImGui::BeginChild(
        "psysinfo_child_table", ImVec2(0, ImGui::GetContentRegionAvail().y), 0, ImGuiWindowFlags_HorizontalScrollbar
      )) {
    constexpr float indent = 20;
    constexpr float gap = 120;

    ImGui::SetNextItemOpen(true, ImGuiCond_Once);
    if (ImGui::TreeNode("System")) {
      ImGui::Indent(indent);
      line(
        "OS:",
        std::format(
          "{} ({}) ({} bit)", mOperatingSystem.name(), mOperatingSystem.kernel(),
          mOperatingSystem.is64bit() ? "64" : "32"
        ),
        indent + gap
      );
      line("Board:", std::format("{} {}", mMotherboard.vendor(), mMotherboard.name()), indent + gap);
      ImGui::Unindent(indent);

      ImGui::Separator();
      ImGui::TreePop();
    }

    ImGui::SetNextItemOpen(true, ImGuiCond_Once);
    if (ImGui::TreeNode("Graphics")) {
      ImGui::Indent(indent);
      line("Renderer:", mGl.renderer, indent + gap);
      line("Vendor:", mGl.vendor, indent + gap);
      line("OpenGL:", mGl.version, indent + gap);
      line("GLSL:", mGl.glslVersion, indent + gap);
      ImGui::Unindent(indent);

      for (size_t i = 0; i < mGpus.size(); ++i) {
        const hwinfo::GPU &gpu = mGpus[i];
        ImGui::SetNextItemOpen(true, ImGuiCond_Once);
        if (ImGui::TreeNode(std::format("GPU {}##gpu", i).c_str())) {
          ImGui::Indent(indent);
          line("Name:", gpu.name(), indent + gap);
          line("Vendor:", gpu.vendor(), indent + gap);
          line("Driver:", gpu.driverVersion(), indent + gap);
          line("VRAM:", std::format("{} MB", gpu.memory_Bytes() / (1024 * 1024)), indent + gap);
          ImGui::Unindent(indent);
          ImGui::TreePop();
        }
      }

      ImGui::Separator();
      ImGui::TreePop();
    }

    ImGui::SetNextItemOpen(true, ImGuiCond_Once);
    if (ImGui::TreeNode("Memory")) {
      ImGui::Indent(indent);

      const double used = std::max(0.0, mTotalRamMiB - mFreeRamMiB);
      ImGui::TextUnformatted("Physical:");
      ImGui::SameLine(indent + gap);
      ImGui::Text("%.0f / %.0f MB", used, mTotalRamMiB);
      ImGui::SameLine(indent + gap + 200);
      ImGui::ProgressBar(mTotalRamMiB > 0 ? static_cast<float>(used / mTotalRamMiB) : 0.f,
                         ImVec2(128, ImGui::GetCurrentContext()->FontSize), "");

      ImGui::Unindent(indent);
      ImGui::Separator();
      ImGui::TreePop();
    }

    ImGui::SetNextItemOpen(true, ImGuiCond_Once);
    if (ImGui::TreeNode("CPU")) {
      ImGui::Indent(indent);
      if (!mProcessors.empty()) {
        const hwinfo::CPU &info = mProcessors.front().info;
        line("Name:", info.modelName(), indent + gap);
        if (const auto signature = System::getCpuSignature()) {
          line(
            "",
            std::format(
              "({}; family={}, model={}, stepping={})", info.vendor(), signature->family,
              signature->model, signature->stepping
            ),
            indent + gap
          );
        } else {
          line("", std::format("({})", info.vendor()), indent + gap);
        }
      }

      if (!mProcessors.empty()) {
        Processor &cpu = mProcessors.front();

        line(
          "Cores:",
          std::format("{} physical / {} logical", cpu.info.numPhysicalCores(), cpu.info.numLogicalCores()),
          indent + gap
        );
        line(
          "Clock:",
          std::format("{} MHz (max {} MHz)", cpu.info.regularClockSpeed_MHz(), cpu.info.maxClockSpeed_MHz()),
          indent + gap
        );

        ImGui::Dummy(ImVec2(0, 2));
        ImGui::Separator();
        ImGui::Dummy(ImVec2(0, 2));

        ImGui::TextUnformatted("Utilization:");
        ImGui::SameLine(indent + gap);

        ImGui::BeginGroup();
        {
          constexpr double smoothing = 0.08;
          cpu.smoothed = (1 - smoothing) * cpu.smoothed + cpu.utilization * smoothing;

          ImGui::Text("%.2f %%", cpu.utilization);
          ImGui::SameLine(indent + gap + 70);
          ImGui::ProgressBar(static_cast<float>(cpu.smoothed / 100.0), ImVec2(128, ImGui::GetCurrentContext()->FontSize), "");
        }
        ImGui::EndGroup();

        const size_t count = std::min<size_t>(CPU_HISTORY_DISPLAY_MAX, cpu.history.size());
        ImGui::BeginDisabled();
        if (count > 0) {
          const double *first = cpu.history.data() + (cpu.history.size() - count);
          const auto getter = [](void *data, const int idx) -> float {
            return static_cast<float>(static_cast<const double *>(data)[idx]);
          };
          ImGui::PlotLines("##cpuhist", getter, const_cast<double *>(first), static_cast<int>(count), 0, "", 0, 100, ImVec2(300, 64));
        } else {
          ImGui::PlotLines("##cpuhist", nullptr, 0, 0, "", 0, 100, ImVec2(300, 64));
        }
        ImGui::EndDisabled();
      }

      ImGui::Unindent(indent);
      ImGui::Separator();
      ImGui::TreePop();
    }

    const auto deviceTable = [](const char *title, const char *tableId, const Vec<AudioDevice> &devices) {
      if (devices.empty() || !ImGui::TreeNode(title)) return;

      constexpr ImGuiTableFlags tableFlags = ImGuiTableFlags_Resizable | ImGuiTableFlags_BordersOuter |
                                             ImGuiTableFlags_BordersV | ImGuiTableFlags_BordersInnerH;
      if (ImGui::BeginTable(tableId, 3, tableFlags)) {
        ImGui::TableSetupColumn(
          "Index", ImGuiTableColumnFlags_NoSort | ImGuiTableColumnFlags_NoResize | ImGuiTableColumnFlags_WidthFixed, 48
        );
        ImGui::TableSetupColumn("Name", ImGuiTableColumnFlags_NoSort | ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableSetupColumn("Default", ImGuiTableColumnFlags_NoSort | ImGuiTableColumnFlags_WidthFixed, 64);
        ImGui::TableHeadersRow();

        for (size_t i = 0; i < devices.size(); ++i) {
          ImGui::TableNextRow();

          ImGui::TableSetColumnIndex(0);
          ImGui::Text("%zu", i);

          ImGui::TableSetColumnIndex(1);
          ImGui::TextUnformatted(devices[i].name.c_str());
          if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", devices[i].name.c_str());

          ImGui::TableSetColumnIndex(2);
          ImGui::TextUnformatted(devices[i].isDefault ? "yes" : "");
        }
        ImGui::EndTable();
      }

      ImGui::Separator();
      ImGui::TreePop();
    };

    deviceTable("Sound Devices (playback)", "Table_SoundPlayback", mPlaybackDevices);
    deviceTable("Sound Devices (capture)", "Table_SoundCapture", mCaptureDevices);
  }
  ImGui::EndChild();

  ImGui::PopStyleColor(2);
}
