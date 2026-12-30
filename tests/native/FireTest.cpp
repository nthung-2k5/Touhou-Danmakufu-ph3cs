#include <doctest/doctest.h>

#include "danmakufu/stage/Fire.hpp"

#include <vector>

using namespace danmakufu;
using namespace danmakufu::stage;

// The flat description scripts send (stage/Fire.hpp) is checked before anything is fired. That fired shots are the same as those
// of CreateShotA1 / A2 and AddPattern is checked through the real executor (tests/stages/fire/FireCheck.lua, the fire_check test): a
// stage needs the graphics.
namespace {
struct Value {
  double mode, a, b;
};
constexpr Value C(const double v) { return {0, v, 0}; }
constexpr Value U{2, 0, 0};

void pushMotion(std::vector<double> &out, const double kind, const double frame, const double aim, const Value speed,
                const Value angle, const Value accel, const Value max, const Value spin) {
  out.insert(out.end(), {kind, frame, aim});
  for (const Value &v : {speed, angle, accel, max, spin}) out.insert(out.end(), {v.mode, v.a, v.b});
}

std::vector<double> header(const double shotData, const double delay, const double shape, const double ways,
                           const double arc = 0, const double angle = 0, const double radius = 0, const double stack = 1,
                           const double stackSpeed = 0) {
  return {1, shotData, delay, 1, shape, ways, arc, angle, radius, stack, stackSpeed};
}

} // namespace

TEST_CASE("a description is checked before it is fired") {
  FireSpec spec;
  String error;

  auto good = header(5, 0, 0, 1);
  pushMotion(good, 0, 0, 0, C(3), C(90), U, U, U);
  CHECK(FireSpec::parse(good.data(), static_cast<int32_t>(good.size()), spec, &error));
  CHECK(spec.bulletCount() == 1);
  CHECK(spec.changes.empty());

  CHECK_FALSE(FireSpec::parse(good.data(), 5, spec, &error)); // too short

  auto partial = good;
  partial.push_back(0);
  CHECK_FALSE(FireSpec::parse(partial.data(), static_cast<int32_t>(partial.size()), spec, &error));

  auto badVersion = good;
  badVersion[0] = 9;
  CHECK_FALSE(FireSpec::parse(badVersion.data(), static_cast<int32_t>(badVersion.size()), spec, &error));

  auto noWays = header(5, 0, 1, 0);
  pushMotion(noWays, 0, 0, 0, C(3), C(0), U, U, U);
  CHECK_FALSE(FireSpec::parse(noWays.data(), static_cast<int32_t>(noWays.size()), spec, &error));

  auto changeFirst = header(5, 0, 0, 1);
  pushMotion(changeFirst, 3, 0, 0, C(3), C(0), U, U, U); // a motion cannot start as a change
  CHECK_FALSE(FireSpec::parse(changeFirst.data(), static_cast<int32_t>(changeFirst.size()), spec, &error));

  auto linearLater = good;
  pushMotion(linearLater, 0, 60, 0, C(3), C(0), U, U, U); // nor change to a start
  CHECK_FALSE(FireSpec::parse(linearLater.data(), static_cast<int32_t>(linearLater.size()), spec, &error));

  auto badMode = header(5, 0, 0, 1);
  pushMotion(badMode, 0, 0, 0, {7, 0, 0}, C(0), U, U, U);
  CHECK_FALSE(FireSpec::parse(badMode.data(), static_cast<int32_t>(badMode.size()), spec, &error));
}

TEST_CASE("version 2 carries a bullet program, its group and uniforms") {
  FireSpec spec;
  String error;

  auto good = header(5, 0, 1, 8);
  good[0] = 2;
  // program 3, group 7, then a float uniform (index 0) and a vec2 (index 2)
  good.insert(good.end(), {3, 7, 7, 0, 1, 2.5, 2, 2, 1, -1});
  pushMotion(good, 0, 0, 0, C(0), C(0), U, U, U);
  REQUIRE(FireSpec::parse(good.data(), static_cast<int32_t>(good.size()), spec, &error));
  CHECK(spec.program == 3);
  CHECK(spec.group == 7);
  REQUIRE(spec.uniforms.size() == 2);
  CHECK(spec.uniforms[0].index == 0);
  CHECK(spec.uniforms[0].values[0] == 2.5);
  CHECK(spec.uniforms[1].lanes == 2);
  CHECK(spec.uniforms[1].values[1] == -1);
  CHECK(spec.bulletCount() == 8);

  auto noProgram = header(5, 0, 0, 1); // version 1 has no program
  pushMotion(noProgram, 0, 0, 0, C(3), C(0), U, U, U);
  REQUIRE(FireSpec::parse(noProgram.data(), static_cast<int32_t>(noProgram.size()), spec, &error));
  CHECK(spec.program == -1);

  auto overlong = good; // a uniform section longer than the description
  overlong[13] = 99;
  CHECK_FALSE(FireSpec::parse(overlong.data(), static_cast<int32_t>(overlong.size()), spec, &error));

  auto badLanes = good; // a uniform of 4 lanes
  badLanes[15] = 4;
  CHECK_FALSE(FireSpec::parse(badLanes.data(), static_cast<int32_t>(badLanes.size()), spec, &error));
}
