#pragma once

#include "danmakufu/core/Std.hpp"

#include <chrono>

namespace danmakufu {
namespace stdch = std::chrono;
using Clock = stdch::steady_clock;

using namespace std::literals::chrono_literals;

// Monotonic high-resolution clock in nanoseconds.
inline uint64_t monotonicNanoseconds() {
  return static_cast<uint64_t>(
    std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count()
  );
}
} // namespace danmakufu
