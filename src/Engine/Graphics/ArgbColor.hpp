#pragma once

#include <cstdint>

namespace danmakufu {
// A color as the scripts pass it: 0xAARRGGBB
using ArgbColor = uint32_t;

constexpr ArgbColor argb(const uint32_t a, const uint32_t r, const uint32_t g, const uint32_t b) {
  return (a & 0xff) << 24 | (r & 0xff) << 16 | (g & 0xff) << 8 | (b & 0xff);
}
} // namespace danmakufu
