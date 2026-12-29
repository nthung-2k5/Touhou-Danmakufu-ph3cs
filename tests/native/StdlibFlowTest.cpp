// @std/flow and @std/signal of the bundled Luau library: waiting for frames, tasks, signals and conditions, and racing them. Pure
// Luau over the task runtime, so they run here without an engine.
#include <doctest/doctest.h>

#include "ScriptLuau/LuauRuntime.hpp"
#include "TestSupport.hpp"

using namespace danmakufu;

namespace {
using Lines = Vec<String>;

struct FlowHarness {
  TempDir dir;
  LuauRuntime runtime{dir.path(), FileAccessLevel::SANDBOX, {path_t{DNH_TEST_STDLIB_DIR}}};
  Lines log;
  Lines warnings;
  LuauScript *script{nullptr};

  // `body` is the main loop; Flow and Signal are in scope, and frame() is the number of the frame being run (from 1: the counter,
  // spawned in initialize, runs once at load and yields before it counts).
  explicit FlowHarness(const Str body) {
    runtime.setPrintHandler([this](const bool warning, const String &text) { (warning ? warnings : log).push_back(text); });
    const String source = String{R"lua(
      local Flow = require("@std/flow")
      local Signal = require("@std/signal")
      local frameNumber = 0
      local function frame() return frameNumber end
      return {
        initialize = function() task.spawn(function() while true do yield() frameNumber = frameNumber + 1 end end) end,
        mainLoop = function()
    )lua"} + String{body} + R"lua(
        end,
      }
    )lua";
    script = runtime.loadSource("flow.lua", source);
    REQUIRE(script != nullptr);
  }

  void tick(const int count) {
    for (int i = 0; i < count; ++i) script->tick();
  }
};
} // namespace

TEST_CASE("flow: await of a number waits that many frames, like task.wait") {
  FlowHarness h(R"lua(
    print("start", frame())
    Flow.await(3)
    print("after 3", frame())
    Flow.await(0)
    print("after 0", frame())
  )lua");
  h.tick(5);
  CHECK_MESSAGE((h.log == Lines{"start\t1", "after 3\t4", "after 0\t4"}), joinedLines(h.log));
}

TEST_CASE("flow: await of a task waits until it has ended") {
  FlowHarness h(R"lua(
    local child = task.spawn(function() task.wait(2) print("child done", frame()) end)
    Flow.await(child)
    print("awaited", frame())
  )lua");
  h.tick(6);
  // the child runs at once on frame 1 and ends on frame 3; the main loop runs before it in a frame, so it sees that on frame 4
  CHECK_MESSAGE((h.log == Lines{"child done\t3", "awaited\t4"}), joinedLines(h.log));
}

TEST_CASE("flow: await of a condition checks it now, then once a frame") {
  FlowHarness h(R"lua(
    Flow.await(function() return true end)
    print("at once", frame())
    Flow.await(function() return frame() >= 3 end)
    print("condition", frame())
    Flow.waitUntil(function() return frame() >= 5 end)
    print("waitUntil", frame())
  )lua");
  h.tick(6);
  CHECK_MESSAGE((h.log == Lines{"at once\t1", "condition\t3", "waitUntil\t5"}), joinedLines(h.log));
}

TEST_CASE("flow: await of a signal returns the values of its next fire") {
  FlowHarness h(R"lua(
    local hit = Signal.new()
    hit:fire("too early") -- before anyone waits: not seen
    task.spawn(function() task.wait(2) hit:fire("bullet", 7) end)
    local what, n = Flow.await(hit)
    print(what, n, frame(), hit:listenerCount())
  )lua");
  h.tick(5);
  // fired on frame 3 by a task that runs after the main loop (from frame 2), so the main loop sees it on frame 4
  CHECK_MESSAGE((h.log == Lines{"bullet\t7\t4\t0"}), joinedLines(h.log));
}

TEST_CASE("flow: race returns the first to end, the earlier listed on a tie, and cancels the tasks that lost") {
  FlowHarness h(R"lua(
    local slow = task.spawn(function() while true do yield() end end)
    local fast = task.spawn(function() task.wait(2) end)
    local which = Flow.race(slow, fast, 100)
    print("winner", which, frame())
    yield() -- the cancelled task ends when it next comes up, after this one
    yield()
    print("slow cancelled", slow:isDone())

    local tie = Flow.race(1, 1)
    print("tie", tie)

    -- A spawned task runs at once, up to its first wait: one that fired straight away would fire before the race listens
    local fired = Signal.new()
    task.spawn(function() yield() fired:fire("x") end)
    local index, value = Flow.race(50, fired)
    print("signal", index, value, fired:listenerCount())
  )lua");
  h.tick(10);
  CHECK_MESSAGE((h.log == Lines{"winner\t2\t4", "slow cancelled\ttrue", "tie\t1", "signal\t2\tx\t0"}), joinedLines(h.log)); // fast ends on frame 3
}

TEST_CASE("flow: a task cancelled while it waits for a signal leaves no listener behind") {
  FlowHarness h(R"lua(
    local never = Signal.new()
    for _ = 1, 100 do
      local waiting = task.spawn(function() Flow.await(never) end)
      waiting:cancel()
      yield()
    end
    print("few kept", #never._connections <= 17)
    yield()
    print("listeners", never:listenerCount())
    task.spawn(function() Flow.await(never) end)
    print("one waiting", never:listenerCount())
  )lua");
  h.tick(105);
  CHECK_MESSAGE((h.log == Lines{"few kept\ttrue", "listeners\t0", "one waiting\t1"}), joinedLines(h.log));
}

TEST_CASE("flow: a signal's stream gives every fire of a frame, in order") {
  FlowHarness h(R"lua(
    local s = Signal.new()
    local reader = task.spawn(function()
      local fires = s:stream()
      while true do
        local a, b = Flow.await(fires)
        print(a, b, frame())
      end
    end)
    s:fire(1, nil)
    s:fire(nil, 2)
    yield()
    yield()
    s:fire(3)
    yield()
    reader:cancel()
    yield()
    yield()
    print("listeners", s:listenerCount())

    local kept = s:stream()
    s:fire("x")
    print("race", Flow.race(kept, 5))
    s:fire("y")
    print("count", kept:count())
    kept:close()
    print("closed", kept:count(), s:listenerCount())
  )lua");
  h.tick(10);
  CHECK_MESSAGE(
    (h.log == Lines{"1\tnil\t2", "nil\t2\t2", "3\tnil\t3", "listeners\t0", "race\t1\tx", "count\t1", "closed\t0\t0"}),
    joinedLines(h.log)
  );
}

TEST_CASE("flow: all waits for every one of them") {
  FlowHarness h(R"lua(
    Flow.all(2, task.spawn(function() task.wait(4) end), function() return frame() >= 3 end)
    print("all", frame())
    Flow.all()
    print("none", frame())
  )lua");
  h.tick(8);
  CHECK_MESSAGE((h.log == Lines{"all\t6", "none\t6"}), joinedLines(h.log)); // the task ends on frame 5, seen on 6
}

TEST_CASE("flow: something that cannot be waited for is an error naming it") {
  FlowHarness h(R"lua(
    local ok, err = pcall(Flow.await, "soon")
    print(ok, string.find(err, "not something to wait for: string", 1, true) ~= nil)
  )lua");
  h.tick(1);
  CHECK_MESSAGE((h.log == Lines{"false\ttrue"}), joinedLines(h.log));
}

TEST_CASE("signal: listeners run in order, can disconnect, run once, and a failing one does not stop the others") {
  FlowHarness h(R"lua(
    local s = Signal.new()
    local a = s:connect(function(v) print("a", v) end)
    s:connect(function() error("boom") end)
    s:once(function(v) print("once", v) end)
    s:connect(function(v) print("c", v) end)
    s:fire(1)
    a:disconnect()
    s:fire(2)
    print("listeners", s:listenerCount())
  )lua");
  h.tick(1);
  CHECK_MESSAGE((h.log == Lines{"a\t1", "once\t1", "c\t1", "c\t2", "listeners\t2"}), joinedLines(h.log));
  REQUIRE(h.warnings.size() == 2);
  CHECK(h.warnings[0].find("boom") != String::npos);
}

TEST_CASE("signal: a listener connected during a fire first hears the next one; an owner's deletion ends its connection") {
  FlowHarness h(R"lua(
    local s = Signal.new()
    s:connect(function() s:connect(function(v) print("late", v) end) end)
    s:fire(1)
    s:fire(2)

    local owner = { isDeleted = false }
    local t = Signal.new()
    t:connect(function(v) print("owned", v) end, owner)
    t:fire(1)
    owner.isDeleted = true
    t:fire(2)
    print("left", t:listenerCount())
  )lua");
  h.tick(1);
  CHECK_MESSAGE((h.log == Lines{"late\t2", "owned\t1", "left\t0"}), joinedLines(h.log));
}
