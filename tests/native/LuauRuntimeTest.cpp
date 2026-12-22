#include <doctest/doctest.h>

#include "ScriptCore/ScriptHeader.hpp"
#include "ScriptLuau/LuauCatalog.hpp"
#include "ScriptLuau/LuauRuntime.hpp"
#include "TestSupport.hpp"

#include <set>

using namespace danmakufu;

namespace {
using Lines = Vec<String>;

// A runtime on a scratch game folder whose print output is collected.
struct Harness {
  TempDir dir;
  LuauRuntime runtime;
  Lines log;
  Lines warnings;

  explicit Harness(const FileAccessLevel level = FileAccessLevel::SANDBOX) : runtime{dir.path(), level} {
    runtime.setPrintHandler([this](const bool warning, const String &text) { (warning ? warnings : log).push_back(text); });
  }

  LuauScript *load(const Str source, const String &directory = {}) { return runtime.loadSource("test.lua", source, directory); }

  static void tick(LuauScript *script, const int count = 1) {
    for (int i = 0; i < count; ++i) script->tick();
  }

  void put(const String &relative, const Str text) {
    writeFile(dir / relative, Vec<byte>(text.begin(), text.end()));
  }
};

String bytesToString(const Vec<byte> &bytes) { return {reinterpret_cast<const char *>(bytes.data()), bytes.size()}; }
} // namespace

// ---- tasks: the cases of the managed TaskManagerTests, in Luau ----

TEST_CASE("luau: initialize runs at once, the main loop on the first frame, both with the script table") {
  Harness h;
  LuauScript *script = h.load(R"lua(
    return {
      initialize = function(self) self.n = 5 print("init") end,
      mainLoop = function(self) print("main", self.n) end,
    }
  )lua");
  REQUIRE(script != nullptr);
  CHECK_MESSAGE((h.log == Lines{"init"}), joinedLines(h.log));
  CHECK(script->running()); // the main loop is queued

  Harness::tick(script);
  CHECK_MESSAGE((h.log == Lines{"init", "main\t5"}), joinedLines(h.log));
}

TEST_CASE("luau: a task advances once per frame and the script is over when none is left") {
  Harness h;
  LuauScript *script = h.load(R"lua(
    return { mainLoop = function() print("a") yield() print("b") end }
  )lua");
  REQUIRE(script != nullptr);

  Harness::tick(script);
  CHECK_MESSAGE((h.log == Lines{"a"}), joinedLines(h.log));
  CHECK(script->running());

  Harness::tick(script);
  CHECK_MESSAGE((h.log == Lines{"a", "b"}), joinedLines(h.log));
  CHECK_FALSE(script->running());
}

TEST_CASE("luau: tasks run in the order they were started, every frame") {
  Harness h;
  LuauScript *script = h.load(R"lua(
    local function record(name)
      return function() for i = 0, 1 do print(name .. i) yield() end end
    end
    return {
      initialize = function() task.spawn(record("a")) task.spawn(record("b")) end,
      mainLoop = record("main"),
    }
  )lua");
  REQUIRE(script != nullptr);

  Harness::tick(script, 2);
  // what initialize spawns runs at once, at load; the main loop is queued once initialize has returned, so it comes after them (as
  // in the managed host)
  CHECK_MESSAGE((h.log == Lines{"a0", "b0", "a1", "b1", "main0", "main1"}), joinedLines(h.log));
}

TEST_CASE("luau: a task spawned by a task runs at once up to its first wait, then takes its turn from the next frame") {
  Harness h;
  LuauScript *script = h.load(R"lua(
    local older
    return {
      initialize = function()
        older = task.spawn(function() for i = 0, 2 do print("older" .. i) yield() end end) -- at once, at load (before the main loop)
      end,
      mainLoop = function()
        print("spawner")
        task.spawn(function() for i = 0, 2 do print("child" .. i) yield() end end)
        print("spawner after the call") -- the child has run up to its first wait by now, as a task call of the original
        yield()
        print("spawner again")
        yield()
      end,
    }
  )lua");
  REQUIRE(script != nullptr);

  Harness::tick(script);
  // the child is not resumed a second time in the frame it started in
  CHECK_MESSAGE((h.log == Lines{"older0", "older1", "spawner", "child0", "spawner after the call"}), joinedLines(h.log));

  h.log.clear();
  Harness::tick(script);
  // from now on after the tasks that were there before it
  CHECK_MESSAGE((h.log == Lines{"older2", "spawner again", "child1"}), joinedLines(h.log));
}

TEST_CASE("luau: a spawned task that fails at once does not take the spawner down") {
  Harness h;
  LuauScript *script = h.load(R"lua(
    return { mainLoop = function()
      local failed = task.spawn(function() error("on purpose") end)
      print("spawner goes on, the other done:", failed:isDone())
      local quick = task.spawn(function() end)
      print("one that ends at once is done:", quick:isDone())
      yield()
    end }
  )lua");
  REQUIRE(script != nullptr);

  Harness::tick(script, 2);
  CHECK_MESSAGE((h.log == Lines{"spawner goes on, the other done:\ttrue", "one that ends at once is done:\ttrue"}), joinedLines(h.log));
}

TEST_CASE("luau: a task can pass arguments to what it spawns") {
  Harness h;
  LuauScript *script = h.load(R"lua(
    return { mainLoop = function() task.spawn(function(a, b) print(a + b) end, 2, 3) yield() end }
  )lua");
  REQUIRE(script != nullptr);

  Harness::tick(script, 2);
  CHECK_MESSAGE((h.log == Lines{"5"}), joinedLines(h.log));
}

TEST_CASE("luau: a function that waits is called like any other, however deep") {
  Harness h;
  LuauScript *script = h.load(R"lua(
    local function inner() print("inner0") yield() print("inner1") yield() end
    local function outer() print("outer-before") inner() print("outer-after") end
    return { mainLoop = function() outer() print("done") yield() end }
  )lua");
  REQUIRE(script != nullptr);

  Harness::tick(script);
  CHECK_MESSAGE((h.log == Lines{"outer-before", "inner0"}), joinedLines(h.log));
  Harness::tick(script);
  CHECK_MESSAGE((h.log == Lines{"outer-before", "inner0", "inner1"}), joinedLines(h.log));
  Harness::tick(script); // the sub-routine ends and the caller carries on within the same frame
  CHECK_MESSAGE((h.log == Lines{"outer-before", "inner0", "inner1", "outer-after", "done"}), joinedLines(h.log));
}

TEST_CASE("luau: a function that does not wait costs no frame") {
  Harness h;
  LuauScript *script = h.load(R"lua(
    local function empty() end
    return { mainLoop = function() empty() print("ran") yield() end }
  )lua");
  REQUIRE(script != nullptr);

  Harness::tick(script);
  CHECK_MESSAGE((h.log == Lines{"ran"}), joinedLines(h.log));
}

TEST_CASE("luau: task.wait(n) lets n frames pass") {
  Harness h;
  LuauScript *script = h.load(R"lua(
    return { mainLoop = function() print("start") task.wait(3) print("end") end }
  )lua");
  REQUIRE(script != nullptr);

  Harness::tick(script);
  CHECK_MESSAGE((h.log == Lines{"start"}), joinedLines(h.log));
  Harness::tick(script, 2);
  CHECK_MESSAGE((h.log == Lines{"start"}), joinedLines(h.log)); // frames 2 and 3 are the wait
  Harness::tick(script);
  CHECK_MESSAGE((h.log == Lines{"start", "end"}), joinedLines(h.log));
  CHECK_FALSE(script->running());
}

TEST_CASE("luau: waiting for nothing does not wait") {
  Harness h;
  LuauScript *script = h.load(R"lua(
    return { mainLoop = function() task.wait(0) print("a") task.wait(-5) print("b") task.wait(0/0) print("c") yield() end }
  )lua");
  REQUIRE(script != nullptr);

  Harness::tick(script);
  CHECK_MESSAGE((h.log == Lines{"a", "b", "c"}), joinedLines(h.log));
}

TEST_CASE("luau: waiting outside a task is an error") {
  Harness h;
  LuauScript *script = h.load(R"lua(
    return { initialize = function() task.wait(1) end }
  )lua");
  CHECK(script == nullptr);
  CHECK(h.runtime.lastError().find("inside a task") != String::npos);
  CHECK(h.runtime.scriptCount() == 0);
}

TEST_CASE("luau: a task that fails is dropped without stopping the others") {
  Harness h;
  LuauScript *script = h.load(R"lua(
    return {
      initialize = function()
        task.spawn(function() yield() error("boom") end)
        task.spawn(function() for i = 0, 2 do print("ok" .. i) yield() end end)
      end,
    }
  )lua");
  REQUIRE(script != nullptr);

  Harness::tick(script, 2); // (both made their first step at load)
  CHECK_MESSAGE((h.log == Lines{"ok0", "ok1", "ok2"}), joinedLines(h.log));
  CHECK(script->running()); // the healthy task has not been seen to finish yet

  Harness::tick(script);
  CHECK_FALSE(script->running());
}

TEST_CASE("luau: script.close ends every task at the end of the frame") {
  Harness h;
  LuauScript *script = h.load(R"lua(
    return {
      initialize = function() task.spawn(function() for i = 0, 4 do print("other" .. i) yield() end end) end,
      mainLoop = function() print("stop") script.close() yield() print("never") end,
    }
  )lua");
  REQUIRE(script != nullptr);

  Harness::tick(script);
  // (other0 at load) the rest of the frame still runs
  CHECK_MESSAGE((h.log == Lines{"other0", "other1", "stop"}), joinedLines(h.log));
  CHECK_FALSE(script->running());

  Harness::tick(script);
  CHECK_MESSAGE((h.log == Lines{"other0", "other1", "stop"}), joinedLines(h.log));
}

TEST_CASE("luau: a script without a main loop ends when its tasks do") {
  Harness h;
  LuauScript *script = h.load(R"lua(
    return { initialize = function() task.spawn(function() print("only") end) end }
  )lua");
  REQUIRE(script != nullptr);
  CHECK(script->running());

  Harness::tick(script);
  CHECK_MESSAGE((h.log == Lines{"only"}), joinedLines(h.log));
  CHECK_FALSE(script->running());
}

TEST_CASE("luau: unloading a script with tasks still waiting is clean") {
  Harness h;
  LuauScript *script = h.load(R"lua(
    return { mainLoop = function() while true do yield() end end }
  )lua");
  REQUIRE(script != nullptr);
  Harness::tick(script, 3);

  h.runtime.unload(script);
  CHECK(h.runtime.scriptCount() == 0);
}

TEST_CASE("luau: the runtime can be destroyed with scripts and tasks alive") {
  auto harness = std::make_unique<Harness>();
  LuauScript *script = harness->load(R"lua(
    return { mainLoop = function() while true do yield() end end }
  )lua");
  REQUIRE(script != nullptr);
  Harness::tick(script, 2);
  harness.reset(); // must not crash
}

// ---- loading ----

TEST_CASE("luau: a script that does not compile, run or return a table is refused with the reason") {
  Harness h;

  CHECK(h.load("return {") == nullptr);
  CHECK(h.runtime.lastError().find("test.lua") != String::npos); // the chunk name is in the message

  CHECK(h.load("error('at load')") == nullptr);
  CHECK(h.runtime.lastError().find("at load") != String::npos);

  CHECK(h.load("return 5") == nullptr);
  CHECK(h.runtime.lastError().find("must return a table") != String::npos);

  CHECK(h.load("return { initialize = function() error('in init') end }") == nullptr);
  CHECK(h.runtime.lastError().find("in init") != String::npos);

  CHECK(h.runtime.scriptCount() == 0);
}

TEST_CASE("luau: a failure carries a traceback") {
  Harness h;
  CHECK(h.load("local function deep() error('deep error') end\nreturn { initialize = function() deep() end }") == nullptr);

  const String &error = h.runtime.lastError();
  CHECK(error.find("deep error") != String::npos);
  CHECK(error.find("test.lua:1") != String::npos); // the line
}

TEST_CASE("luau: a file loads with its folder, and a byte-order mark is skipped") {
  Harness h;
  h.put("scripts/boss/main.lua", "\xEF\xBB\xBF" "return { initialize = function() print(script.directory(), script.name()) end }");

  LuauScript *script = h.runtime.load("scripts/boss/main.lua");
  REQUIRE(script != nullptr);
  CHECK_MESSAGE((h.log == Lines{"scripts/boss/\tscripts/boss/main.lua"}), joinedLines(h.log));
  CHECK(script->directory() == "scripts/boss/");
}

TEST_CASE("luau: a file outside the game folder, or a missing one, is not loaded") {
  Harness h;
  CHECK(h.runtime.load("missing.lua") == nullptr);
  CHECK(h.runtime.load("../elsewhere.lua") == nullptr);
  CHECK(h.runtime.scriptCount() == 0);
}

// ---- the sandbox ----

TEST_CASE("luau: the standard libraries are there, minus what would break a replay") {
  Harness h;
  LuauScript *script = h.load(R"lua(
    return {
      initialize = function()
        print(type(string.format), type(table.insert), type(math.floor), type(coroutine.wrap), type(utf8.char), type(bit32.band))
        print(tostring(math.random), tostring(math.randomseed))
        print(tostring(os.execute), tostring(os.remove), tostring(io.popen), tostring(loadstring), tostring(dofile))
      end,
    }
  )lua");
  REQUIRE(script != nullptr);

  REQUIRE(h.log.size() == 3);
  CHECK(h.log[0] == "function\tfunction\tfunction\tfunction\tfunction\tfunction");
  CHECK(h.log[1] == "nil\tnil");
  CHECK(h.log[2] == "nil\tnil\tnil\tnil\tnil");
}

TEST_CASE("luau: math.fround rounds to a 32-bit float like the float code a script was ported from") {
  Harness h;
  LuauScript *script = h.load(R"lua(
    return { initialize = function()
      print(math.fround(0.1) == 0.10000000149011612, math.fround(0.1) ~= 0.1)
      print(math.fround(16777217) == 16777216, math.fround(-2.5) == -2.5)
      -- float arithmetic is not double arithmetic: ten additions of 0.1f
      local sum = 0
      for _ = 1, 10 do sum = math.fround(sum + math.fround(0.1)) end
      print(sum == 1, sum == 1.0000001192092896)
    end }
  )lua");
  REQUIRE(script != nullptr);

  REQUIRE(h.log.size() == 3);
  CHECK(h.log[0] == "true	true");
  CHECK(h.log[1] == "true	true");
  CHECK(h.log[2] == "false	true");
}

TEST_CASE("luau: a script cannot change the standard libraries or the shared globals") {
  Harness h;
  LuauScript *script = h.load(R"lua(
    return {
      initialize = function()
        print(pcall(function() string.evil = 1 end))
        print(pcall(function() task.wait = nil end))
        print(pcall(function() fs.write = nil end))
        print(pcall(function() math.floor = nil end))
        print(pcall(function() _G.print = nil end))
      end,
    }
  )lua");
  REQUIRE(script != nullptr);

  REQUIRE(h.log.size() == 5);
  for (const String &line : h.log) CHECK(line.starts_with("false\t"));
}

TEST_CASE("luau: scripts do not see each other's globals") {
  Harness h;
  LuauScript *first = h.load("Shared = 'from the first' return { initialize = function() print(Shared) end }");
  REQUIRE(first != nullptr);
  LuauScript *second = h.load("return { initialize = function() print(tostring(Shared)) end }");
  REQUIRE(second != nullptr);

  CHECK_MESSAGE((h.log == Lines{"from the first", "nil"}), joinedLines(h.log));
}

TEST_CASE("luau: print and warn go to the handler, arguments tab-separated") {
  Harness h;
  LuauScript *script = h.load(R"lua(
    return { initialize = function() print("a", 1, true, nil) warn("careful", 2) end }
  )lua");
  REQUIRE(script != nullptr);

  CHECK_MESSAGE((h.log == Lines{"a\t1\ttrue\tnil"}), joinedLines(h.log));
  CHECK(h.warnings == Lines{"careful\t2"});
}

// ---- require ----

TEST_CASE("luau: require loads a module once and hands every caller the same value") {
  Harness h;
  h.put("lib/util.lua", "print('loading util') return { double = function(x) return x * 2 end }");

  LuauScript *script = h.load(R"lua(
    return {
      initialize = function()
        local a = require("lib/util")
        local b = require("lib/util")
        print(a == b, a.double(21))
      end,
    }
  )lua");
  REQUIRE(script != nullptr);
  CHECK_MESSAGE((h.log == Lines{"loading util", "true\t42"}), joinedLines(h.log));
}

TEST_CASE("luau: require finds init files, accepts a backslash, and counts a module that returns nothing as true") {
  Harness h;
  h.put("pkg/init.lua", "return { name = 'pkg' }");
  h.put("nothing.lua", "local x = 1");

  LuauScript *script = h.load(R"lua(
    return { initialize = function() print(require("pkg").name, require("nothing"), require("pkg\\init") == require("pkg")) end }
  )lua");
  REQUIRE(script != nullptr);
  REQUIRE(h.log.size() == 1);
  CHECK(h.log[0].starts_with("pkg\ttrue\t"));
}

TEST_CASE("luau: ./ is relative to the folder of the script that asks") {
  Harness h;
  h.put("boss/helper.lua", "return { where = 'boss' }");
  h.put("helper.lua", "return { where = 'root' }");
  h.put("boss/main.lua", "return { initialize = function() print(require('./helper').where, require('helper').where) end }");

  LuauScript *script = h.runtime.load("boss/main.lua");
  REQUIRE(script != nullptr);
  CHECK_MESSAGE((h.log == Lines{"boss\troot"}), joinedLines(h.log));
}

TEST_CASE("luau: a module sees the same sandbox, with its own globals") {
  Harness h;
  h.put("mod.lua", "Leak = 1 return { sees = tostring(math.random) }");

  LuauScript *script = h.load(R"lua(
    return { initialize = function() print(require("mod").sees, tostring(Leak)) end }
  )lua");
  REQUIRE(script != nullptr);
  CHECK_MESSAGE((h.log == Lines{"nil\tnil"}), joinedLines(h.log)); // no math.random there either, and Leak stayed in the module
}

TEST_CASE("luau: require cannot leave the game folder") {
  Harness h;
  const path_t outside = h.dir.path().parent_path() / "luau_require_escape_test.lua";
  writeFile(outside, {'r', 'e', 't', 'u', 'r', 'n', ' ', '1'});

  LuauScript *script = h.load(R"lua(
    return {
      initialize = function()
        print(pcall(require, "../luau_require_escape_test"))
        print(pcall(require, "lib/../../luau_require_escape_test"))
        print(pcall(require, "/etc/passwd"))
        print(pcall(require, "C:/Windows/x"))
        print(pcall(require, ""))
      end,
    }
  )lua");
  REQUIRE(script != nullptr);

  REQUIRE(h.log.size() == 5);
  for (const String &line : h.log) {
    CHECK(line.starts_with("false\t"));
    CHECK(line.find("invalid module name") != String::npos);
  }

  fs::remove(outside);
}

TEST_CASE("luau: a missing module, a cycle and a module that fails are reported") {
  Harness h;
  h.put("a.lua", "return require('b')");
  h.put("b.lua", "return require('a')");
  h.put("bad.lua", "error('module failed')");
  h.put("syntax.lua", "return {");

  LuauScript *script = h.load(R"lua(
    return {
      initialize = function()
        print(pcall(require, "missing"))
        print(pcall(require, "a"))
        print(pcall(require, "bad"))
        print(pcall(require, "syntax"))
      end,
    }
  )lua");
  REQUIRE(script != nullptr);

  REQUIRE(h.log.size() == 4);
  CHECK(h.log[0].find("not found") != String::npos);
  CHECK(h.log[1].find("cycle") != String::npos);
  CHECK(h.log[2].find("module failed") != String::npos);
  CHECK(h.log[3].find("syntax.lua") != String::npos);
}

TEST_CASE("luau: a module that failed can be required again once it is fixed") {
  Harness h;
  h.put("flaky.lua", "error('not yet')");

  LuauScript *script = h.load("return { initialize = function() print(pcall(require, 'flaky')) end }");
  REQUIRE(script != nullptr);
  REQUIRE(h.log.size() == 1);
  CHECK(h.log[0].starts_with("false"));

  h.put("flaky.lua", "return { ok = true }");
  LuauScript *again = h.load("return { initialize = function() print(require('flaky').ok) end }");
  REQUIRE(again != nullptr);
  CHECK(h.log.back() == "true");
}

TEST_CASE("luau: @std/ names the bundled library, and only it") {
  Harness h;
  const path_t library = h.dir / "bundled";
  writeFile(library / "std.lua", {'r', 'e', 't', 'u', 'r', 'n', ' ', '7'});
  h.put("std.lua", "return 'the game folder one'");

  LuauRuntime runtime{h.dir.path(), FileAccessLevel::SANDBOX, {library}};
  Lines log;
  runtime.setPrintHandler([&](bool, const String &text) { log.push_back(text); });
  REQUIRE(runtime.loadSource("t.lua", R"lua(
    return { initialize = function()
      print(require("@std/std"))
      print(require("std"))
      print(pcall(require, "@std/missing"))
    end }
  )lua") != nullptr);

  REQUIRE(log.size() == 3);
  CHECK(log[0] == "7");                   // the library's, though the game folder has a std.lua too
  CHECK(log[1] == "the game folder one"); // a plain name is the game folder's
  CHECK(log[2].starts_with("false\t"));
}

TEST_CASE("luau: modules are read again once no script is left running") {
  Harness h;
  h.put("mod.lua", "return { version = 1 }");

  LuauScript *first = h.load("return { initialize = function() print(require('mod').version) end }");
  REQUIRE(first != nullptr);
  CHECK_MESSAGE((h.log == Lines{"1"}), joinedLines(h.log));

  // while a script is loaded the module stays as it was loaded
  h.put("mod.lua", "return { version = 2 }");
  LuauScript *second = h.load("return { initialize = function() print(require('mod').version) end }");
  REQUIRE(second != nullptr);
  CHECK(h.log.back() == "1");

  // with every script gone, the next one starts from the files on disk (a restarted stage sees an edited module)
  h.runtime.unload(first);
  h.runtime.unload(second);
  LuauScript *third = h.load("return { initialize = function() print(require('mod').version) end }");
  REQUIRE(third != nullptr);
  CHECK(h.log.back() == "2");
}

// ---- task groups ----

// ---- task handles and tasks that belong to an object ----

TEST_CASE("luau: task.spawn returns a handle that tells when the task is done and can cancel it") {
  Harness h;
  LuauScript *script = h.load(R"lua(
    return { mainLoop = function()
      local short = task.spawn(function() print("short") end)
      local long = task.spawn(function() for i = 1, 10 do print("long " .. i) yield() end end)
      print(typeof(short), short:isDone(), long:isDone())
      yield()
      print("after one frame", short:isDone(), long:isDone())
      long:cancel()
      yield()
      print("after cancel", long:isDone())
      long:cancel() -- cancelling a finished task does nothing
    end }
  )lua");
  REQUIRE(script != nullptr);

  Harness::tick(script, 3);
  // both run at once when spawned (`short` to its end); frame 2: the main loop runs first and cancels `long` before its second step
  CHECK_MESSAGE((h.log == Lines{"short", "long 1", "task\ttrue\tfalse", "after one frame\ttrue\tfalse", "after cancel\ttrue"}), joinedLines(h.log));
  CHECK(h.warnings.empty());
}

TEST_CASE("luau: a task that cancels itself goes on to its next wait and ends there") {
  Harness h;
  LuauScript *script = h.load(R"lua(
    local handle
    return {
      initialize = function()
        handle = task.spawn(function()
          task.current():cancel() -- (it runs at once, before task.spawn has handed `handle` back)
          print("still running until the wait")
          yield()
          print("never")
        end)
      end,
      mainLoop = function() yield() yield() print("done", handle:isDone()) end,
    }
  )lua");
  REQUIRE(script != nullptr);

  Harness::tick(script, 3);
  CHECK_MESSAGE((h.log == Lines{"still running until the wait", "done\ttrue"}), joinedLines(h.log));
}

TEST_CASE("luau: a task that belongs to an object ends at its wait once the object is gone, with the tasks it spawned") {
  Harness h;
  std::set<i64> alive{7};
  h.runtime.setOwnerCheck([&](const i64 object) { return alive.contains(object); });
  LuauScript *script = h.load(R"lua(
    local owned
    return {
      initialize = function()
        owned = task.spawnFor(7, function()
          task.spawn(function() while true do print("child") yield() end end) -- belongs to 7 as well
          while true do print("owned") yield() end
        end)
        task.spawn(function() while true do print("free") yield() end end)
      end,
      mainLoop = function() while true do yield() end end,
    }
  )lua");
  REQUIRE(script != nullptr);

  Harness::tick(script, 2);
  // all three start at once, at load (the child inside the owned task's first step); from then on in the order they were queued
  CHECK_MESSAGE((h.log == Lines{"child", "owned", "free", "owned", "child", "free", "owned", "child", "free"}), joinedLines(h.log));

  h.log.clear();
  alive.erase(7);
  Harness::tick(script, 2);
  CHECK_MESSAGE((h.log == Lines{"free", "free"}), joinedLines(h.log));
}

TEST_CASE("luau: task.setOwner moves the running task to another object, and ends it at once if that one is gone") {
  Harness h;
  std::set<i64> alive{1, 2};
  h.runtime.setOwnerCheck([&](const i64 object) { return alive.contains(object); });
  LuauScript *script = h.load(R"lua(
    return {
      initialize = function()
        task.spawnFor(1, function()
          task.setOwner(2)
          while true do print("now 2's") yield() end
        end)
        task.spawn(function()
          task.setOwner(3) -- not there
          print("never")
        end)
      end,
    }
  )lua");
  REQUIRE(script != nullptr);

  Harness::tick(script);
  alive.erase(1); // the first owner going no longer matters
  Harness::tick(script);
  alive.erase(2);
  Harness::tick(script);
  CHECK_MESSAGE((h.log == Lines{"now 2's", "now 2's", "now 2's"}), joinedLines(h.log)); // at load, then on ticks 1 and 2
  CHECK_FALSE(script->running());
}

TEST_CASE("luau: setOwner and handles need a task, and a handle is checked") {
  Harness h;
  CHECK(h.load(R"lua(return { initialize = function() task.setOwner(1) end })lua") == nullptr);
  CHECK(h.runtime.lastError().find("inside a task") != String::npos);
  LuauScript *script = h.load(R"lua(
    return { mainLoop = function()
      local ok, err = pcall(function() local h = task.spawn(function() end) h.cancel({}) end)
      print(ok, string.find(tostring(err), "task") ~= nil)
    end }
  )lua");
  REQUIRE(script != nullptr);
  Harness::tick(script);
  CHECK_MESSAGE((h.log == Lines{"false\ttrue"}), joinedLines(h.log));
}

TEST_CASE("luau: a task group ticks only when it is told to") {
  Harness h;
  LuauScript *script = h.load(R"lua(
    return { mainLoop = function()
      local group = task.newGroup()
      task.groupSpawn(group, function() for i = 1, 3 do print("group " .. i) yield() end end)
      print("count", task.groupCount(group))
      yield()
      print("main again; group has not run")
      task.groupTick(group)
      task.groupTick(group)
      print("count", task.groupCount(group))
    end }
  )lua");
  REQUIRE(script != nullptr);

  Harness::tick(script, 2);
  CHECK_MESSAGE((h.log == Lines{"count\t1", "main again; group has not run", "group 1", "group 2", "count\t1"}), joinedLines(h.log));
}

TEST_CASE("luau: task.spawn goes to the group while a function runs inside it") {
  Harness h;
  LuauScript *script = h.load(R"lua(
    return { mainLoop = function()
      local group = task.newGroup()
      local sum, text = task.groupRun(group, function(a, b)
        task.spawn(function() print("in the group") yield() print("still in the group") end)
        return a + b, "done"
      end, 20, 22)
      print("returned", sum, text)
      task.spawn(function() print("in the script") end)  -- back to the script's own tasks
      print("group tasks", task.groupCount(group))
      yield()
      print("the group has not run by itself")
      task.groupTick(group)
      task.groupTick(group)
      print("group tasks", task.groupCount(group))
    end }
  )lua");
  REQUIRE(script != nullptr);

  Harness::tick(script, 2);
  // frame 1: both spawns run at once, the first into the group (where its later steps wait for the group's ticks); frame 2: the main
  // loop runs the group by hand (its task ends on the first tick)
  CHECK_MESSAGE((h.log == Lines{"in the group", "returned\t42\tdone", "in the script", "group tasks\t1",
                       "the group has not run by itself", "still in the group", "group tasks\t0"}), joinedLines(h.log));
}

TEST_CASE("luau: a failing function run in a group puts the owner back and reports the error") {
  Harness h;
  LuauScript *script = h.load(R"lua(
    return { mainLoop = function()
      local group = task.newGroup()
      print(pcall(task.groupRun, group, function() error("inside") end))
      task.spawn(function() print("spawned in the script") end)
      print("group tasks", task.groupCount(group))
      yield()
    end }
  )lua");
  REQUIRE(script != nullptr);

  Harness::tick(script, 2);
  REQUIRE(h.log.size() == 3);
  CHECK(h.log[0].starts_with("false\t"));
  CHECK(h.log[0].find("inside") != String::npos);
  CHECK(h.log[1] == "spawned in the script"); // (a task of the script itself: it runs at once)
  CHECK(h.log[2] == "group tasks\t0");
}

TEST_CASE("luau: a group can be stopped, ended by its tasks, and destroyed") {
  Harness h;
  LuauScript *script = h.load(R"lua(
    return { mainLoop = function()
      local group = task.newGroup()
      task.groupSpawn(group, function() while true do yield() end end)
      task.groupSpawn(group, function() yield() end)
      task.groupTick(group)
      print("count", task.groupCount(group))
      task.groupStop(group)
      task.groupTick(group)
      print("stopped", task.groupCount(group))
      task.groupDestroy(group)
      print(pcall(task.groupCount, group))
    end }
  )lua");
  REQUIRE(script != nullptr);

  Harness::tick(script);
  REQUIRE(h.log.size() == 3);
  CHECK(h.log[0] == "count\t2");
  CHECK(h.log[1] == "stopped\t0");
  CHECK(h.log[2].starts_with("false\t"));
}

TEST_CASE("luau: a group cannot tick itself or be destroyed while it runs") {
  Harness h;
  LuauScript *script = h.load(R"lua(
    return { mainLoop = function()
      local group = task.newGroup()
      task.groupSpawn(group, function()
        print(pcall(task.groupTick, group))
        print(pcall(task.groupDestroy, group))
      end)
      task.groupTick(group)
    end }
  )lua");
  REQUIRE(script != nullptr);

  Harness::tick(script);
  REQUIRE(h.log.size() == 2);
  CHECK(h.log[0].starts_with("false\t"));
  CHECK(h.log[1].starts_with("false\t"));
}

TEST_CASE("luau: the groups a script made go when it is unloaded, and a runtime with groups can be destroyed") {
  Harness h;
  LuauScript *script = h.load(R"lua(
    return { mainLoop = function()
      local group = task.newGroup()
      task.groupSpawn(group, function() while true do yield() end end)
      task.groupTick(group)
      while true do yield() end
    end }
  )lua");
  REQUIRE(script != nullptr);
  Harness::tick(script, 3);
  h.runtime.unload(script);
  CHECK(h.runtime.scriptCount() == 0);

  auto harness = std::make_unique<Harness>();
  LuauScript *another = harness->load(R"lua(
    return { mainLoop = function()
      local group = task.newGroup()
      task.groupSpawn(group, function() while true do yield() end end)
      task.groupTick(group)
      while true do yield() end
    end }
  )lua");
  REQUIRE(another != nullptr);
  Harness::tick(another, 2);
  harness.reset(); // must not crash
}

TEST_CASE("luau: a task group has the folder of the script that made it") {
  Harness h;
  LuauScript *script = h.load(R"lua(
    return { mainLoop = function()
      local group = task.newGroup()
      task.groupRun(group, function() print(script.directory()) end)
    end }
  )lua", "boss/");
  REQUIRE(script != nullptr);

  Harness::tick(script);
  CHECK_MESSAGE((h.log == Lines{"boss/"}), joinedLines(h.log));
}

// ---- files from a script ----

TEST_CASE("luau: a sandboxed script reads the game folder and cannot write") {
  Harness h{FileAccessLevel::SANDBOX};
  h.put("data/note.txt", "hello");

  LuauScript *script = h.load(R"lua(
    return {
      initialize = function()
        print(fs.level, fs.read("data/note.txt"))
        print(fs.write("data/x.txt", "x"))
        print(fs.exists("data/x.txt"), fs.exists("data/note.txt"))
        print(fs.read("../outside.txt"))
        print(io.open("data/x.txt", "w"))
      end,
    }
  )lua");
  REQUIRE(script != nullptr);

  REQUIRE(h.log.size() == 5);
  CHECK(h.log[0] == "sandbox\thello");
  CHECK(h.log[1].starts_with("nil\tpermission denied"));
  CHECK(h.log[2] == "false\ttrue");
  CHECK(h.log[3].starts_with("nil\tpermission denied"));
  CHECK(h.log[4].starts_with("nil\tpermission denied"));
}

TEST_CASE("luau: a game-level script writes inside the game folder only") {
  Harness h{FileAccessLevel::GAME};

  LuauScript *script = h.load(R"lua(
    return {
      initialize = function()
        print(fs.level, fs.write("out/a.txt", "one"), fs.append("out/a.txt", "two"), fs.read("out/a.txt"))
        print(fs.write("../escape.txt", "x"))
        print(fs.write("th_dnh.def", "[scripting]"))
        print(fs.mkdir("made/deep"), fs.stat("made/deep").isDirectory)
        print(fs.rename("out/a.txt", "out/b.txt"), fs.exists("out/a.txt"), fs.read("out/b.txt"))
        print(fs.remove("out/b.txt"), fs.exists("out/b.txt"))
      end,
    }
  )lua");
  REQUIRE(script != nullptr);

  REQUIRE(h.log.size() == 6);
  CHECK(h.log[0] == "game\ttrue\ttrue\tonetwo");
  CHECK(h.log[1].starts_with("nil\tpermission denied"));
  CHECK(h.log[2].find("protected") != String::npos);
  CHECK(h.log[3] == "true\ttrue");
  CHECK(h.log[4] == "true\tfalse\tonetwo");
  CHECK(h.log[5] == "true\tfalse");
}

TEST_CASE("luau: a full-access script reaches outside the game folder") {
  Harness h{FileAccessLevel::FULL};
  const path_t outside = h.dir.path().parent_path() / "luau_full_access_test.txt";
  fs::remove(outside);

  const String escaped = outside.generic_string();
  LuauScript *script = h.load("return { initialize = function() print(fs.level, fs.write('" + escaped + "', 'free'), fs.read('" +
                              escaped + "')) end }");
  REQUIRE(script != nullptr);
  CHECK_MESSAGE((h.log == Lines{"full\ttrue\tfree"}), joinedLines(h.log));

  fs::remove(outside);
}

TEST_CASE("luau: fs.list and fs.stat describe a folder") {
  Harness h{FileAccessLevel::GAME};
  h.put("dir/b.txt", "bb");
  h.put("dir/a.txt", "a");

  LuauScript *script = h.load(R"lua(
    return {
      initialize = function()
        local entries = fs.list("dir")
        print(#entries, entries[1].name, entries[1].size, entries[2].name, entries[1].isDirectory)
        local stat = fs.stat("dir/b.txt")
        print(stat.size, stat.isDirectory, stat.modified > 1500000000)
        print(fs.list("nowhere"))
      end,
    }
  )lua");
  REQUIRE(script != nullptr);

  REQUIRE(h.log.size() == 3);
  CHECK(h.log[0] == "2\ta.txt\t1\tb.txt\tfalse");
  CHECK(h.log[1] == "2\tfalse\ttrue");
  CHECK(h.log[2].starts_with("nil\t"));
}

TEST_CASE("luau: io.open reads a file by lines, bytes and all at once") {
  Harness h;
  h.put("data/lines.txt", "first\r\nsecond\nthird");

  LuauScript *script = h.load(R"lua(
    return {
      initialize = function()
        local f = io.open("data/lines.txt")
        print(f:read(), f:read("l"), f:read("a"))
        print(f:read(), f:read("a"), f:read(3))
        print(f:seek("set"), f:read(5), f:seek("cur"), f:seek("end"))
        print(f:seek("set", 7), f:read("L") == "second\n")
        print(f:close(), tostring(f))
        print(pcall(f.read, f))

        local all = {}
        for line in io.lines("data/lines.txt") do all[#all + 1] = line end
        print(#all, all[1], all[3])
        print(io.open("data/missing.txt"))
        print(io.open("data/lines.txt", "r+"))
      end,
    }
  )lua");
  REQUIRE(script != nullptr);

  REQUIRE(h.log.size() == 9);
  CHECK(h.log[0] == "first\tsecond\tthird");
  CHECK(h.log[1] == "nil\t\tnil"); // at the end: no line, the rest is "", no bytes
  CHECK(h.log[2] == "0\tfirst\t5\t19");
  CHECK(h.log[3] == "7\ttrue");
  CHECK(h.log[4] == "true\tfile (closed)");
  CHECK(h.log[5].starts_with("false\t"));
  CHECK(h.log[6] == "3\tfirst\tthird");
  CHECK(h.log[7].starts_with("nil\t"));
  CHECK(h.log[8].starts_with("nil\tinvalid mode"));
}

TEST_CASE("luau: io.open writes and appends, and a forgotten handle still saves") {
  Harness h{FileAccessLevel::GAME};

  LuauScript *script = h.load(R"lua(
    return {
      initialize = function()
        local f = io.open("out/w.txt", "w")
        f:write("a", 1, "\n"):write("b\n")
        print(f:read())
        print(f:close())

        local g = io.open("out/w.txt", "a")
        g:write("c\n")
        g:flush()
        g:write("d\n")
        g:close()
        print(fs.read("out/w.txt") == "a1\nb\nc\nd\n")

        local forgotten = io.open("out/forgotten.txt", "wb")
        forgotten:write("saved anyway")
      end,
    }
  )lua");
  REQUIRE(script != nullptr);

  REQUIRE(h.log.size() == 3);
  CHECK(h.log[0].starts_with("nil\tfile is not open for reading"));
  CHECK(h.log[1] == "true");
  CHECK(h.log[2] == "true");

  // the handle is only collected with the runtime
  h.runtime.unload(script);
}

TEST_CASE("luau: a forgotten write handle is flushed when the runtime goes away") {
  TempDir dir;
  {
    LuauRuntime runtime{dir.path(), FileAccessLevel::GAME};
    runtime.setPrintHandler([](bool, const String &) {});
    REQUIRE(runtime.loadSource("t.lua", R"lua(
      return { initialize = function() io.open("forgotten.txt", "w"):write("saved anyway") end }
    )lua") != nullptr);
  }
  CHECK(bytesToString(readFile(dir / "forgotten.txt")) == "saved anyway");
}

// ---- the catalog ----

TEST_CASE("luau: the files a script and its modules came from are listed for watching, and forgotten when the last script unloads") {
  Harness h;
  h.put("mod.lua", "return { n = 1 }");
  h.put("main.lua", "local m = require('mod') return { mainLoop = function() print(m.n) end }");

  LuauScript *script = h.runtime.load("main.lua");
  REQUIRE(script != nullptr);

  const auto &files = h.runtime.loadedFiles();
  CHECK(files.size() == 2);
  CHECK(files.contains(fs::weakly_canonical(h.dir / "main.lua")));
  CHECK(files.contains(fs::weakly_canonical(h.dir / "mod.lua")));

  h.runtime.unload(script);
  CHECK(h.runtime.loadedFiles().empty());
}

// ---- limits ----

TEST_CASE("luau limits: an endless loop ends its task, not the game") {
  Harness h;
  h.runtime.setLimits({512ull << 20, 100'000});
  LuauScript *script = h.load(R"lua(
    return {
      mainLoop = function() while true do end end,
    }
  )lua");
  REQUIRE(script != nullptr);
  Harness::tick(script); // returns: the task was stopped with an error
  CHECK_FALSE(script->running());
}

TEST_CASE("luau limits: catching the budget error does not get a script past it") {
  Harness h;
  h.runtime.setLimits({512ull << 20, 100'000});
  LuauScript *script = h.load(R"lua(
    return {
      mainLoop = function()
        while true do pcall(function() while true do end end) end
      end,
    }
  )lua");
  REQUIRE(script != nullptr);
  Harness::tick(script);
  CHECK_FALSE(script->running());
}

TEST_CASE("luau limits: the budget is per frame, so a long-running task is fine") {
  Harness h;
  h.runtime.setLimits({512ull << 20, 100'000});
  LuauScript *script = h.load(R"lua(
    return {
      mainLoop = function()
        for frame = 1, 50 do
          local sum = 0
          for i = 1, 5000 do sum = sum + i end
          yield()
        end
        print("done")
      end,
    }
  )lua");
  REQUIRE(script != nullptr);
  Harness::tick(script, 60);
  CHECK_MESSAGE((h.log == Lines{"done"}), joinedLines(h.log));
}

TEST_CASE("luau limits: a script that allocates past the memory limit gets an error") {
  Harness h;
  const usize base = h.runtime.memoryUsed();
  h.runtime.setLimits({base + (8ull << 20), 0});
  LuauScript *script = h.load(R"lua(
    return {
      mainLoop = function(self)
        local ok, err = pcall(function()
          local parts = {}
          for i = 1, 1000000 do parts[i] = { i } end self.parts = parts
        end)
        print("survived", ok, err)
      end,
    }
  )lua");
  REQUIRE(script != nullptr);
  Harness::tick(script);
  REQUIRE(h.log.size() == 1);
  CHECK(h.log[0].starts_with("survived	false	not enough memory"));
  CHECK(h.runtime.memoryUsed() < base + (16ull << 20));
}

TEST_CASE("luau limits: zero turns a limit off") {
  Harness h;
  h.runtime.setLimits({0, 0});
  LuauScript *script = h.load(R"lua(
    return { mainLoop = function() local n = 0 for i = 1, 3000000 do n = n + 1 end print(n) end }
  )lua");
  REQUIRE(script != nullptr);
  Harness::tick(script);
  CHECK_MESSAGE((h.log == Lines{"3000000"}), joinedLines(h.log));
}

TEST_CASE("luau catalog: scripts with a header are listed, libraries are not") {
  TempDir dir;
  const auto put = [&](const String &name, const String &text) { writeFile(dir / name, Vec<byte>(text.begin(), text.end())); };
  put("boss.lua", "--@kind stage\n--@title The Boss\n--@players ReimuA\nreturn {}\n");
  put("sub/pkg.luau", "--@kind package\n--@title Package\n--@id custom\nreturn {}\n");
  put("lib.lua", "-- just a library\nreturn {}\n");
  put("notes.txt", "--@kind stage\n--@title Not a script file\n");
  put("UPPER.LUA", "--@kind single\n--@title Shouting\n");

  const String flat = enumerateLuauScripts(dir.path(), false);
  CHECK(flat.find("The Boss") != String::npos);
  CHECK(flat.find("Shouting") != String::npos);
  CHECK(flat.find("Package") == String::npos); // in a sub-folder
  CHECK(flat.find("lib.lua") == String::npos);
  CHECK(flat.find("Not a script file") == String::npos);

  const String all = enumerateLuauScripts(dir.path(), true);
  CHECK(ranges::count(all, '\x1e') == 3);
  CHECK(all.find("custom") != String::npos);  // the declared id
  CHECK(all.find("\x1f" "boss\x1f") != String::npos); // the file's name when none is declared
  CHECK(all.find("ReimuA") != String::npos);
}

TEST_CASE("luau catalog: the records are what the script list parses") {
  TempDir dir;
  const String text = "--@kind player\n--@title Me\n--@image ./me.png\n--@replayName Mine\n";
  writeFile(dir / "me.lua", Vec<byte>(text.begin(), text.end()));

  const String table = enumerateLuauScripts(dir.path(), false);
  REQUIRE(table.size() > 1);
  CHECK(table.back() == '\x1e');

  // path, entry, kind, id, title, text, image, replayName, background, system, players, hidden
  Vec<String> fields;
  usize start = 0;
  while (true) {
    const usize end = table.find_first_of("\x1f\x1e", start);
    fields.push_back(table.substr(start, end - start));
    if (table[end] == '\x1e') break;
    start = end + 1;
  }
  REQUIRE(fields.size() == 12);
  CHECK(fields[0].ends_with("/me.lua"));
  CHECK(fields[1].empty());
  CHECK(fields[2] == "4");
  CHECK(fields[3] == "me");
  CHECK(fields[4] == "Me");
  CHECK(fields[6] == "./me.png");
  CHECK(fields[7] == "Mine");
  CHECK(fields[11] == "0");
}

TEST_CASE("luau catalog: a folder that is not there lists nothing") {
  TempDir dir;
  CHECK(enumerateLuauScripts(dir / "nope", true).empty());
}
