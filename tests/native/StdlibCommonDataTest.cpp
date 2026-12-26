// @std/commondata and the replay user data: the module runs for real on the Luau runtime (it is Lua all the way down); only what the
// engine adds for replays - the `stage` and `replay` tables - is faked, with fakes that keep what they are given.
#include <doctest/doctest.h>

#include <lua.h>
#include <lualib.h>

#include "ScriptLuau/LuauRuntime.hpp"
#include "TestSupport.hpp"

#include <map>

using namespace danmakufu;

namespace {
using Lines = Vec<String>;

// ---- the fake engine side ----
bool gStageIsReplay = false;
bool gStageRecords = true;
std::map<String, String> gReplayAreas; // what stage.setReplayCommonData was given
std::map<int, String> gFileUserData;   // replay.setUserData, by file id

int stageIsReplayFake(lua_State *L) {
  lua_pushboolean(L, gStageIsReplay ? 1 : 0);
  return 1;
}

int stageGameNameFake(lua_State *L) {
  lua_pushliteral(L, "MyFolder");
  return 1;
}

int stageSetReplayCommonData(lua_State *L) {
  size_t nameLength = 0, length = 0;
  const char *name = luaL_checklstring(L, 1, &nameLength);
  const char *bytes = luaL_checklstring(L, 2, &length);
  if (gStageRecords) gReplayAreas[String{name, nameLength}] = String{bytes, length};
  lua_pushboolean(L, gStageRecords ? 1 : 0);
  return 1;
}

int stageGetReplayCommonData(lua_State *L) {
  size_t nameLength = 0;
  const char *name = luaL_checklstring(L, 1, &nameLength);
  const auto found = gReplayAreas.find(String{name, nameLength});
  if (found == gReplayAreas.end()) {
    lua_pushnil(L);
  } else {
    lua_pushlstring(L, found->second.data(), found->second.size());
  }
  return 1;
}

int replayNewFile(lua_State *L) {
  lua_pushinteger(L, 5);
  return 1;
}

int replayUserDataFake(lua_State *L) {
  const auto found = gFileUserData.find(static_cast<int>(luaL_checkinteger(L, 1)));
  if (found == gFileUserData.end()) {
    lua_pushnil(L);
  } else {
    lua_pushlstring(L, found->second.data(), found->second.size());
  }
  return 1;
}

int replaySetUserDataFake(lua_State *L) {
  size_t length = 0;
  const char *bytes = luaL_checklstring(L, 2, &length);
  gFileUserData[static_cast<int>(luaL_checkinteger(L, 1))] = String{bytes, length};
  lua_pushboolean(L, 1);
  return 1;
}

const NativeEntry STAGE_ENTRIES[] = {
    {"isReplay", stageIsReplayFake}, {"gameName", stageGameNameFake}, {"setReplayCommonData", stageSetReplayCommonData}, {"getReplayCommonData", stageGetReplayCommonData}};
const NativeEntry REPLAY_ENTRIES[] = {{"newFile", replayNewFile}, {"userData", replayUserDataFake}, {"setUserData", replaySetUserDataFake}};
const NativeLibrary LIBRARIES[] = {{"stage", STAGE_ENTRIES}, {"replay", REPLAY_ENTRIES}};

// A runtime on a scratch game folder with the library and the fakes; scripts run in it like the engine's.
struct Harness {
  TempDir dir;
  LuauRuntime runtime;
  Lines log;

  explicit Harness(const FileAccessLevel level = FileAccessLevel::GAME)
      : runtime{dir.path(), level, {path_t{DNH_TEST_STDLIB_DIR}}, LIBRARIES} {
    runtime.setPrintHandler([this](bool, const String &text) { log.push_back(text); });
    gStageIsReplay = false;
    gStageRecords = true;
    gReplayAreas.clear();
    gFileUserData.clear();
  }

  // Runs `body` as a script's initialize; the script ends when it does.
  LuauScript *run(const Str body) {
    const String source = "return { initialize = function()\n" + String{body} + "\nend }";
    LuauScript *script = runtime.loadSource("t.lua", source);
    REQUIRE_MESSAGE(script != nullptr, "the script did not run: " << join());
    return script;
  }

  // A script that stays alive (so that what it made in the library stays too).
  LuauScript *start(const Str body) {
    const String source = "return { initialize = function()\n" + String{body} + "\nend, mainLoop = function() while true do yield() end end }";
    LuauScript *script = runtime.loadSource("keep.lua", source);
    REQUIRE_MESSAGE(script != nullptr, "the script did not run: " << join());
    return script;
  }

  String join() const {
    String all;
    for (const String &line : log) all += line + "\n";
    return all;
  }
};
} // namespace

TEST_CASE("common data: values, defaults, copies and keys") {
  Harness h;
  h.run(R"lua(
    local CommonData = require("@std/commondata")
    CommonData.set("difficulty", 3)
    CommonData.set("name", "Rumia")
    CommonData.set("flag", false)
    CommonData.set("scores", { 10, 20, { 30, "x" } })
    print(CommonData.get("difficulty"), CommonData.get("name"), CommonData.get("flag"), CommonData.get("none"), CommonData.get("none", 7))
    print(#CommonData.get("scores"), CommonData.get("scores")[3][2], CommonData.has("flag"), CommonData.has("none"))

    -- what is stored is a copy, in and out
    local list = { 1, 2 }
    CommonData.set("list", list)
    list[1] = 99
    local got = CommonData.get("list")
    got[2] = 99
    print(CommonData.get("list")[1], CommonData.get("list")[2])

    print(table.concat(CommonData.keys(), ","))
    CommonData.delete("flag")
    print(CommonData.has("flag"), #CommonData.keys())
    CommonData.clear()
    print(#CommonData.keys(), CommonData.get("difficulty", "gone"))
  )lua");
  const Lines expected{"3\tRumia\tfalse\tnil\t7", "3\tx\ttrue\tfalse", "1\t2", "difficulty,flag,list,name,scores", "false\t4", "0\tgone"};
  CHECK_MESSAGE(h.log == expected, h.join());
}

TEST_CASE("common data: what it will not hold") {
  Harness h;
  h.run(R"lua(
    local CommonData = require("@std/commondata")
    print((pcall(CommonData.set, "f", print)))
    print((pcall(CommonData.set, "t", { a = 1 })))
    print((pcall(CommonData.set, "h", { 1, nil, 3 })))
    print((pcall(CommonData.set, "n", nil)))
    print((pcall(CommonData.set, 5, 1)))
    local deep = {}
    local cursor = deep
    for _ = 1, 100 do local nested = {} cursor[1] = nested cursor = nested end
    print((pcall(CommonData.set, "deep", deep)))
    print(#CommonData.keys())
  )lua");
  const Lines expected{"false", "false", "false", "false", "false", "false", "0"};
  CHECK_MESSAGE(h.log == expected, h.join());
}

TEST_CASE("common data: areas, copies and their lists") {
  Harness h;
  h.run(R"lua(
    local CommonData = require("@std/commondata")
    print(CommonData.exists("score"))
    local score = CommonData.area("score")
    print(CommonData.exists("score"), #score:keys())
    score:set("a", 1)
    score:set("b", { 2 })
    CommonData.area("other"):set("a", "other a")
    CommonData.set("a", "default a")
    print(score:get("a"), CommonData.area("other"):get("a"), CommonData.get("a"))

    CommonData.copyArea("copy", "score")
    CommonData.area("copy"):set("a", 100)
    print(score:get("a"), CommonData.area("copy"):get("a"), CommonData.area("copy"):get("b")[1])
    print(table.concat(CommonData.areaNames(), ","))

    score:clear()
    print(#score:keys(), CommonData.exists("score"))
    CommonData.deleteArea("copy")
    print(CommonData.exists("copy"))

    -- an area that was not made is made by set (the original ignored it)
    CommonData.area("late")
    local fresh = CommonData.area("fresh")
    CommonData.deleteArea("fresh")
    fresh:set("k", 1)
    print(fresh:get("k"), CommonData.exists("fresh"))
  )lua");
  const Lines expected{"false", "true\t0", "1\tother a\tdefault a", "1\t100\t2", "copy,default,other,score", "0\ttrue", "false", "1\ttrue"};
  CHECK_MESSAGE(h.log == expected, h.join());
}

TEST_CASE("common data: a reference reads and writes one value") {
  Harness h;
  h.run(R"lua(
    local CommonData = require("@std/commondata")
    local lives = CommonData.ref("lives", 3)
    print(lives:isValid(), lives:get(), CommonData.get("lives"))
    lives:set(5)
    print(CommonData.get("lives"), lives:get())
    CommonData.set("lives", 9)
    print(lives:get())
    CommonData.delete("lives")
    print(lives:isValid(), lives:get("gone"))
    lives:set(1)
    print(CommonData.has("lives"))
    local missing = CommonData.ref("never")
    print(missing:isValid(), missing:get())
    local named = CommonData.area("a"):ref("k", { 1, 2 })
    named:set({ 3 })
    print(#CommonData.area("a"):get("k"))
  )lua");
  const Lines expected{"true\t3\t3", "5\t5", "9", "false\tgone", "false", "false\tnil", "1"};
  CHECK_MESSAGE(h.log == expected, h.join());
}

TEST_CASE("common data: the bytes of an area are the same every time and read back") {
  Harness h;
  h.run(R"lua(
    local CommonData = require("@std/commondata")
    local a = CommonData.area("a")
    a:set("zeta", "last")
    a:set("alpha", { 1.5, { true, false, "nested\0bytes" }, "x" })
    a:set("middle", -0.25)
    local bytes = a:encode()

    local b = CommonData.area("b")
    b:set("middle", -0.25)
    b:set("alpha", { 1.5, { true, false, "nested\0bytes" }, "x" })
    b:set("zeta", "last")
    print(bytes == b:encode(), bytes:sub(1, 4))

    local c = CommonData.area("c")
    c:set("old", 1)
    print(c:decode(bytes), c:has("old"), c:get("middle"), c:get("zeta"), c:get("alpha")[2][3] == "nested\0bytes", c:get("alpha")[2][2])

    -- anything that is not an area is refused and the area stays as it was
    c:set("keep", 1)
    print(c:decode("nonsense"), c:decode(bytes:sub(1, #bytes - 3)), c:decode(bytes .. "x"), c:has("keep"))
    local newer = bytes:sub(1, 4) .. string.char(9) .. bytes:sub(6)
    print(c:decode(newer), c:has("keep"))
    print(c:decode(5), c:decode(""))

    -- a damaged count cannot claim more than there is
    local huge = bytes:sub(1, 5) .. string.pack("<I4", 4000000000) .. bytes:sub(10)
    print(c:decode(huge), c:has("keep"))
  )lua");
  const Lines expected{"true\tDNCD", "true\tfalse\t-0.25\tlast\ttrue\tfalse", "false\tfalse\tfalse\ttrue", "false\ttrue", "false\tfalse",
                       "false\ttrue"};
  CHECK_MESSAGE(h.log == expected, h.join());
}

TEST_CASE("common data: an area goes to a file and back") {
  Harness h;
  h.run(R"lua(
    local CommonData = require("@std/commondata")
    local a = CommonData.area("a")
    a:set("name", "Rumia")
    a:set("list", { 1, 2, 3 })
    print(a:save("data/a.dat"))

    local b = CommonData.area("b")
    b:set("stale", 1)
    print(b:load("data/a.dat"), b:get("name"), #b:get("list"), b:has("stale"))

    local missing, why = b:load("data/none.dat")
    print(missing, why ~= nil, b:get("name"))

    fs.write("data/junk.dat", "this is not common data")
    local bad, reason = b:load("data/junk.dat")
    print(bad, reason, b:get("name"))

    -- without a path: data/<saveName>/<area>.dat
    print(CommonData.saveName)
    CommonData.saveName = "MyGame"
    print(CommonData.savePath("a"), a:save(), (fs.exists("data/MyGame/a.dat")))
    local again = CommonData.area("again")
    print(again:load("data/MyGame/a.dat"), again:get("name"))
    CommonData.area("a"):clear()
    print(CommonData.area("a"):load(), CommonData.area("a"):get("name"))
  )lua");
  const Lines expected{"true", "true\tRumia\t3\tfalse", "false\ttrue\tRumia", "false\tnot a common data file\tRumia",
                       "MyFolder", "data/MyGame/a.dat\ttrue\ttrue", "true\tRumia", "true\tRumia"};
  CHECK_MESSAGE(h.log == expected, h.join());
}

TEST_CASE("common data: a file of an older version is loaded until there is a new one") {
  Harness h;
  h.run(R"lua(
    local CommonData = require("@std/commondata")
    local a = CommonData.area("a")
    a:set("from", "old unnamed")
    a:save("data/game_common_a.dat")
    a:set("from", "old named")
    a:save("data/MyGame_common_a.dat")

    print(a:load(), a:get("from"))         -- no name set: the old files were called "game"
    CommonData.saveName = "Other"
    print((a:load()))                      -- a name of its own: another game's "game" file is not its
    CommonData.saveName = "MyGame"
    print(a:load(), a:get("from"))
    a:set("from", "new")
    print(a:save())
    a:clear()
    print(a:load(), a:get("from"), (fs.exists("data/MyGame_common_a.dat")))
  )lua");
  const Lines expected{"true\told unnamed", "false", "true\told named", "true", "true\tnew\ttrue"};
  CHECK_MESSAGE(h.log == expected, h.join());
}

TEST_CASE("common data: a sandboxed script saves in data/ and nowhere else") {
  Harness h{FileAccessLevel::SANDBOX};
  h.run(R"lua(
    local CommonData = require("@std/commondata")
    local a = CommonData.area("a")
    a:set("k", 7)
    print(a:save())
    a:clear()
    print(a:load(), a:get("k"))
    print((a:save("data/mine.dat")), (a:save("script/a.dat")), (a:save("data/a.bat")))
    print((fs.write("data/x.txt", "x")), (fs.saveCommonData("data/x.dat", "any text")))
  )lua");
  const Lines expected{"true", "true\t7", "true\tfalse\tfalse", "nil\tnil"};
  CHECK_MESSAGE(h.log == expected, h.join());
}

TEST_CASE("common data: the file rules of the script apply") {
  Harness h{FileAccessLevel::SANDBOX};
  h.run(R"lua(
    local CommonData = require("@std/commondata")
    local a = CommonData.area("a")
    a:set("k", 1)
    local ok, why = a:save("../outside.dat")
    print(ok, why ~= nil)
    local loaded, reason = a:load("../outside.dat")
    print(loaded, reason ~= nil)
  )lua");
  const Lines expected{"false\ttrue", "false\ttrue"};
  CHECK_MESSAGE(h.log == expected, h.join());
}

TEST_CASE("common data: every script of the run sees it, and a new run starts empty") {
  Harness h;
  LuauScript *first = h.start(R"lua(
    local CommonData = require("@std/commondata")
    CommonData.set("from the first", 1)
  )lua");

  // another script, while the first one runs
  LuauScript *second = h.run(R"lua(
    local CommonData = require("@std/commondata")
    print(CommonData.get("from the first"))
    CommonData.set("from the second", 2)
  )lua");

  // one is gone, the other still sees what both made
  h.runtime.unload(first);
  h.run(R"lua(
    print(#require("@std/commondata").keys())
  )lua");

  const Lines expected{"1", "2"};
  CHECK_MESSAGE(h.log == expected, h.join());
  h.runtime.unload(second);
}

TEST_CASE("common data: a run that is over leaves nothing for the next") {
  Harness h;
  LuauScript *run = h.run(R"lua(
    require("@std/commondata").set("left over", 1)
  )lua");
  h.runtime.unload(run); // (the last script: the library is read again from the files)
  h.run(R"lua(
    local CommonData = require("@std/commondata")
    print(#CommonData.keys(), CommonData.get("left over", "gone"))
  )lua");
  CHECK_MESSAGE(h.log == Lines{"0\tgone"}, h.join());
}

TEST_CASE("common data: an area goes into the replay of the stage and comes back when it is played") {
  Harness h;
  h.run(R"lua(
    local CommonData = require("@std/commondata")
    local a = CommonData.area("run")
    a:set("lives", 2)
    a:set("path", { 1, 2, 3 })
    print(a:saveToReplay())
  )lua");
  CHECK_MESSAGE(h.log == Lines{"true"}, h.join());
  REQUIRE(gReplayAreas.contains("run"));
  const String kept = gReplayAreas["run"];

  // a stage that records nothing
  Harness none;
  gStageRecords = false;
  none.run(R"lua(
    local CommonData = require("@std/commondata")
    print(CommonData.area("run"):saveToReplay())
  )lua");
  CHECK_MESSAGE(none.log == Lines{"false"}, none.join());

  // played back: the area is read from what was kept (a fresh harness has no data of the original run)
  Harness playing;
  gReplayAreas["run"] = kept;
  gStageIsReplay = true;
  playing.run(R"lua(
    local CommonData = require("@std/commondata")
    local a = CommonData.area("run")
    print(a:loadFromReplay(), a:get("lives"), #a:get("path"))
    print(CommonData.area("missing"):loadFromReplay())
    print((pcall(a.saveToReplay, a)))
  )lua");
  const Lines expected{"true\t2\t3", "false", "false"};
  CHECK_MESSAGE(playing.log == expected, playing.join());

  // and loadFromReplay outside a replay is a mistake, like saveToReplay inside one
  Harness outside;
  outside.run(R"lua(
    local a = require("@std/commondata").area("run")
    print((pcall(a.loadFromReplay, a)))
  )lua");
  CHECK_MESSAGE(outside.log == Lines{"false"}, outside.join());
}

TEST_CASE("replay files: user data is kept with the file") {
  Harness h;
  h.run(R"lua(
    local Replay = require("@std/replayfiles")
    local file = Replay.newFile("Rumia")
    print(file:hasUserData("difficulty"), file:getUserData("difficulty", "none"))
    file:setUserData("difficulty", 3)
    file:setUserData("route", { "a", "b" })
    print(file:hasUserData("difficulty"), file:getUserData("difficulty"), file:getUserData("route")[2])
  )lua");
  const Lines expected{"false\tnone", "true\t3\tb"};
  CHECK_MESSAGE(h.log == expected, h.join());
  REQUIRE(gFileUserData.contains(5));

  // another handle of the same file reads what was kept (as after a load)
  const String kept = gFileUserData[5];
  Harness again;
  gFileUserData[5] = kept;
  again.run(R"lua(
    local Replay = require("@std/replayfiles")
    local file = Replay.newFile("Rumia")
    print(file:getUserData("difficulty"), file:getUserData("route")[1])
  )lua");
  CHECK_MESSAGE(again.log == Lines{"3\ta"}, again.join());
}
