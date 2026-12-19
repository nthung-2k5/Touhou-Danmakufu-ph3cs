// The maths half of the bundled Luau library (script/stdlib: mathx, color, matrix, geometry): pure Luau, so it runs here without an
// engine. The expected numbers are worked out by hand or with Python's math module, not read back from the code.
#include <doctest/doctest.h>

#include "ScriptLuau/LuauRuntime.hpp"
#include "TestSupport.hpp"

using namespace danmakufu;

namespace {
using Lines = Vec<String>;

// Runs `body` as the initialize of a script that has the library, with `check(name, got, want, eps)` to compare numbers, booleans
// and (recursively) tables. Every miss prints a line; a script that got through prints "ok".
Lines run(const Str body) {
  TempDir dir;
  const path_t library = path_t{DNH_TEST_STDLIB_DIR};
  LuauRuntime runtime{dir.path(), FileAccessLevel::SANDBOX, {library}};
  Lines log;
  runtime.setPrintHandler([&](bool, const String &text) { log.push_back(text); });

  const String source = String{R"lua(
    local failures = 0
    local function show(value)
      if type(value) ~= "table" then return tostring(value) end
      local parts = {}
      for key, item in pairs(value) do parts[#parts + 1] = tostring(key) .. "=" .. show(item) end
      table.sort(parts)
      return "{" .. table.concat(parts, ",") .. "}"
    end
    local function same(got, want, eps)
      if type(want) == "table" then
        if type(got) ~= "table" then return false end
        for key, item in pairs(want) do if not same(got[key], item, eps) then return false end end
        for key in pairs(got) do if want[key] == nil then return false end end
        return true
      end
      if type(want) == "number" and type(got) == "number" then
        if want ~= want then return got ~= got end
        return got == want or math.abs(got - want) <= (eps or 1e-9) * math.max(1, math.abs(want))
      end
      return got == want
    end
    local function check(name, got, want, eps)
      if not same(got, want, eps) then
        failures = failures + 1
        print("FAIL " .. name .. ": got " .. show(got) .. ", want " .. show(want))
      end
    end
    local function run()
  )lua"} + String{body} +
                        R"lua(
    end
    return { initialize = function() run() if failures == 0 then print("ok") end end }
  )lua";
  REQUIRE(runtime.loadSource("t.lua", source) != nullptr);
  return log;
}

String join(const Lines &lines) {
  String all;
  for (const String &line : lines) all += line + "\n";
  return all;
}
} // namespace

TEST_CASE("mathx: angles and distances") {
  const Lines log = run(R"lua(
    local M = require("@std/mathx")
    check("normalize -90", M.normalizeAngle(-90), 270)
    check("normalize 450", M.normalizeAngle(450), 90)
    check("normalize 360", M.normalizeAngle(360), 0)
    check("normalizeRad", M.normalizeAngleRad(-math.pi / 2), 1.5 * math.pi)
    check("distance 350 -> 10", M.angularDistance(350, 10), 20)
    check("distance 10 -> 350", M.angularDistance(10, 350), -20)
    check("distance 0 -> 180", M.angularDistance(0, 180), 180)
    check("distanceRad", M.angularDistanceRad(0.1, 2 * math.pi - 0.1), -0.2)
    check("reflect", M.reflectAngle(30, 90), 150)
    check("reflect wraps", M.reflectAngle(100, 0), 260)
    check("reflectRad", M.reflectAngleRad(1, 2), 3)
    check("distance", M.distance(0, 0, 3, 4), 5)
    check("distanceSq", M.distanceSq(1, 1, 4, 5), 25)
    check("angleBetween down", M.angleBetween(0, 0, 0, 1), 90)
    check("angleBetween left", M.angleBetween(0, 0, -1, 0), 180)
    check("angleBetweenRad", M.angleBetweenRad(0, 0, 0, 1), math.pi / 2)
    local x, y = M.rotate2D(1, 0, 90)
    check("rotate2D", { x, y }, { 0, 1 }, 1e-12)
    x, y = M.rotate2D(2, 1, 90, 1, 1)
    check("rotate2D about a point", { x, y }, { 1, 2 }, 1e-12)
    local a, b, c = M.rotate3D(1, 0, 0, 0, 0, 90)
    check("rotate3D z", { a, b, c }, { 0, 1, 0 }, 1e-12)
    a, b, c = M.rotate3D(0, 1, 0, 90, 0, 0)
    check("rotate3D x", { a, b, c }, { 0, 0, 1 }, 1e-12)
    local s, co = M.sincos(30)
    check("sincos", { s, co }, { 0.5, math.sqrt(3) / 2 }, 1e-12)
    -- direction: quarter turns exactly (eps 0), any turn, negative angles, a length, and back with angleBetween
    for i, want in { { 0, 1, 0 }, { 90, 0, 1 }, { 180, -1, 0 }, { 270, 0, -1 }, { 360, 1, 0 }, { -90, 0, -1 }, { 450, 0, 1 } } do
      local dx, dy = M.direction(want[1])
      check("direction " .. want[1], { dx, dy }, { want[2], want[3] }, 0)
    end
    x, y = M.direction(30)
    check("direction 30", { x, y }, { math.sqrt(3) / 2, 0.5 }, 1e-12)
    check("direction is a unit vector", x * x + y * y, 1, 1e-12)
    x, y = M.direction(180, 5)
    check("direction with a length", { x, y }, { -5, 0 }, 0)
    x, y = M.direction(-135, 2)
    check("direction and back", M.angleBetween(0, 0, x, y), -135, 1e-12)
    x, y = M.directionRad(math.pi / 3, 2)
    check("directionRad", { x, y }, { 1, math.sqrt(3) }, 1e-12)
    check("cbrt", M.cbrt(-27), -3)
    check("nroot", M.nroot(16, 4), 2)
    check("nroot 0", M.nroot(5, 0), 1)
  )lua");
  CHECK_MESSAGE(log == Lines{"ok"}, join(log));
}

TEST_CASE("mathx: special functions") {
  const Lines log = run(R"lua(
    local M = require("@std/mathx")
    check("erf 0", M.erf(0), 0)
    check("erf 0.5", M.erf(0.5), 0.5204998778130465, 1e-14)
    check("erf -1", M.erf(-1), -0.8427007929497149, 1e-14)
    check("erf 3", M.erf(3), 0.9999779095030014, 1e-14)
    check("erf far", M.erf(8), 1)
    check("gamma 5", M.gamma(5), 24)
    check("gamma 1", M.gamma(1), 1)
    check("gamma 0.5", M.gamma(0.5), 1.7724538509055159, 1e-13)
    check("gamma 4.5", M.gamma(4.5), 11.631728396567448, 1e-13)
    check("gamma -0.5", M.gamma(-0.5), -3.5449077018110318, 1e-13)
    check("gamma 0", M.gamma(0), math.huge)
    check("gamma -2", M.gamma(-2), 0 / 0)
  )lua");
  CHECK_MESSAGE(log == Lines{"ok"}, join(log));
}

TEST_CASE("mathx: easing and interpolation") {
  const Lines log = run(R"lua(
    local M = require("@std/mathx")
    check("smooth", M.ease(1, 0.5), 0.5)
    check("smoother", M.ease(2, 0.25), 0.103515625)
    check("accelerate", M.ease(3, 0.5), 0.25)
    check("decelerate", M.ease(4, 0.5), 0.75)
    check("cubicIn", M.ease(5, 0.5), 0.125)
    check("cubicOut", M.ease(6, 0.5), 0.875)
    check("sineIn", M.ease(7, 1), 1)
    check("sineOut", M.ease(8, 0.5), math.sqrt(0.5))
    check("unknown is linear", M.ease(99, 0.3), 0.3)
    check("interpolate", M.interpolate(0, 10, 0.5), 5)
    check("interpolate eased", M.interpolate(0, 10, 0.5, 3), 2.5)
    check("interpolate list", M.interpolate({ 0, 0 }, { 10, 20 }, 0.5), { 5, 10 })
    check("interpolate nested", M.interpolate({ { 0 }, { 2 } }, { { 4 }, { 4 } }, 0.5), { { 2 }, { 3 } })
    check("interpolateLinear", M.interpolateLinear(2, 4, 0.5), 3)
    check("interpolateAccelerate", M.interpolateAccelerate(0, 8, 0.5), 2)
    check("interpolateDecelerate", M.interpolateDecelerate(0, 8, 0.5), 6)
    check("sizes differ", pcall(M.interpolate, { 1 }, { 1, 2 }, 0.5), false)
    check("modulate", M.interpolateModulate(0, 10, 1, 0.25), 10 * (0.25 + math.sin(math.pi / 2) / math.pi * 0.5))
    check("overshoot", M.interpolateOvershoot(0, 10, 1, 0.5), 10 * (0.5 + 1 / math.pi))
    check("quadratic bezier", M.interpolateQuadraticBezier(0, 10, 5, 0.5), 5)
    check("quadratic bezier t=0.25", M.interpolateQuadraticBezier(0, 4, 8, 0.25), 2 * 8 * 0.25 * 0.75 + 4 * 0.0625)
    check("cubic bezier", M.interpolateCubicBezier(0, 10, 0, 10, 0.5), 5)
    check("cubic bezier ends", { M.interpolateCubicBezier(3, 9, 1, 2, 0), M.interpolateCubicBezier(3, 9, 1, 2, 1) }, { 3, 9 })
    local hx, hy = M.interpolateHermite(0, 0, 10, 0, 0, 0, 0, 0, 0.5)
    check("hermite flat", { hx, hy }, { 5, 0 })
    hx, hy = M.interpolateHermite(0, 0, 10, 0, 10, 0, 0, 0, 0.5)
    check("hermite tangent", { hx, hy }, { 6.25, 0 })
    hx, hy = M.interpolateHermite(0, 0, 10, 0, 10, 90, 0, 0, 0.5)
    check("hermite tangent down", { hx, hy }, { 5, 1.25 })
    check("packed", M.interpolatePacked(0x10203040, 0x30405060, 0.5), 0x20304050)
    check("packed ends", { M.interpolatePacked(0x10203040, 0x30405060, 0), M.interpolatePacked(0x10203040, 0x30405060, 1) }, { 0x10203040, 0x30405060 })
    check("packed alpha", M.interpolatePacked(0x00FF0000, 0xFFFF0000, 0.5), 0x7FFF0000)
    check("angle over 0", M.interpolateAngle(350, 10, 0.5), 0)
    check("angle back over 0", M.interpolateAngle(10, 350, 0.5), 0)
    check("angle", M.interpolateAngle(350, 20, 0.5), 5)
    local turned = M.interpolateAngleRad(2 * math.pi - 0.2, 0.2, 0.5)
    check("angle rad", math.min(turned, 2 * math.pi - turned) < 1e-9, true)
    check("array", M.interpolateArray({ 0, 10, 20 }, 0.5), 5)
    check("array wraps", M.interpolateArray({ 0, 10, 20 }, 2.5), 10)
    check("array negative", M.interpolateArray({ 0, 10, 20 }, -0.5), 10)
    check("array of points", M.interpolateArray({ { 0, 0 }, { 10, 10 } }, 1.5), { 5, 5 })
    check("array empty", pcall(M.interpolateArray, {}, 0), false)
  )lua");
  CHECK_MESSAGE(log == Lines{"ok"}, join(log));
}

TEST_CASE("mathx: the effect random generator is its own, seedable and counted") {
  const Lines log = run(R"lua(
    local M = require("@std/mathx")
    M.prandSeed(1234)
    M.resetPrandCount()
    local first = {}
    for i = 1, 5 do first[i] = M.prand(0, 100) end
    check("count after prand", M.prandCount(), 5)
    M.prandSeed(1234)
    for i = 1, 5 do check("repeat " .. i, M.prand(0, 100), first[i]) end
    local low, high = math.huge, -math.huge
    for _ = 1, 500 do
      local value = M.prand(-3, 7)
      low, high = math.min(low, value), math.max(high, value)
    end
    check("prand range", low >= -3 and high <= 7, true)
    check("prand spreads", high - low > 8, true)
    local seen = {}
    for _ = 1, 400 do seen[M.prandInt(2, 5)] = true end
    check("prandInt covers its range", seen, { [2] = true, [3] = true, [4] = true, [5] = true })
    M.resetPrandCount()
    check("reset", M.prandCount(), 0)
    M.prandSeed(0)
    check("seed 0 still draws", type(M.prand(0, 1)), "number")
  )lua");
  CHECK_MESSAGE(log == Lines{"ok"}, join(log));
}

TEST_CASE("color: packing, channels and the HSV conversions") {
  const Lines log = run(R"lua(
    local C = require("@std/color")
    check("argbToHex", C.argbToHex(0xFF, 0x12, 0x34, 0x56), 0xFF123456)
    check("argbToHex list", C.argbToHex({ 1, 2, 3, 4 }), 0x01020304)
    check("argbToHex wraps", C.argbToHex(256 + 1, 0, 0, 0), 0x01000000)
    check("hexToArgb", C.hexToArgb(0xFF123456), { 255, 0x12, 0x34, 0x56 })
    check("hexToArgb default control", C.hexToArgb(0xFF123456, 0x31B), { 255, 0x12, 0x34, 0x56 })
    check("hexToArgb rgba", C.hexToArgb(0xFF123456, 0x36C), { 0x12, 0x34, 0x56, 255 })
    check("hexToArgb rgb", C.hexToArgb(0xFF123456, 0x26C), { 0x12, 0x34, 0x56 })
    check("rgbToHsv red", C.rgbToHsv(255, 0, 0), { h = 0, s = 255, v = 255 })
    check("rgbToHsv green", C.rgbToHsv(0, 255, 0), { h = 120, s = 255, v = 255 })
    check("rgbToHsv blue", C.rgbToHsv(0, 0, 255), { h = 240, s = 255, v = 255 })
    check("rgbToHsv yellow", C.rgbToHsv(255, 255, 0), { h = 60, s = 255, v = 255 })
    check("rgbToHsv grey", C.rgbToHsv(128, 128, 128), { h = 0, s = 0, v = 128 })
    check("rgbToHsv orange", C.rgbToHsv(255, 128, 0), { h = 30, s = 255, v = 255 })
    check("rgbToHsv dark", C.rgbToHsv(10, 20, 30), { h = 210, s = 170, v = 30 })
    check("rgbToHsv magenta side", C.rgbToHsv(255, 0, 128), { h = 329, s = 255, v = 255 })
    check("hexToHsv", C.hexToHsv(0xFF00FF00), { h = 120, s = 255, v = 255 })
    check("hsvToRgb red", C.hsvToRgb(0, 255, 255), { r = 255, g = 0, b = 0 })
    check("hsvToRgb green", C.hsvToRgb(120, 255, 255), { r = 0, g = 255, b = 0 })
    check("hsvToRgb blue", C.hsvToRgb(240, 255, 255), { r = 0, g = 0, b = 255 })
    check("hsvToRgb yellow", C.hsvToRgb(60, 255, 255), { r = 255, g = 255, b = 0 })
    check("hsvToRgb wraps", C.hsvToRgb(390, 255, 255), { r = 255, g = 127, b = 0 })
    check("hsvToRgb negative", C.hsvToRgb(-30, 255, 255), { r = 255, g = 0, b = 127 })
    check("hsvToRgb grey", C.hsvToRgb(0, 0, 100), { r = 100, g = 100, b = 100 })
    check("hsvToHex", C.hsvToHex(0, 255, 255), 0xFF0000)
  )lua");
  CHECK_MESSAGE(log == Lines{"ok"}, join(log));
}

TEST_CASE("color: colour tables, as the C# Rgb and Rgba") {
  const Lines log = run(R"lua(
    local C = require("@std/color")
    local Types = require("@std/types")
    check("rgb scalar", Types.rgb(128), { r = 128, g = 128, b = 128 })
    check("rgba scalar", Types.rgba(0), { r = 0, g = 0, b = 0, a = 0 })
    check("rgba default alpha", Types.rgba(1, 2, 3), { r = 1, g = 2, b = 3, a = 255 })
    check("named", C.orange, { r = 255, g = 128, b = 0 })
    check("named are frozen", pcall(function() C.red.r = 0 end), false)
    check("fromHex", C.fromHex(0xff8000), C.orange)
    check("toHex", C.toHex(C.orange), 0xff8000)
    check("parse", C.parse("#ff8000"), C.orange)
    check("parse short", C.parse("#f80"), { r = 255, g = 136, b = 0 })
    check("parse bare, upper, spaces", C.parse("  FF8000 "), C.orange)
    check("tryParse alpha is rgba's", C.tryParse("#ff800080"), nil)
    check("tryParse not hex", C.tryParse("#gg0000"), nil)
    check("tryParse nil", C.tryParse(nil), nil)
    check("parse errors", pcall(C.parse, "nope"), false)
    check("parseRgba", C.parseRgba("#ff000080"), { r = 255, g = 0, b = 0, a = 128 })
    check("parseRgba opaque", C.parseRgba("#ff0000"), { r = 255, g = 0, b = 0, a = 255 })
    check("parseRgba short", C.parseRgba("#f008"), { r = 255, g = 0, b = 0, a = 136 })
    check("rgbaFromHex", C.rgbaFromHex(0x11223344), { r = 0x11, g = 0x22, b = 0x33, a = 0x44 })
    check("rgbaToHex", C.rgbaToHex(Types.rgba(0x11, 0x22, 0x33, 0x44)), 0x11223344)
    check("fromHsv red", C.fromHsv(0, 1, 1), C.red)
    check("fromHsv green", C.fromHsv(120, 1, 1), C.green)
    check("fromHsv yellow", C.fromHsv(60, 1, 1), C.yellow)
    check("fromHsv wraps", C.fromHsv(360, 1, 1), C.red)
    check("fromHsv negative", C.fromHsv(-120, 1, 1), C.blue)
    check("fromHsv grey", C.fromHsv(200, 0, 0.5), C.gray)
    check("lerp ends", C.lerp(C.white, C.black, 1), C.black)
    check("lerp half", C.lerp(C.white, C.black, 0.5), C.gray)
    check("lerp held", C.lerp(C.white, C.black, 7), C.black)
    check("lerp alpha", C.lerp(Types.rgba(255), C.transparent, 0.5), { r = 128, g = 128, b = 128, a = 128 })
    check("scale", C.scale(C.white, 0.5), C.gray)
    check("scale held", C.scale(Types.rgb(200), 2), C.white)
    check("withAlpha", C.withAlpha(C.blue, 64), { r = 0, g = 0, b = 255, a = 64 })
    check("withoutAlpha", C.withoutAlpha(Types.rgba(1, 2, 3, 4)), { r = 1, g = 2, b = 3 })
    check("format", C.format(C.orange), "#ff8000")
    check("format rgba", C.format(Types.rgba(0x11, 0x22, 0x33, 0x44)), "#11223344")
  )lua");
  CHECK_MESSAGE(log == Lines{"ok"}, join(log));
}

TEST_CASE("rect: making, edges, moving and testing") {
  const Lines log = run(R"lua(
    local Rect = require("@std/rect")
    local r = Rect.new(10, 20, 100, 50)
    check("right", Rect.right(r), 110)
    check("bottom", Rect.bottom(r), 70)
    check("center", { Rect.center(r) }, { 60, 45 })
    check("fromLTRB", Rect.fromLTRB(10, 20, 110, 70), r)
    check("contains corner", Rect.contains(r, 10, 20), true)
    check("right edge outside", Rect.contains(r, 110, 70), false)
    check("fromSize", Rect.fromSize(640, 480), { x = 0, y = 0, width = 640, height = 480 })
    check("centered", Rect.centered(64, 32), { x = -32, y = -16, width = 64, height = 32 })
    check("fromCenter", Rect.fromCenter(100, 100, 64, 32), { x = 68, y = 84, width = 64, height = 32 })
    local s = Rect.fromSize(10, 10)
    check("offset", Rect.offset(s, 5, 7), { x = 5, y = 7, width = 10, height = 10 })
    check("inflate", Rect.inflate(s, 2), { x = -2, y = -2, width = 14, height = 14 })
    check("inflate xy", Rect.inflate(s, 1, 3), { x = -1, y = -3, width = 12, height = 16 })
    check("scale", Rect.scale(s, 2), { x = 0, y = 0, width = 20, height = 20 })
    check("given rect unchanged", s, { x = 0, y = 0, width = 10, height = 10 })
    check("intersects", Rect.intersects(s, Rect.new(5, 5, 10, 10)), true)
    check("touching is not overlapping", Rect.intersects(s, Rect.new(10, 0, 10, 10)), false)
  )lua");
  CHECK_MESSAGE(log == Lines{"ok"}, join(log));
}

TEST_CASE("layers: the default names are the built-in ones") {
  const Lines log = run(R"lua(
    local Layers = require("@std/layers")
    local count = 0
    for _, name in pairs(Layers.default) do
      count += 1
      check("has " .. name, Layers.has(name), true)
    end
    check("all of them", count, 18)
    check("overlay", Layers.default.overlay, "overlay")
    check("panel.text", Layers.default.panelText, "panel.text")
    check("frozen", pcall(function() Layers.default.overlay = "x" end), false)
  )lua");
  CHECK_MESSAGE(log == Lines{"ok"}, join(log));
}

TEST_CASE("matrix: Direct3D conventions") {
  const Lines log = run(R"lua(
    local Matrix = require("@std/matrix")
    local I = Matrix.identity()
    check("identity", I, { 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1 })
    local T = { 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 5, 6, 7, 1 }
    check("translate a point", Matrix.transformVector({ x = 1, y = 2, z = 3 }, T), { x = 6, y = 8, z = 10, w = 1 })
    check("inverse of a translation", Matrix.inverse(T), { 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, -5, -6, -7, 1 })
    check("determinant I", Matrix.determinant(I), 1)
    check("determinant diag", Matrix.determinant({ 2, 0, 0, 0, 0, 3, 0, 0, 0, 0, 4, 0, 0, 0, 0, 5 }), 120)
    local M = { 2, 1, 0, 3, 0, 1, 4, 0, 5, 0, 1, 2, 1, 2, 0, 1 }
    check("determinant", Matrix.determinant(M), -77)
    check("m * inverse(m)", Matrix.multiply(M, Matrix.inverse(M)), I, 1e-12)
    check("divide", Matrix.divide(M, M), I, 1e-12)
    check("singular stays", Matrix.inverse({ 1, 2, 3, 4, 2, 4, 6, 8, 0, 0, 1, 0, 0, 0, 0, 1 }), { 1, 2, 3, 4, 2, 4, 6, 8, 0, 0, 1, 0, 0, 0, 0, 1 })
    check("transpose", Matrix.transpose({ 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16 }), { 1, 5, 9, 13, 2, 6, 10, 14, 3, 7, 11, 15, 4, 8, 12, 16 })
    check("add", Matrix.add(I, I)[1], 2)
    check("subtract", Matrix.subtract(I, I), { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 })
    check("multiply applies the left one first", Matrix.transformVector({ x = 0, y = 0, z = 0 }, Matrix.multiply(T, { 2, 0, 0, 0, 0, 2, 0, 0, 0, 0, 2, 0, 0, 0, 0, 1 })), { x = 10, y = 12, z = 14, w = 1 })
    check("rotate roll", Matrix.transformVector({ x = 1, y = 0, z = 0 }, Matrix.rotate(I, 0, 0, 90)), { x = 0, y = 1, z = 0, w = 1 }, 1e-12)
    check("rotate yaw", Matrix.transformVector({ x = 1, y = 0, z = 0 }, Matrix.rotate(I, 0, 90, 0)), { x = 0, y = 0, z = -1, w = 1 }, 1e-12)
    check("rotate pitch", Matrix.transformVector({ x = 0, y = 1, z = 0 }, Matrix.rotate(I, 90, 0, 0)), { x = 0, y = 0, z = 1, w = 1 }, 1e-12)
    check("rotate keeps the matrix", Matrix.transformVector({ x = 0, y = 0, z = 0 }, Matrix.rotate(T, 0, 0, 90)), { x = -6, y = 5, z = 7, w = 1 }, 1e-12)
    local eye, up = { x = 0, y = 0, z = -5 }, { x = 0, y = 1, z = 0 }
    local view = Matrix.lookAtLH(eye, { x = 0, y = 0, z = 0 }, up)
    check("lookAtLH moves the eye to the origin", Matrix.transformVector(eye, view), { x = 0, y = 0, z = 0, w = 1 }, 1e-12)
    check("lookAtLH puts the target ahead", Matrix.transformVector({ x = 0, y = 0, z = 0 }, view), { x = 0, y = 0, z = 5, w = 1 }, 1e-12)
    local viewRH = Matrix.lookAtRH({ x = 0, y = 0, z = 5 }, { x = 0, y = 0, z = 0 }, up)
    check("lookAtRH puts the target ahead (-z)", Matrix.transformVector({ x = 0, y = 0, z = 0 }, viewRH), { x = 0, y = 0, z = -5, w = 1 }, 1e-12)
  )lua");
  CHECK_MESSAGE(log == Lines{"ok"}, join(log));
}

TEST_CASE("geometry: every pair of shapes, touching and apart") {
  const Lines log = run(R"lua(
    local G = require("@std/geometry")
    local square = { { 0, 0 }, { 1, 0 }, { 1, 1 }, { 0, 1 } }
    local named = { { x = 0, y = 0 }, { x = 1, y = 0 }, { x = 1, y = 1 }, { x = 0, y = 1 } }
    local negative = { { -3, -3 }, { -1, -3 }, { -1, -1 }, { -3, -1 } }
    -- point
    check("point in polygon", G.pointPolygon(0.5, 0.5, square), true)
    check("point in named polygon", G.pointPolygon(0.5, 0.5, named), true)
    check("point outside polygon", G.pointPolygon(2, 2, square), false)
    check("point in a polygon at negative coordinates", G.pointPolygon(-2, -2, negative), true)
    check("point in circle", G.pointCircle(3, 4, 0, 0, 5), true)
    check("point outside circle", G.pointCircle(4, 4, 0, 0, 5), false)
    check("point in ellipse", G.pointEllipse(2, 0, 0, 0, 2, 1), true)
    check("point outside ellipse", G.pointEllipse(0, 1.1, 0, 0, 2, 1), false)
    check("point on a thin line", G.pointLine(5, 1, 0, 0, 10, 0, 1), true)
    check("point off a thin line", G.pointLine(5, 3, 0, 0, 10, 0, 1), false)
    check("point past the end of a thin line", G.pointLine(12, 0, 0, 0, 10, 0, 0), false)
    check("point on a wide line", G.pointLine(5, 4, 0, 0, 10, 0, 10), true)
    check("point off a wide line", G.pointLine(5, 6, 0, 0, 10, 0, 10), false)
    check("point in a square, towards a side", G.pointRegularPolygon(6, 0, 0, 0, 10, 4, 0), true)
    check("point in a square, towards a corner", G.pointRegularPolygon(9, 0, 0, 0, 10, 4, 0), true)
    check("point in a square, towards a corner (up)", G.pointRegularPolygon(0, 9, 0, 0, 10, 4, 0), true)
    check("point beside a square's corner", G.pointRegularPolygon(5.66, 5.66, 0, 0, 10, 4, 0), false)
    check("point outside a square", G.pointRegularPolygon(8, 8, 0, 0, 10, 4, 0), false)
    check("point in a turned square, on a corner", G.pointRegularPolygon(5, 5, 0, 0, 10, 4, 45), true)
    check("point in a turned square, past a side", G.pointRegularPolygon(7.5, 0, 0, 0, 10, 4, 45), false)
    -- circle
    check("circle touching circle", G.circleCircle(0, 0, 1, 3, 0, 2), true)
    check("circle apart from circle", G.circleCircle(0, 0, 1, 4, 0, 2), false)
    check("circle overlapping ellipse", G.circleEllipse(0, 0, 1, 3, 0, 2.5, 1), true)
    check("circle apart from ellipse", G.circleEllipse(0, 0, 1, 10, 0, 2, 1), false)
    check("circle inside ellipse", G.circleEllipse(0, 0, 1, 0, 0, 5, 3), true)
    check("circle near a round ellipse", G.circleEllipse(0, 0, 1, 3.3, 0, 2.4, 2.4), true)
    check("circle against a polygon side", G.circlePolygon(0, 0, 1, { { 0.5, -1 }, { 2, -1 }, { 2, 1 }, { 0.5, 1 } }), true)
    check("circle apart from polygon", G.circlePolygon(0, 0, 1, { { 3, -1 }, { 4, -1 }, { 4, 1 }, { 3, 1 } }), false)
    check("circle in polygon", G.circlePolygon(0.5, 0.5, 0.1, square), true)
    check("circle over a corner of a square", G.circleRegularPolygon(0, 0, 2, 5, 0, 4, 4, 0), true)
    check("circle apart from a square", G.circleRegularPolygon(0, 0, 2, 10, 0, 4, 4, 0), false)
    check("circle inside a square", G.circleRegularPolygon(5, 0, 1, 5, 0, 4, 4, 0), true)
    check("a tiny circle is a point", G.circleRegularPolygon(5, 0, 0.5, 5, 0, 4, 4, 0), true)
    check("a tiny circle outside is not", G.circleRegularPolygon(0, 0, 0.5, 5, 0, 4, 4, 0), false)
    -- line
    check("line through polygon", G.linePolygon(0, 5, 10, 5, 0, { { 4, 4 }, { 6, 4 }, { 6, 6 }, { 4, 6 } }), true)
    check("line past polygon", G.linePolygon(0, 5, 10, 5, 0, { { 4, 8 }, { 6, 8 }, { 6, 9 }, { 4, 9 } }), false)
    check("line through circle", G.lineCircle(0, 0, 10, 0, 0, 5, 2, 3), true)
    check("line past circle", G.lineCircle(0, 0, 10, 0, 0, 5, 5, 3), false)
    check("wide line reaches circle", G.lineCircle(0, 0, 10, 0, 8, 5, 5, 2), true)
    check("line through ellipse", G.lineEllipse(0, -5, 0, 5, 0, 0, 0, 1, 1), true)
    check("line past ellipse", G.lineEllipse(5, -5, 5, 5, 0, 0, 0, 2, 2), false)
    check("lines crossing", G.lineLine(0, 0, 10, 10, 0, 0, 10, 10, 0, 0), true)
    check("lines parallel", G.lineLine(0, 0, 10, 0, 0, 0, 5, 10, 5, 0), false)
    check("lines on one line, overlapping", G.lineLine(0, 0, 10, 0, 0, 5, 0, 15, 0, 0), true)
    check("lines on one line, apart", G.lineLine(0, 0, 4, 0, 0, 6, 0, 10, 0, 0), false)
    check("lines that do not reach", G.lineLine(0, 0, 4, 4, 0, 10, 0, 6, 4, 0), false)
    check("wide line meets a thin one", G.lineLine(0, 0, 10, 0, 4, 5, 1, 5, 5, 0), true)
    check("wide line misses a thin one", G.lineLine(0, 0, 10, 0, 4, 5, 3, 5, 5, 0), false)
    check("wide lines", G.lineLine(0, 0, 10, 0, 4, 5, 1, 5, 9, 4), true)
    check("line through a square", G.lineRegularPolygon(0, 0, 20, 0, 0, 10, 0, 2, 4, 0), true)
    check("line past a square", G.lineRegularPolygon(0, 10, 20, 10, 0, 10, 0, 4, 4, 0), false)
    -- polygon
    check("polygons overlapping", G.polygonPolygon(square, { { 0.5, 0.5 }, { 2, 0.5 }, { 2, 2 }, { 0.5, 2 } }), true)
    check("polygons apart", G.polygonPolygon(square, { { 3, 3 }, { 4, 3 }, { 4, 4 }, { 3, 4 } }), false)
    check("polygons at negative coordinates", G.polygonPolygon(negative, { { -2, -2 }, { 0, -2 }, { 0, 0 }, { -2, 0 } }), true)
    check("polygon with an ellipse", G.polygonEllipse({ { 0, 0 }, { 2, 0 }, { 2, 2 }, { 0, 2 } }, 3, 1, 1.5, 1), true)
    check("polygon away from an ellipse", G.polygonEllipse(square, 6, 1, 1.5, 1), false)
    check("polygon with a regular polygon", G.polygonRegularPolygon(square, 1, 0.5, 1, 4, 0), true)
    check("polygon away from a regular polygon", G.polygonRegularPolygon(square, 10, 10, 1, 4, 0), false)
    check("a polygon with one corner is nothing", G.pointPolygon(0, 0, { { 0, 0 } }), false)
    -- objects
    check("object distance", G.objectDistance({ x = 0, y = 0 }, { position = { x = 3, y = 4, z = 0 } }), 5)
    check("object distance squared", G.objectDistanceSq({ x = 0, y = 0 }, { x = 3, y = 4 }), 25)
    check("object delta angle", G.objectDeltaAngle({ x = 0, y = 0 }, { x = 0, y = 1 }), 90)
  )lua");
  CHECK_MESSAGE(log == Lines{"ok"}, join(log));
}

TEST_CASE("geometry: thin lines against an exact test, ends and points included") {
  // Every pair of segments between points of a small grid (each a point too when its ends meet): crossings, shared ends,
  // an end on the other segment, overlaps on one line, and misses. The reference decides by the signs of cross products, which
  // are exact for these integers.
  const Lines log = run(R"lua(
    local G = require("@std/geometry")
    local function orient(ax, ay, bx, by, cx, cy)
      local v = (bx - ax) * (cy - ay) - (by - ay) * (cx - ax)
      return if v > 0 then 1 elseif v < 0 then -1 else 0
    end
    -- p, on the line through a and b, within the segment's box
    local function within(ax, ay, bx, by, px, py)
      return math.min(ax, bx) <= px and px <= math.max(ax, bx) and math.min(ay, by) <= py and py <= math.max(ay, by)
    end
    local function touches(ax1, ay1, ax2, ay2, bx1, by1, bx2, by2)
      local o1, o2 = orient(ax1, ay1, ax2, ay2, bx1, by1), orient(ax1, ay1, ax2, ay2, bx2, by2)
      local o3, o4 = orient(bx1, by1, bx2, by2, ax1, ay1), orient(bx1, by1, bx2, by2, ax2, ay2)
      if o1 ~= o2 and o3 ~= o4 then return true end
      return (o1 == 0 and within(ax1, ay1, ax2, ay2, bx1, by1)) or (o2 == 0 and within(ax1, ay1, ax2, ay2, bx2, by2))
        or (o3 == 0 and within(bx1, by1, bx2, by2, ax1, ay1)) or (o4 == 0 and within(bx1, by1, bx2, by2, ax2, ay2))
    end

    local values = { 0, 1, 3, 7 }
    local points = {}
    for _, x in ipairs(values) do for _, y in ipairs(values) do points[#points + 1] = { x, y } end end
    local segments = {}
    for _, p in ipairs(points) do for _, q in ipairs(points) do segments[#segments + 1] = { p[1], p[2], q[1], q[2] } end end

    local pairsTested, misses, touching = 0, 0, 0
    for _, a in ipairs(segments) do
      for _, b in ipairs(segments) do
        local want = touches(a[1], a[2], a[3], a[4], b[1], b[2], b[3], b[4])
        local got = G.lineLine(a[1], a[2], a[3], a[4], 0, b[1], b[2], b[3], b[4], 0)
        pairsTested += 1
        if want then touching += 1 end
        if got ~= want then
          misses += 1
          if misses <= 5 then
            print(string.format("(%g,%g)-(%g,%g) and (%g,%g)-(%g,%g): got %s", a[1], a[2], a[3], a[4], b[1], b[2], b[3], b[4], tostring(got)))
          end
        end
      end
    end
    check("pairs tested", pairsTested, 65536)
    check("some touch and some do not", touching > 10000 and touching < 60000, true)
    check("pairs decided wrongly", misses, 0)
  )lua");
  CHECK_MESSAGE(log == Lines{"ok"}, join(log));
}
