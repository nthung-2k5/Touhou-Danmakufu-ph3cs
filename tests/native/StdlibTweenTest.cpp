// @std/tween and @std/ease of the bundled Luau library: the frames a tween sets its values on, its options, and the curves. Value
// tweens are pure Luau over the task runtime, so they run here without an engine (object tweens: tests/scene/TweenCheck.lua).
//
// The frame numbers are the contract both languages keep (managed/Danmakufu.Host.Tests/TweenTests.cs checks the same cases):
//   play 0 -> 10 in 5 frames, started on frame 1          2, 4, 6, 8, 10 on frames 1 .. 5; the code after it runs on frame 5
//   value (a task of its own), started on frame 1         2, 4, 6, 8, 10 on frames 2 .. 6; a task awaiting it goes on on frame 7
//   delay 2                                               the first step 2 frames later
//   repeats 1                                             2 .. 10, then 2 .. 10 again, from the next frame
//   repeats 1, yoyo                                       2 .. 10, then 8, 6, 4, 2, 0
//   0 frames                                              the target at once
#include <doctest/doctest.h>

#include "ScriptLuau/LuauRuntime.hpp"
#include "TestSupport.hpp"

using namespace danmakufu;

namespace {
using Lines = Vec<String>;

struct TweenHarness {
  TempDir dir;
  LuauRuntime runtime{dir.path(), FileAccessLevel::SANDBOX, {path_t{DNH_TEST_STDLIB_DIR}}};
  Lines log;
  Lines warnings;
  LuauScript *script{nullptr};

  // `body` is the main loop; Tween, Ease, Flow and Types are in scope, frame() is the number of the frame being run (from 1), and
  // put(v) prints "<v> <frame>".
  explicit TweenHarness(const Str body) {
    runtime.setPrintHandler([this](const bool warning, const String &text) { (warning ? warnings : log).push_back(text); });
    const String source = String{R"lua(
      local Tween = require("@std/tween")
      local Ease = require("@std/ease")
      local Flow = require("@std/flow")
      local Types = require("@std/types")
      local frameNumber = 0
      local function frame() return frameNumber end
      local function show(v)
        if type(v) ~= "table" then return tostring(v) end
        local keys = {}
        for key in pairs(v) do keys[#keys + 1] = key end
        table.sort(keys)
        local parts = {}
        for _, key in ipairs(keys) do parts[#parts + 1] = key .. "=" .. tostring(v[key]) end
        return table.concat(parts, ",")
      end
      local function put(v) print(show(v) .. " " .. frame()) end
      return {
        initialize = function() task.spawn(function() while true do yield() frameNumber = frameNumber + 1 end end) end,
        mainLoop = function()
    )lua"} + String{body} + R"lua(
        end,
      }
    )lua";
    script = runtime.loadSource("tween.lua", source);
    REQUIRE(script != nullptr);
  }

  [[nodiscard]] String joined() const {
    String all;
    for (const String &line : log) all += line + " | ";
    return all;
  }

  void tick(const int count) {
    for (int i = 0; i < count; ++i) script->tick();
  }
};
} // namespace

TEST_CASE("tween: play steps in the running task, from the frame it is called") {
  TweenHarness h(R"lua(
    Tween.playValue(0, 10, 5, put)
    print("after " .. frame())
  )lua");
  h.tick(7);
  const Lines want{"2 1", "4 2", "6 3", "8 4", "10 5", "after 5"};
  CHECK_MESSAGE(h.log == want, h.joined());
  CHECK(h.warnings.empty());
}

TEST_CASE("tween: value is a task of its own that makes its first step at once") {
  TweenHarness h(R"lua(
    local t = Tween.value(0, 10, 5, put)
    Flow.await(t)
    print("awaited " .. frame())
  )lua");
  h.tick(8);
  const Lines want{"2 1", "4 2", "6 3", "8 4", "10 5", "awaited 6"}; // its first step at once, as a yielded tween's
  CHECK_MESSAGE(h.log == want, h.joined());
}

TEST_CASE("tween: delay, repeats and yoyo") {
  TweenHarness h(R"lua(
    Tween.playValue(0, 10, 5, put, { delay = 2 })
    print("-")
    Tween.playValue(0, 10, 2, put, { repeats = 1 })
    print("-")
    Tween.playValue(0, 10, 5, put, { repeats = 1, yoyo = true })
  )lua");
  h.tick(30);
  const Lines want{"2 3", "4 4", "6 5", "8 6", "10 7", "-", "5 7", "10 8", "5 9", "10 10", "-",
                       "2 10", "4 11", "6 12", "8 13", "10 14", "8 15", "6 16", "4 17", "2 18", "0 19"};
  CHECK_MESSAGE(h.log == want, h.joined());
}

TEST_CASE("tween: zero frames sets the target at once; repeats -1 goes on until cancelled, leaving the value where it is") {
  TweenHarness h(R"lua(
    Tween.playValue(0, 10, 0, put)
    local last
    local forever = Tween.value(0, 4, 2, function(v) last = v end, { repeats = -1, yoyo = true })
    task.wait(6)
    forever:cancel()
    local stopped = last
    task.wait(3)
    print("stopped " .. tostring(stopped) .. " " .. tostring(last))
  )lua");
  h.tick(12);
  const Lines want{"10 1", "stopped 4 4"}; // the endless one went 2 4 2 0 2 4 on frames 1 to 6, and stays at 4
  CHECK_MESSAGE(h.log == want, h.joined());
}

TEST_CASE("tween: the curve bends the steps, the end points stay exact, tables blend by their parts") {
  TweenHarness h(R"lua(
    Tween.playValue(0, 100, 4, put, { ease = Ease.inQuad })
    Tween.playValue(0, 1, 2, put, { ease = 3 }) -- an Enums.LerpType: Accelerate, the same curve
    Tween.playValue(Types.vec3(0, 0, 0), Types.vec3(4, 8, 0), 2, put)
    Tween.playValue(Types.rgb(0, 0, 0), Types.rgb(255, 3, 100), 2, put) -- colours round to bytes, half to even
    Tween.playValue(Types.rgba(0, 0, 0, 255), Types.rgb(10, 10, 10), 2, put) -- parts the target does not name stay
    Tween.playValue(0, 1, 3, put, { ease = function(t) return t * 2 end }) -- anything that bends t; past 1 too
    Tween.playValue(0, 7, 2, put, { whole = true })
  )lua");
  h.tick(20);
  const Lines want{"6.25 1", "25 2", "56.25 3", "100 4", "0.25 4", "1 5", "x=2,y=4,z=0 5", "x=4,y=8,z=0 6",
                       "b=50,g=2,r=128 6", "b=100,g=3,r=255 7", "a=255,b=5,g=5,r=5 7", "a=255,b=10,g=10,r=10 8",
                       "0.6666666666666666 8", "1.3333333333333333 9", "1 10", "4 10", "7 11"};
  CHECK_MESSAGE(h.log == want, h.joined());
}

TEST_CASE("tween: a value tween belongs to what its task belongs to, or to its owner") {
  TweenHarness h(R"lua(
    local owner = { deleted = false }
    function owner:spawn(f) return task.spawn(function() f() end) end
    local seen = 0
    local t = Tween.value(0, 10, 10, function() seen += 1 end, { owner = owner })
    task.wait(3)
    print("ran " .. seen)
    t:cancel()
  )lua");
  h.tick(6);
  const Lines want{"ran 3"}; // frames 1 to 3
  CHECK_MESSAGE(h.log == want, h.joined());
}

TEST_CASE("tween: mistakes are errors at the call") {
  TweenHarness h(R"lua(
    local function says(f, text)
      local ok, err = pcall(f)
      print(tostring(not ok and string.find(err, text, 1, true) ~= nil))
    end
    says(function() Tween.value(0, 1, "soon", print) end, "a number of frames")
    says(function() Tween.value(0, 1, 5, 3) end, "a function to give the values to")
    says(function() Tween.value(0, Types.vec3(1, 1, 1), 5, print) end, "different kinds")
    says(function() Tween.value(0, 1, 5, print, { ease = "fast" }) end, "a function of t or an Enums.LerpType")
    says(function() Tween.to({}, { alpha = 0 }, 5) end, "take an object")
  )lua");
  h.tick(2);
  const Lines want{"true", "true", "true", "true", "true"};
  CHECK_MESSAGE(h.log == want, h.joined());
}

TEST_CASE("ease: every curve starts at 0 and ends at 1, and the LerpType ones are moveTo's") {
  TweenHarness h(R"lua(
    local names = { "linear", "smooth", "smoother" }
    for _, family in { "Quad", "Cubic", "Quart", "Quint", "Sine", "Expo", "Circ", "Back", "Elastic", "Bounce" } do
      for _, kind in { "in", "out", "inOut" } do names[#names + 1] = kind .. family end
    end
    local bad = {}
    for _, name in names do
      local curve = Ease[name]
      if math.abs(curve(0)) > 1e-9 or math.abs(curve(1) - 1) > 1e-9 then bad[#bad + 1] = name end
    end
    print("ends " .. #names .. " " .. table.concat(bad, ","))
    -- the old LERP_* formulas, by number
    local old = {
      [0] = function(x) return x end,
      [1] = function(x) return x * x * (3 - 2 * x) end,
      [2] = function(x) return x * x * x * (x * (x * 6 - 15) + 10) end,
      [3] = function(x) return x * x end,
      [4] = function(x) return 1 - (1 - x) * (1 - x) end,
      [5] = function(x) return x * x * x end,
      [6] = function(x) local inverse = 1 - x return 1 - inverse * inverse * inverse end,
      [7] = function(x) return 1 - math.cos(x * math.pi / 2) end,
      [8] = function(x) return math.sin(x * math.pi / 2) end,
    }
    local differ = 0
    for lerp = 0, 8 do
      for i = 0, 64 do
        if Ease.fromLerp(lerp)(i / 64) ~= old[lerp](i / 64) then differ += 1 end
      end
    end
    print("lerp " .. differ .. " " .. tostring(Ease.fromLerp(99) == Ease.linear))

    -- at the quarters: the LerpType table of tests/native/MathTest.cpp (the engine's) and TweenTests.cs (C#'s), and a few families
    local Enums = require("@std/enums")
    local rows = {
      { Enums.LerpType.Linear, 0.25, 0.5, 0.75 },
      { Enums.LerpType.Smooth, 0.15625, 0.5, 0.84375 },
      { Enums.LerpType.Smoother, 0.103515625, 0.5, 0.896484375 },
      { Enums.LerpType.Accelerate, 0.0625, 0.25, 0.5625 },
      { Enums.LerpType.Decelerate, 0.4375, 0.75, 0.9375 },
      { Enums.LerpType.CubicIn, 0.015625, 0.125, 0.421875 },
      { Enums.LerpType.CubicOut, 0.578125, 0.875, 0.984375 },
      { Enums.LerpType.SineIn, 0.07612046748871326, 0.2928932188134524, 0.6173165676349102 },
      { Enums.LerpType.SineOut, 0.3826834323650898, 0.7071067811865476, 0.9238795325112867 },
      { Ease.inOutQuad, 0.125, 0.5, 0.875 },
      { Ease.outCubic, 0.578125, 0.875, 0.984375 },
      { Ease.inOutSine, 0.14644660940672624, 0.5, 0.8535533905932737 },
      { Ease.outBack, 0.8174096875, 1.0876975, 1.0641365625 },
      { Ease.outBounce, 0.47265625, 0.765625, 0.97265625 },
      { Ease.inOutExpo, 0.015625, 0.5, 0.984375 },
    }
    local off = 0
    for _, row in rows do
      local curve = if type(row[1]) == "number" then Ease.fromLerp(row[1]) else row[1]
      for i, x in { 0.25, 0.5, 0.75 } do
        if math.abs(curve(x) - row[i + 1]) > 1e-12 then off += 1 end
      end
    end
    print("quarters off " .. off)
  )lua");
  h.tick(2);
  const Lines want{"ends 33 ", "lerp 0 true", "quarters off 0"};
  CHECK_MESSAGE(h.log == want, h.joined());
}
