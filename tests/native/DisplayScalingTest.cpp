#include <doctest/doctest.h>

#include "danmakufu/core/DisplayScaling.hpp"

using namespace danmakufu;

namespace {
constexpr glm::ivec2 FRAME{640, 480};

DisplayFit fit(const int w, const int h, const ScalingMode mode) { return fitDisplay({w, h}, FRAME, mode); }
} // namespace

TEST_CASE("display scaling: a window of the frame's proportions is filled") {
  for (const ScalingMode mode : {ScalingMode::NEAREST, ScalingMode::BILINEAR, ScalingMode::BICUBIC, ScalingMode::SHARP_BILINEAR,
                                 ScalingMode::LANCZOS, ScalingMode::PIXEL_ART}) {
    CHECK(fit(640, 480, mode) == DisplayFit{0, 0, 640, 480, mode});
    CHECK(fit(800, 600, mode) == DisplayFit{0, 0, 800, 600, mode});
  }
}

TEST_CASE("display scaling: a wide window gets bars at the sides, a tall one above and below") {
  const DisplayFit wide = fit(1920, 1080, ScalingMode::BILINEAR);
  CHECK(wide.width == 1440);
  CHECK(wide.height == 1080);
  CHECK(wide.x == 240);
  CHECK(wide.y == 0);

  const DisplayFit tall = fit(480, 800, ScalingMode::BICUBIC);
  CHECK(tall.width == 480);
  CHECK(tall.height == 360);
  CHECK(tall.x == 0);
  CHECK(tall.y == 220);
}

TEST_CASE("display scaling: integer takes the largest whole multiple that fits") {
  const DisplayFit big = fit(1920, 1080, ScalingMode::INTEGER);
  CHECK(big == DisplayFit{320, 60, 1280, 960, ScalingMode::INTEGER});

  // 1.25x is not a multiple: the frame stays at 1x in the middle
  CHECK(fit(800, 600, ScalingMode::INTEGER) == DisplayFit{80, 60, 640, 480, ScalingMode::INTEGER});

  CHECK(fit(1280, 960, ScalingMode::INTEGER) == DisplayFit{0, 0, 1280, 960, ScalingMode::INTEGER});
}

TEST_CASE("display scaling: integer cannot shrink, so a small window is filtered instead") {
  const DisplayFit small = fit(320, 240, ScalingMode::INTEGER);
  CHECK(small.mode == ScalingMode::BILINEAR);
  CHECK(small.width == 320);
  CHECK(small.height == 240);
}

TEST_CASE("display scaling: nothing to draw into") {
  CHECK(fit(0, 0, ScalingMode::BILINEAR).width == 0);
  CHECK(fit(0, 600, ScalingMode::INTEGER).height == 600);
  CHECK(fitDisplay({800, 600}, {0, 0}, ScalingMode::BILINEAR).width == 800);
}

TEST_CASE("display scaling: the nearest sampler is for the two hard-pixel modes") {
  CHECK(scalingUsesNearestSampler(ScalingMode::NEAREST));
  CHECK(scalingUsesNearestSampler(ScalingMode::INTEGER));
  CHECK_FALSE(scalingUsesNearestSampler(ScalingMode::BILINEAR));
  CHECK_FALSE(scalingUsesNearestSampler(ScalingMode::BICUBIC));
  CHECK_FALSE(scalingUsesNearestSampler(ScalingMode::SHARP_BILINEAR));
  CHECK_FALSE(scalingUsesNearestSampler(ScalingMode::LANCZOS));
  CHECK_FALSE(scalingUsesNearestSampler(ScalingMode::PIXEL_ART));
}
