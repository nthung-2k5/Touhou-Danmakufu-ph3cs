#pragma once

#include "Utility/ImGuiLogWindow.hpp"

#include <hwinfo/cpu.h>
#include <hwinfo/mainboard.h>
#include <hwinfo/os.h>
#include <hwinfo/ram.h>

namespace danmakufu {
//****************************************************************************
// SystemInfoPanel
//****************************************************************************
class SystemInfoPanel final : public LogPanel {
  struct SystemData {

    struct VideoController {
      String name;
      String compatibility;
      uint64_t ram;
      String driverVersion;
    };

    Vec<String> soundDevices;

    Vec<VideoController> videoControllers;
  };

  struct Processor {
    hwinfo::CPU info;

    // \Processor Information(*)\Processor Frequency
    // \Processor Information(*)\% of Maximum Frequency
    // \Processor Information(*)\% Processor Time
    double maxFreq;
    double rateFreq;
    double time;

    double prevRender = 0;
    Vec<double> utilizationHistory;
    void addHistory(double value);
  };

  hwinfo::OS mOperatingSystem;
  hwinfo::MainBoard mMotherboard;
  hwinfo::Memory mMemory;
  Vec<hwinfo::CPU> mProcessors;
  Vec<String> mSoundDevices;

public:
  SystemInfoPanel();

  void update() override;
  void processGui() override;
};
} // namespace danmakufu
