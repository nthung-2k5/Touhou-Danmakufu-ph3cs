#include "SystemPanel.hpp"
#include "Graphics.hpp"

#include <miniaudio.h>

using namespace danmakufu;

//****************************************************************************
// SystemInfoPanel
//****************************************************************************
SystemInfoPanel::SystemInfoPanel() : LogPanel{"System"} {
  ma_context_get_devices()
}

void SystemInfoPanel::update() {
  // Get counter values
  {
    PDH_FMT_COUNTERVALUE value;

    PdhCollectQueryData(hQuery);

    {
      PdhGetFormattedCounterValue(counterThermalZone.handle, PDH_FMT_DOUBLE, nullptr, &value);
      valueThermalZone = value.doubleValue;
    }
    {
      auto _CollectProcessorData = [&](CounterProcessor &processor) {
        PdhGetFormattedCounterValue(processor.counters[0].handle, PDH_FMT_DOUBLE, nullptr, &value);
        processor.maxFreq = value.doubleValue;

        PdhGetFormattedCounterValue(processor.counters[1].handle, PDH_FMT_DOUBLE, nullptr, &value);
        processor.rateFreq = value.doubleValue / 100.0;

        PdhGetFormattedCounterValue(processor.counters[2].handle, PDH_FMT_DOUBLE, nullptr, &value);
        processor.time = value.doubleValue;

        processor.AddHistory(processor.time);
      };

      for (auto &i : processors) {
        _CollectProcessorData(i);
      }
    }
  }
}

static constexpr size_t CPU_HISTORY_DISPLAY_MAX = 80;

void SystemInfoPanel::CounterProcessor::AddHistory(const double value) {
  if (history.size() >= CPU_HISTORY_DISPLAY_MAX * 2) {
    Vec<double> newHistory;
    newHistory.reserve(CPU_HISTORY_DISPLAY_MAX * 2);

    newHistory.insert(newHistory.end(), history.begin() + CPU_HISTORY_DISPLAY_MAX, history.end());

    history = MOVE(newHistory);
  }
  history.push_back(value);
}

void SystemInfoPanel::processGui() {
  const auto &cpuInfo = System::getCpuInfo();

  const float ht = ImGui::GetContentRegionAvail().y;

  ImGui::PushStyleColor(ImGuiCol_PlotHistogram, static_cast<ImU32>(ImColor(32, 144, 255)));
  ImGui::PushStyleColor(ImGuiCol_PlotLines, static_cast<ImU32>(ImColor(32, 144, 255)));

  if (ImGui::BeginChild("psysinfo_child_table", ImVec2(0, ht), 0, ImGuiWindowFlags_HorizontalScrollbar)) {
    constexpr float indent = 20;

    ImGui::SetNextItemOpen(true, ImGuiCond_Once);
    if (ImGui::TreeNode("System")) {
      ImGui::Indent(indent);
      {
        {
          ImGui::TextUnformatted("OS:");
          ImGui::SameLine(indent + 120);

          ImGui::Text("%s (%s) (%s bit)",
                      mOperatingSystem.name().c_str(),
                      mOperatingSystem.kernel().c_str(),
                      mOperatingSystem.is64bit() ? "64" : "32");
        }

        if (wmiData.system) {
          constexpr float gap = 120;

          auto line = [=](const char *title, const String &text) {
            ImGui::TextUnformatted(title);
            ImGui::SameLine(indent + gap);
            ImGui::TextUnformatted(text.c_str());
          };

          line("Name:", wmiData.system->name);
          line("Model:", wmiData.system->model);
          line("Manufacturer:", wmiData.system->manufacturer);
        }

        /*
        {
                ImGui::Text("CPU:");
                ImGui::SameLine(indent + gap);

                ImGui::Text(cpuInfo.Brand().data());

                ImGui::NewLine(); ImGui::SameLine(indent + gap);
                ImGui::Text("(%s; family=%d, model=%d, type=%d, stepping=%d)",
                        cpuInfo.Vendor().data(),
                        cpuInfo.Family(), cpuInfo.Model(), cpuInfo.Type(), cpuInfo.Stepping());
        }
        */
      }
      ImGui::Unindent(indent);

      // ImGuiEndGroupPanel();
      ImGui::Separator();
      ImGui::TreePop();
    }

    // ImGui::SetNextItemOpen(true, ImGuiCond_Once);
    if (ImGui::TreeNode("Graphics")) {
      ImGui::Indent(indent);
      {
        constexpr float gap = 120;

        auto line = [=](const char *title, const String &text) {
          ImGui::TextUnformatted(title);
          ImGui::SameLine(indent + gap);
          ImGui::TextUnformatted(text.c_str());
        };

        line("GDI Name:", d3dAdapterInfo.DeviceName);
        line("Driver:", d3dAdapterInfo.Driver);
        line("Description:", d3dAdapterInfo.Description);
        line("Version:", STR_FMT("%016llx", d3dAdapterInfo.DriverVersion.QuadPart));
        line("GUID:", StringUtility::FromGuid(&d3dAdapterInfo.DeviceIdentifier));
      }
      ImGui::Unindent(indent);

      ImGui::Separator();
      ImGui::TreePop();
    }

    ImGui::SetNextItemOpen(true, ImGuiCond_Once);
    if (ImGui::TreeNode("Memory")) {
      ImGui::Indent(indent);
      {
        auto line = [=](const float indent, const float gap, const uint64_t v1, const uint64_t v2) {
          ImGui::SameLine(indent);
          ImGui::Text("%u", v1);
          ImGui::SameLine(indent + gap);
          ImGui::TextUnformatted("/");
          ImGui::SameLine(indent + 15 + gap);
          ImGui::Text("%u", v2);
          ImGui::SameLine(indent + 20 + gap * 2);
          ImGui::TextUnformatted("MB");

          const float height = ImGui::GetCurrentContext()->FontSize;

          ImGui::SameLine(indent + 20 + gap * 2 + 30);
          ImGui::ProgressBar(v1 / static_cast<float>(v2), ImVec2(128, height), "");
        };

        constexpr uint64_t mb = 1024ULL * 1024ULL;

        ImGui::TextUnformatted("Physical:");
        line(indent + 120, 50, mMemory.free_Bytes() / mb, mMemory.total_Bytes() / mb);
      }
      ImGui::Unindent(indent);

      ImGui::Separator();
      ImGui::TreePop();
    }

    ImGui::SetNextItemOpen(true, ImGuiCond_Once);
    if (ImGui::TreeNode("CPU")) {
      ImGui::Indent(indent);
      {
        {
          constexpr float gap = 120;

          ImGui::TextUnformatted("Name:");
          ImGui::SameLine(indent + gap);
          ImGui::Text(cpuInfo.Brand().data());

          ImGui::NewLine();
          ImGui::SameLine(indent + gap);
          ImGui::Text("(%s; family=%d, model=%d, type=%d, stepping=%d)",
                      cpuInfo.Vendor().data(),
                      cpuInfo.Family(),
                      cpuInfo.Model(),
                      cpuInfo.Type(),
                      cpuInfo.Stepping());

          ImGui::Text("Processors:");
          ImGui::SameLine(indent + gap);
          ImGui::Text("%u", sysInfo.dwNumberOfProcessors);

          ImGui::Text("Temperature:");
          ImGui::SameLine(indent + gap);
          ImGui::Text(u8"%d °C", static_cast<int>(valueThermalZone - 273));
        }

        ImGui::Dummy(ImVec2(0, 2));
        ImGui::Separator();
        ImGui::Dummy(ImVec2(0, 2));

        ImGui::Text("Overall:");
        ImGui::Indent(20);
        {
          auto displayCPU = [=](CounterProcessor &proc) {
            constexpr float gap = 120;

            {
              constexpr float pre = indent + gap;
              ImGui::Text("Speed:");
              ImGui::SameLine(pre);
              ImGui::Text("%u", static_cast<uint64_t>(proc.maxFreq * proc.rateFreq));
              ImGui::SameLine(pre + 50);
              ImGui::Text("/");
              ImGui::SameLine(pre + 50 + 15);
              ImGui::Text("%u", static_cast<uint64_t>(proc.maxFreq));
              ImGui::SameLine(pre + 50 * 2 + 20);
              ImGui::Text("Mhz");
            }

            ImGui::Text("Utilization:");
            ImGui::SameLine(indent + gap);
            {
              ImGui::BeginGroup();

              auto &history = proc.history;

              const double valueNow = history.empty() ? 0 : std::clamp(history.back(), 0.0, 100.0);

              constexpr double smoothing = 0.08;
              const double rate = (1 - smoothing) * proc.prevRender + valueNow * smoothing;
              proc.prevRender = rate;

              ImGui::Text("%.2f", valueNow);
              ImGui::SameLine(45);
              ImGui::TextUnformatted("%");

              const auto height = ImGui::GetCurrentContext()->FontSize;

              ImGui::SameLine(70);
              ImGui::ProgressBar(rate / 100, ImVec2(128, height), "");

              ImGui::EndGroup();

              {
                ImGui::Dummy(ImVec2(0, 2));

                constexpr auto size = ImVec2(gap + 50 + 128, 64);
                const size_t count = std::min<size_t>(CPU_HISTORY_DISPLAY_MAX, history.size());

                ImGui::BeginDisabled();
                if (count > 0) {
                  const auto itrStart = history.end() - count;

                  auto getter = [](void *data, const int idx) -> float { return static_cast<double *>(data)[idx]; };
                  ImGui::PlotLines("##cpuhist", getter, &*itrStart, count, 0, "", 0, 100, size);
                } else {
                  ImGui::PlotLines("##cpuhist", nullptr, 0, 0, "", 0, 100, size);
                }
                ImGui::EndDisabled();
              }

              /*
              if (ImGui::IsItemHovered()) {
                      size_t count = std::min<size_t>(64, utilizationHistory.size());
                      if (count > 0) {
                              ImGui::BeginTooltipEx(ImGuiTooltipFlags_OverridePreviousTooltip, ImGuiWindowFlags_None);

                              auto itrStart = utilizationHistory.end() - count;

                              auto getter = [](void* data, int idx) -> float {
                                      return ((double*)data)[idx];
                              };
                              ImGui::PlotLines("##cpuhist", getter, &*itrStart,
                                      count, 0, "", 0, 100, ImVec2(0, 80));

                              ImGui::EndTooltip();
                      }
              }
              */
            }
          };

          displayCPU(processors[0]);
        }
        ImGui::Unindent(20);
      }
      ImGui::Unindent(indent);

      ImGui::Separator();
      ImGui::TreePop();
    }

    if (wmiData.videoControllers.size() > 0) {
      // ImGui::SetNextItemOpen(true, ImGuiCond_Once);
      if (ImGui::TreeNode("Video Controllers")) {
        for (size_t i = 0; i < wmiData.videoControllers.size(); ++i) {
          auto &vc = wmiData.videoControllers[i];

          ImGui::SetNextItemOpen(true, ImGuiCond_Once);
          if (ImGui::TreeNode(STR_FMT("%u##vc", i).c_str())) {
            ImGui::Indent(indent);

            constexpr float gap = 160;

            auto _Line = [=](const char *title, const String &text) {
              ImGui::TextUnformatted(title);
              ImGui::SameLine(indent + gap);
              ImGui::TextUnformatted(text.c_str());
            };

            _Line("Name:", vc.name);
            _Line("Compatibility:", vc.compatibility);
            _Line("Version:", vc.driverVersion);
            _Line("RAM:", STR_FMT("%u MB", vc.ram / (1024ui64 * 1024ui64)));

            ImGui::Unindent(indent);
            ImGui::TreePop();
          }
        }

        ImGui::Separator();
        ImGui::TreePop();
      }
    }

    if (wmiData.soundDevices.size() > 0) {
      // ImGui::SetNextItemOpen(true, ImGuiCond_Once);
      if (ImGui::TreeNode("Sound Devices")) {

        constexpr ImGuiTableFlags tableFlags = ImGuiTableFlags_Resizable | ImGuiTableFlags_BordersOuter |
                                               ImGuiTableFlags_BordersV | ImGuiTableFlags_BordersInnerH;
        if (ImGui::BeginTable("Table_SoundDevices", 3, tableFlags)) {
          ImGui::TableSetupColumn("Index",
                                  ImGuiTableColumnFlags_NoSort | ImGuiTableColumnFlags_NoResize |
                                    ImGuiTableColumnFlags_WidthFixed,
                                  48);
          ImGui::TableSetupColumn("Name", ImGuiTableColumnFlags_NoSort | ImGuiTableColumnFlags_WidthStretch);
          ImGui::TableSetupColumn("Manufacturer", ImGuiTableColumnFlags_NoSort | ImGuiTableColumnFlags_WidthStretch);
          ImGui::TableHeadersRow();

          for (size_t i = 0; i < wmiData.soundDevices.size(); ++i) {
            auto &sd = wmiData.soundDevices[i];

            ImGui::TableNextRow();

            ImGui::TableSetColumnIndex(0);
            ImGui::Text("%u", i);

            ImGui::TableSetColumnIndex(1);
            ImGui::Text(sd.name.c_str());
            if (ImGui::IsItemHovered()) ImGui::SetTooltip(sd.name.c_str());

            ImGui::TableSetColumnIndex(2);
            ImGui::Text(sd.manufacturer.c_str());
            if (ImGui::IsItemHovered()) ImGui::SetTooltip(sd.manufacturer.c_str());
          }

          ImGui::EndTable();
        }

        ImGui::Separator();
        ImGui::TreePop();
      }
    }
  }
  ImGui::EndChild();

  ImGui::PopStyleColor(2);
}
