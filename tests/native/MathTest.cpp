#include <numbers>
#include <doctest/doctest.h>

#include "Core/Math.hpp"

using doctest::Approx;

TEST_CASE("math: normalizing float angles wraps into [0, full turn)") {
  CHECK(*Math::NormalizeAngle(Math::Deg(-90.f)) == Approx(270.f));
  CHECK(*Math::NormalizeAngle(Math::Deg(450.f)) == Approx(90.f));
  CHECK(*Math::NormalizeAngle(Math::Deg(0.f)) == Approx(0.f));

  constexpr float tau = std::numbers::tau_v<float>;
  CHECK(*Math::NormalizeAngle(Math::Rad(-std::numbers::pi_v<float> / 2.f)) == Approx(tau * 0.75f));
  CHECK(*Math::NormalizeAngle(Math::Rad(tau + 1.f)) == Approx(1.f));
}

TEST_CASE("math: float angle difference takes the short way round") {
  CHECK(*Math::AngleDifference(Math::Deg(350.f), Math::Deg(10.f)) == Approx(20.f));
  CHECK(*Math::AngleDifference(Math::Deg(10.f), Math::Deg(350.f)) == Approx(-20.f));
  CHECK(*Math::AngleDifference(Math::Deg(0.f), Math::Deg(90.f)) == Approx(90.f));
}

TEST_CASE("math: radian angle difference takes the short way round too") {
  constexpr float pi = std::numbers::pi_v<float>;
  CHECK(*Math::AngleDifference(Math::Rad(0.f), Math::Rad(pi / 2.f)) == Approx(pi / 2.f));
  // three quarters of a turn forwards is a quarter turn backwards
  CHECK(*Math::AngleDifference(Math::Rad(0.f), Math::Rad(pi * 1.5f)) == Approx(-pi / 2.f));
  CHECK(*Math::AngleDifference(Math::Rad(pi * 1.5f), Math::Rad(0.f)) == Approx(pi / 2.f));
}

TEST_CASE("math: double angle helpers") {
  CHECK(Math::DegreeToRadian(180.0) == Approx(std::numbers::pi));
  CHECK(Math::RadianToDegree(std::numbers::pi / 2.0) == Approx(90.0));

  CHECK(Math::NormalizeAngleDeg(-30.0) == Approx(330.0));
  CHECK(Math::NormalizeAngleDeg(725.0) == Approx(5.0));
  CHECK(Math::NormalizeAngleRad(-std::numbers::pi / 2.0) == Approx(std::numbers::pi * 1.5));

  CHECK(Math::AngleDifferenceDeg(350.0, 10.0) == Approx(20.0));
  CHECK(Math::AngleDifferenceDeg(10.0, 350.0) == Approx(-20.0));
  CHECK(Math::AngleDifferenceRad(0.0, std::numbers::pi * 1.5) == Approx(-std::numbers::pi / 2.0));
}

TEST_CASE("math: sincos agrees for degrees and radians") {
  const auto [sd, cd] = Math::sincos(Math::Deg(90.f));
  CHECK(sd == Approx(1.f));
  CHECK(cd == Approx(0.f).epsilon(1e-5));

  const auto [sr, cr] = Math::sincos(Math::Rad(std::numbers::pi_v<float>));
  CHECK(sr == Approx(0.f).epsilon(1e-5));
  CHECK(cr == Approx(-1.f));
}

TEST_CASE("math: rotating a glm vector about an origin") {
  glm::vec2 pos{2.f, 1.f};
  Math::Rotate2D(pos, Math::Deg(90.f), glm::vec2{1.f, 1.f});
  // (1, 0) relative to the origin, a quarter turn counter-clockwise -> (0, 1), back to (1, 2)
  CHECK(pos.x == Approx(1.f));
  CHECK(pos.y == Approx(2.f));
}

TEST_CASE("math: rotating a float span writes the result back") {
  Array<float, 2> deg{2.f, 1.f};
  Math::Rotate2D(Span<float, 2>{deg}, Math::Deg(90.f), glm::vec2{1.f, 1.f});
  CHECK(deg[0] == Approx(1.f));
  CHECK(deg[1] == Approx(2.f));

  Array<float, 2> rad{2.f, 1.f};
  Math::Rotate2D(Span<float, 2>{rad}, Math::Rad(std::numbers::pi_v<float> / 2.f), glm::vec2{1.f, 1.f});
  CHECK(rad[0] == Approx(1.f));
  CHECK(rad[1] == Approx(2.f));
}

TEST_CASE("math: rotating a double vector about an origin (radians)") {
  Math::DVec2 pos{};
  pos[0] = 3.0;
  pos[1] = 1.0;
  Math::Rotate2D(pos, std::numbers::pi, 1.0, 1.0);
  // (2, 0) relative to the origin, a half turn -> (-2, 0), back to (-1, 1)
  CHECK(pos[0] == Approx(-1.0));
  CHECK(pos[1] == Approx(1.0).epsilon(1e-9));
}

TEST_CASE("math: CeilBase rounds up to a multiple") {
  CHECK(Math::CeilBase(10u, 4u) == 12u);
  CHECK(Math::CeilBase(12u, 4u) == 12u);
  CHECK(Math::CeilBase(0u, 4u) == 0u);
  CHECK(Math::CeilBase(5u, 0u) == 0u);
}

TEST_CASE("math: HypotSq") { CHECK(Math::HypotSq(3.0, 4.0) == Approx(25.0)); }

// The curves of the LerpTypes (what moveTo uses) at the quarters. The same table is in tests/native/StdlibTweenTest.cpp (Luau's
// @std/ease) and managed/Danmakufu.Host.Tests/TweenTests.cs (C#'s Ease): a tween with a LerpType eases as moveTo does.
TEST_CASE("math: the lerp curves at the quarters") {
  struct Row {
    double (*curve)(const double &, const double &, double);
    double quarter, half, threeQuarters;
  };
  const Row rows[] = {
      {&Math::Lerp::Linear<double, double>, 0.25, 0.5, 0.75},
      {&Math::Lerp::Smooth<double, double>, 0.15625, 0.5, 0.84375},
      {&Math::Lerp::Smoother<double, double>, 0.103515625, 0.5, 0.896484375},
      {&Math::Lerp::Accelerate<double, double>, 0.0625, 0.25, 0.5625},
      {&Math::Lerp::Decelerate<double, double>, 0.4375, 0.75, 0.9375},
      {&Math::Lerp::CubicIn<double, double>, 0.015625, 0.125, 0.421875},
      {&Math::Lerp::CubicOut<double, double>, 0.578125, 0.875, 0.984375},
      {&Math::Lerp::SineIn<double, double>, 0.07612046748871326, 0.2928932188134524, 0.6173165676349102},
      {&Math::Lerp::SineOut<double, double>, 0.3826834323650898, 0.7071067811865476, 0.9238795325112867},
  };
  for (const Row &row : rows) {
    CHECK(row.curve(0.0, 1.0, 0.0) == Approx(0.0));
    CHECK(row.curve(0.0, 1.0, 0.25) == Approx(row.quarter));
    CHECK(row.curve(0.0, 1.0, 0.5) == Approx(row.half));
    CHECK(row.curve(0.0, 1.0, 0.75) == Approx(row.threeQuarters));
    CHECK(row.curve(0.0, 1.0, 1.0) == Approx(1.0));
  }
}
