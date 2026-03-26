#pragma once
#include "CpuInformation.hpp"

class System {
  static const CpuInformation cpuInfo;

public:
  static void testSIMDSupport();

  static const CpuInformation &getCpuInfo() { return cpuInfo; }

  static stdch::steady_clock::time_point getCpuTime() { return stdch::steady_clock::now(); }

  // In millis
  static uint64_t getCpuTimeCount() {
    return stdch::duration_cast<stdch::milliseconds>(getCpuTime().time_since_epoch()).count();
  }

  // Get a font filepath from name and style in C++/Windows
  static Result<path_t, String> getSystemFontFilePath(const String &faceName);
};