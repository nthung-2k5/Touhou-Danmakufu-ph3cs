#include "CpuInformation.hpp"

#include "Core/Log.hpp"

CpuInformation::CpuInformation() {
  if (cpuid_present() == 0) {
    DNH_LOG_ERROR("CPUID instruction is not supported on this CPU.");
    return;
  }

  cpu_raw_data_t raw{};
  if (cpuid_get_raw_data(&raw) < 0) {
    DNH_LOG_ERROR("CPUID raw data retrieval failed. Error: {}", cpuid_error());
    return;
  }

  if (cpu_identify(&raw, data.get()) < 0) {
    DNH_LOG_ERROR("CPU identification failed. Error: {}", cpuid_error());
    return;
  }
}
