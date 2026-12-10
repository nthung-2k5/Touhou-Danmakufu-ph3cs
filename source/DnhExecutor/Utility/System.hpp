#pragma once

#include "Core/Time.hpp"
class System {
public:
  static void testSIMDSupport();

  // An x86 CPU's family, model and stepping from CPUID leaf 1, decoded as Intel and AMD define the displayed
  // values; nothing on other CPUs.
  struct CpuSignature {
    int family, model, stepping;
  };
  static Option<CpuSignature> getCpuSignature();

  static stdch::steady_clock::time_point cpuTime() { return stdch::steady_clock::now(); }

  // In millis
  static uint64_t getCpuTimeCount() {
    return stdch::duration_cast<stdch::milliseconds>(cpuTime().time_since_epoch()).count();
  }

  // Get a font filepath from name and style in C++/Windows
  static Result<path_t, String> getSystemFontFilePath(const String &faceName);
};