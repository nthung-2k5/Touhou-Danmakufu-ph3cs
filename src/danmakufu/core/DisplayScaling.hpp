#pragma once

#include "danmakufu/core/Math.hpp"
#include "danmakufu/core/Types.hpp"

#include <algorithm>
#include <cmath>

namespace danmakufu {
// Where the frame (source x source pixels) lands in a window and how it is filtered there. The aspect ratio is always kept:
// what the window has left over is black bars.
struct DisplayFit {
  int x{0}, y{0}, width{0}, height{0}; // in window pixels, top-left origin
  ScalingMode mode{ScalingMode::BILINEAR};

  bool operator==(const DisplayFit &) const = default;
};

// `mode` of the result is the one actually used: INTEGER cannot shrink, so a window smaller than the frame falls back to BILINEAR.
[[nodiscard]] inline DisplayFit fitDisplay(const glm::ivec2 window, const glm::ivec2 source, const ScalingMode requested) {
  DisplayFit fit{.width = std::max(window.x, 0), .height = std::max(window.y, 0), .mode = requested};
  if (window.x <= 0 || window.y <= 0 || source.x <= 0 || source.y <= 0) return fit;

  double scale = std::min(static_cast<double>(window.x) / source.x, static_cast<double>(window.y) / source.y);
  if (requested == ScalingMode::INTEGER) {
    if (scale >= 1.0) {
      scale = std::floor(scale + 1e-9);
    } else {
      fit.mode = ScalingMode::BILINEAR;
    }
  }

  fit.width = std::clamp(static_cast<int>(std::lround(source.x * scale)), 1, window.x);
  fit.height = std::clamp(static_cast<int>(std::lround(source.y * scale)), 1, window.y);
  fit.x = (window.x - fit.width) / 2;
  fit.y = (window.y - fit.height) / 2;
  return fit;
}

// Where a window pixel (top-left origin, as `fit` is) falls in the frame, in frame pixels; outside the picture it is outside
// 0..source. Nothing sensible for a window with no picture in it: the origin.
[[nodiscard]] inline glm::dvec2 frameFromWindow(const DisplayFit &fit, const glm::dvec2 windowPixel, const glm::ivec2 source) {
  if (fit.width <= 0 || fit.height <= 0) return {};
  return {(windowPixel.x - fit.x) * source.x / fit.width, (windowPixel.y - fit.y) * source.y / fit.height};
}

// The sampler the mode wants: hard texels for the two nearest modes, hardware linear for the rest (the shader does the rest).
[[nodiscard]] constexpr bool scalingUsesNearestSampler(const ScalingMode mode) {
  return mode == ScalingMode::NEAREST || mode == ScalingMode::INTEGER;
}
} // namespace danmakufu
