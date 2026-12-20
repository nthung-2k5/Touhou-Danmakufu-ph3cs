// A Luau task as the owner of other tasks (task.current() given to task.spawnFor or task.setOwner): what belongs to it ends once it
// has ended, however it ended. Pure task runtime, so it runs here without an engine. managed/Danmakufu.Host.Tests/TaskOwnerTests.cs
// checks the same for C#'s TaskHandle.Current.
#include <doctest/doctest.h>

#include "ScriptLuau/LuauRuntime.hpp"
#include "TestSupport.hpp"

using namespace danmakufu;

namespace {
using Lines = Vec<String>;

struct OwnerHarness {
  TempDir dir;
  LuauRuntime runtime{dir.path(), FileAccessLevel::SANDBOX, {path_t{DNH_TEST_STDLIB_DIR}}};
  Lines log;
  Lines warnings;
  LuauScript *script{nullptr};

  // `body` is the main loop; Signal is in scope, and count(name) is a task body that prints "<name> <n>" once a frame for ever.
  explicit OwnerHarness(const Str body) {
    runtime.setPrintHandler([this](const bool warning, const String &text) { (warning ? warnings : log).push_back(text); });
    const String source = String{R"lua(
      local Signal = require("@std/signal")
      local function count(name)
        local n = 0
        while true do
          n += 1
          print(name .. " " .. n)
          yield()
        end
      end
      return {
        mainLoop = function()
    )lua"} + String{body} + R"lua(
        end,
      }
    )lua";
    script = runtime.loadSource("owner.lua", source);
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

TEST_CASE("task owner: a task that belongs to the running task ends once that one has run to its end") {
  OwnerHarness h(R"lua(
    local child
    task.spawn(function()
      child = task.spawnFor(task.current(), count, "child")
      task.wait(3)
      print("parent done")
    end)
    task.wait(10)
    print("child done " .. tostring(child:isDone()))
  )lua");
  h.tick(12);
  // the child runs at once (frame 1), then on 2 and 3; the parent, before it in the order, ends on frame 4 before the child comes up
  const Lines want{"child 1", "child 2", "child 3", "parent done", "child done true"};
  CHECK_MESSAGE(h.log == want, h.joined());
}

TEST_CASE("task owner: it also ends when the running task is cancelled or its own owner goes") {
  OwnerHarness h(R"lua(
    local function parent(name)
      task.spawnFor(task.current(), count, name)
      while true do yield() end
    end
    local a = task.spawn(parent, "a")
    local outer = task.spawn(function() while true do yield() end end)
    task.spawnFor(outer, parent, "b") -- b's parent belongs to another task
    task.wait(4)
    a:cancel()
    outer:cancel()
    task.wait(3)
    print("end")
  )lua");
  h.tick(10);
  // the parents and the children all start at once, on frame 1; the main loop cancels on frame 5, before the others come up
  const Lines want{"a 1", "b 1", "a 2", "b 2", "a 3", "b 3", "a 4", "b 4", "end"};
  CHECK_MESSAGE(h.log == want, h.joined());
}

TEST_CASE("task owner: what a task that belongs to it spawns belongs to it too") {
  OwnerHarness h(R"lua(
    task.spawn(function()
      task.spawnFor(task.current(), function()
        task.spawn(count, "grandchild") -- no owner given: the child's, the parent
      end)                              -- the child ends at once; the grandchild goes on until the parent ends
      task.wait(4)
    end)
    task.wait(10)
    print("end")
  )lua");
  h.tick(12);
  const Lines want{"grandchild 1", "grandchild 2", "grandchild 3", "grandchild 4", "end"}; // frames 1 to 4; the parent ends on 5
  CHECK_MESSAGE(h.log == want, h.joined());
}

TEST_CASE("task owner: spawnFor(nil) is nothing even inside a task that belongs to something, and so is what it spawns") {
  OwnerHarness h(R"lua(
    local boss = task.spawn(function() while true do yield() end end)
    local inherited, free
    task.spawnFor(boss, function()
      inherited = task.spawn(count, "inherited")   -- the boss's, like the attack
      free = task.spawnFor(nil, function()          -- nothing's
        task.spawn(count, "grandchild")            -- no owner given: the popup's, which is nothing
        count("free")
      end)
      while true do yield() end
    end)
    task.wait(3)
    boss:cancel()
    task.wait(2)
    print("inherited done " .. tostring(inherited:isDone()) .. ", free done " .. tostring(free:isDone()))
  )lua");
  h.tick(6);
  // the attack and its tasks all start on frame 1 (the grandchild inside the popup's first step, before "free 1"); from frame 2
  // they run in the order they were started; the main loop cancels the boss on frame 4, before the inherited task comes up, and
  // reports on frame 6, before the two that go on come up that frame
  const Lines want{"inherited 1", "grandchild 1", "free 1", "inherited 2", "free 2", "grandchild 2", "inherited 3", "free 3",
                   "grandchild 3", "free 4", "grandchild 4", "free 5", "grandchild 5", "inherited done true, free done false",
                   "free 6", "grandchild 6"};
  CHECK_MESSAGE(h.log == want, h.joined());
}

TEST_CASE("task owner: setOwner hands the running task to another task, and a signal connection can belong to one") {
  OwnerHarness h(R"lua(
    local hit = Signal.new()
    local calls = 0
    local steps = 0
    local holder = task.spawn(function()
      hit:connect(function() calls += 1 end, task.current())
      task.wait(3)
    end)
    task.spawn(function()
      task.setOwner(holder)
      while true do steps += 1 yield() end
    end)
    task.wait(2)
    hit:fire()
    task.wait(4)
    hit:fire()
    print("calls " .. calls .. " listeners " .. hit:listenerCount() .. " steps " .. steps)

    task.spawn(function()
      task.setOwner(holder) -- already done: ends right here
      print("never")
    end)
    task.wait(2)
  )lua");
  h.tick(12);
  // holder runs from frame 1 and ends on frame 4; the other task runs on frames 1 to 3 (both start at once)
  const Lines want{"calls 1 listeners 0 steps 3"};
  CHECK_MESSAGE(h.log == want, h.joined());
}

TEST_CASE("task owner: mistakes are errors") {
  OwnerHarness h(R"lua(
    local function says(f, text)
      local ok, err = pcall(f)
      print(tostring(not ok and string.find(err, text, 1, true) ~= nil))
    end
    says(function() task.setOwner(task.current()) end, "cannot belong to itself")
    says(function() task.spawnFor("boss", function() end) end, "object number or task")
  )lua");
  h.tick(2);
  const Lines want{"true", "true"};
  CHECK_MESSAGE(h.log == want, h.joined());
}

// ---- asking a task to stop (handle:requestStop(), like C++'s jthread request_stop); managed/Danmakufu.Host.Tests/StopRequestTests.cs
// checks the same for C#

TEST_CASE("stop request: nothing is cut off, the task reads it and ends in its own way; one that never looks goes on") {
  OwnerHarness h(R"lua(
    local attack = task.spawn(function()
      local self = task.current()
      while not self:stopRequested() do
        print("shot")
        yield()
      end
      print("wind down")
      task.wait(2)
      print("done")
    end)
    local forever = task.spawn(function() while true do yield() end end)
    task.wait(3) -- attack runs on frames 1 (at once) to 3
    attack:requestStop()
    forever:requestStop()
    print("asked " .. tostring(attack:stopRequested()) .. " " .. tostring(attack:isDone()))
    task.wait(5)
    print("attack " .. tostring(attack:isDone()) .. ", forever " .. tostring(forever:isDone()))
    forever:cancel()
  )lua");
  h.tick(10);
  const Lines want{"shot", "shot", "shot", "asked true false", "wind down", "done", "attack true, forever false"};
  CHECK_MESSAGE(h.log == want, h.joined());
}

TEST_CASE("stop request: whenStopRequested wakes a sleeping task, and is done once the task ends unasked") {
  OwnerHarness h(R"lua(
    local Flow = require("@std/flow")
    local frame = 0
    task.spawn(function() while true do frame += 1 yield() end end)
    local sleeper = task.spawn(function()
      Flow.race(100, task.current():whenStopRequested())
      print("woke " .. frame)
    end)
    local brief = task.spawn(function() task.wait(2) end)
    task.spawn(function()
      Flow.await(brief:whenStopRequested())
      print("brief over " .. frame)
    end)
    task.wait(4)
    sleeper:requestStop()
    task.wait(4)
  )lua");
  h.tick(10);
  const Lines want{"brief over 3", "woke 5"}; // (the frame counter now starts on frame 1 too)
  CHECK_MESSAGE(h.log == want, h.joined());
}

TEST_CASE("stop request: a repeating tween asked to stop finishes the round it is on") {
  OwnerHarness h(R"lua(
    local Tween = require("@std/tween")
    local values = {}
    local pulse = Tween.value(0, 10, 4, function(v) values[#values + 1] = v end, { repeats = -1, yoyo = true })
    task.wait(6) -- the pulse runs on frames 2 .. 6: 2.5 5 7.5 10, then 7.5
    pulse:requestStop()
    task.wait(10)
    print(table.concat(values, " ") .. " / " .. tostring(pulse:isDone()))
  )lua");
  h.tick(20);
  const Lines want{"2.5 5 7.5 10 7.5 5 2.5 0 / true"};
  CHECK_MESSAGE(h.log == want, h.joined());
}
