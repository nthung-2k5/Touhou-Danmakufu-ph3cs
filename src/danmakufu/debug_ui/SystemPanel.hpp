#pragma once

#include "danmakufu/core/Time.hpp"
#include "danmakufu/debug_ui/ImGuiLogWindow.hpp"

#include <hwinfo/cpu.h>
#include <hwinfo/gpu.h>
#include <hwinfo/mainboard.h>
#include <hwinfo/os.h>
#include <hwinfo/ram.h>

namespace danmakufu {
//****************************************************************************
// SystemInfoPanel
//	"System" tab of the log window: OS / board / CPU / RAM (hwinfo), GPUs (hwinfo) plus the live
//	OpenGL renderer strings, and the audio devices SDL can see. Construct it while the game
//	window's GL context is current (it reads glGetString once).
//****************************************************************************
class SystemInfoPanel final : public LogPanel {
  struct GlInfo {
    String vendor;
    String renderer;
    String version;
    String glslVersion;
  };

  struct AudioDevice {
    String name;
    bool isDefault;
  };

  struct Processor {
    hwinfo::CPU info;

    double utilization{0}; // percent, last sample
    double smoothed{0};    // what the progress bar shows (low-pass filtered)
    Vec<double> history;   // percent samples, oldest first

    void addHistory(double value);
  };

  hwinfo::OS mOperatingSystem;
  hwinfo::MainBoard mMotherboard;
  hwinfo::Memory mMemory;
  Vec<Processor> mProcessors;
  Vec<hwinfo::GPU> mGpus;
  GlInfo mGl;
  Vec<AudioDevice> mPlaybackDevices;
  Vec<AudioDevice> mCaptureDevices;

  double mFreeRamMiB{0};
  double mTotalRamMiB{0};
  stdch::steady_clock::time_point mLastSample{};

  void queryAudioDevices();

public:
  SystemInfoPanel();

  void update() override;
  void processGui() override;
};
} // namespace danmakufu
