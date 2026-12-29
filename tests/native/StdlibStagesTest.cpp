// @std/stages, the package's side of a stage: the module runs for real on the Luau runtime, and so does the stage runner under it
// (StageRunner, as the engine's LuauStage drives it); only the engine around the runner is faked. Covers holding an ended stage on
// screen, continuing it and closing it.
#include <doctest/doctest.h>

#include <lua.h>
#include <lualib.h>

#include "ScriptCore/StageRunner.hpp"
#include "ScriptLuau/LuauRuntime.hpp"
#include "TestSupport.hpp"

#include <map>

using namespace danmakufu;

namespace {
using Lines = Vec<String>;

// ---- the fake engine side ----

class Host final : public IStageHost {
public:
  bool out{false};
  StageState current; // what the stage has now
  Lines carried;      // the fields startStage was given, "key=value"
  bool frozen{false};
  double lives{0};
  Lines calls;

  bool stageClosed() const override { return false; }
  bool playerIsOut() const override { return out; }
  bool scriptDone() const override { return false; } // the stage script never ends by itself here
  i64 score() const override { return 0; }
  i64 graze() const override { return 0; }
  StageState state() const override { return current; }
  StageTrace::Frame traceFrame(const i32 frame) const override { return {.frame = frame}; }
  void setFrozen(const bool value) override { frozen = value; }
  void resetStage() override { calls.push_back("reset"); }
  u32 randSeed() const override { return 1; }
  void setRandSeed(u32) override {}
  void replayRecord() override {}
  void replayPlay(Span<const u32>) override {}
  void replayStop() override {}
  Vec<u32> replayRecorded() const override { return {1, 2}; }
  void stageEnded() override { calls.push_back("ended"); }
  bool continuePlayer(const double value) override {
    lives = value;
    out = false;
    return true;
  }
};

class Forever final : public ITask {
public:
  explicit Forever(int &frames) : mFrames{frames} {}
  TaskResult resume() override {
    ++mFrames;
    return {TaskStatus::Yielded, {}};
  }

private:
  int &mFrames;
};

// One started stage: its runner over a fake host and a stage script that counts the frames it ran
struct FakeStage {
  Host host;
  TaskScheduler framework;
  TaskScheduler script;
  int scriptFrames{0};
  bool packageHud{false}; // what startStage was told
  Box<StageRunner> runner;

  explicit FakeStage(const bool hold) {
    script.add(std::make_unique<Forever>(scriptFrames));
    runner = std::make_unique<StageRunner>(host, framework, script, nullptr, nullptr);
    runner->setResetStageOnFinish(true);
    runner->setHoldWhenOver(hold);
  }
};

std::map<int, Box<FakeStage>> gStages;
int gNextStage = 1;
Lines gReleased; // "<id>" per releaseStage
Lines gEvents;   // ordered timeline of transition + close events across stages

FakeStage &stageArg(lua_State *L, const int index) {
  const auto found = gStages.find(static_cast<int>(luaL_checkinteger(L, index)));
  if (found == gStages.end()) luaL_error(L, "no such stage");
  return *found->second;
}

int startStage(lua_State *L) {
  const int id = gNextStage++;
  gStages[id] = std::make_unique<FakeStage>(lua_toboolean(L, 4) != 0);
  if (lua_istable(L, 5)) {
    for (const char *key : {"score", "graze", "point", "life", "spell", "power", "deathbombFrames"}) {
      lua_rawgetfield(L, 5, key);
      gStages[id]->host.carried.push_back(String{key} + "=" + std::to_string(static_cast<int>(luaL_checknumber(L, -1))));
      lua_pop(L, 1);
    }
    for (const char *key : {"x", "y"}) {
      if (lua_rawgetfield(L, 5, key) == LUA_TNUMBER) gStages[id]->host.carried.push_back(String{key} + "=" + std::to_string(static_cast<int>(lua_tonumber(L, -1))));
      lua_pop(L, 1);
    }
  }
  lua_pushinteger(L, id);
  lua_pushboolean(L, Str{luaL_checkstring(L, 1)}.starts_with("custom") ? 1 : 0); // (--@customHud)
  gStages[id]->packageHud = lua_toboolean(L, 6) != 0;
  return 2;
}

// The stage replays: what replay.startAreas / setStartAreas keep, and which are recorded (played back)
struct FakeReplay {
  bool recorded{false};
  std::map<String, String> areas;
};
std::map<int, FakeReplay> gReplays;

int setStartAreas(lua_State *L) {
  std::map<String, String> &areas = gReplays[static_cast<int>(luaL_checkinteger(L, 1))].areas;
  areas.clear();
  lua_pushnil(L);
  while (lua_next(L, 2) != 0) {
    size_t length = 0;
    const char *bytes = luaL_checklstring(L, -1, &length);
    areas[luaL_checkstring(L, -2)] = String{bytes, length};
    lua_pop(L, 1);
  }
  return 0;
}

int startAreas(lua_State *L) {
  const FakeReplay &replay = gReplays[static_cast<int>(luaL_checkinteger(L, 1))];
  if (!replay.recorded) {
    lua_pushnil(L);
    return 1;
  }
  lua_newtable(L);
  for (const auto &[name, bytes] : replay.areas) {
    lua_pushlstring(L, bytes.data(), bytes.size());
    lua_setfield(L, -2, name.c_str());
  }
  return 1;
}

int markRecorded(lua_State *L) {
  gReplays[static_cast<int>(luaL_checkinteger(L, 1))].recorded = true;
  return 0;
}

int tickStage(lua_State *L) {
  stageArg(L, 1).runner->tick();
  return 0;
}

int stageFinished(lua_State *L) {
  lua_pushboolean(L, stageArg(L, 1).runner->isFinished() ? 1 : 0);
  return 1;
}

int stageResult(lua_State *L) {
  lua_pushinteger(L, static_cast<int>(stageArg(L, 1).runner->result()));
  return 1;
}

int stageEndState(lua_State *L) {
  const Option<StageState> &state = stageArg(L, 1).runner->endState();
  if (!state) {
    lua_pushnil(L);
    return 1;
  }
  lua_createtable(L, 0, 7);
  const auto set = [L](const char *key, const double value) {
    lua_pushnumber(L, value);
    lua_setfield(L, -2, key);
  };
  set("score", static_cast<double>(state->score));
  set("graze", static_cast<double>(state->graze));
  set("point", static_cast<double>(state->point));
  set("life", state->life);
  set("spell", state->spell);
  set("power", state->power);
  set("deathbombFrames", state->deathbombFrames);
  if (state->x) set("x", *state->x);
  if (state->y) set("y", *state->y);
  return 1;
}

int terminateStage(lua_State *L) {
  stageArg(L, 1).runner->terminate();
  return 0;
}

int pauseStage(lua_State *L) {
  stageArg(L, 1).runner->setPaused(lua_toboolean(L, 2) != 0);
  return 0;
}

int stagePaused(lua_State *L) {
  lua_pushboolean(L, stageArg(L, 1).runner->paused() ? 1 : 0);
  return 1;
}

int stageIsReplay(lua_State *L) {
  lua_pushboolean(L, 0);
  return 1;
}

int stagePlayerName(lua_State *L) {
  lua_pushstring(L, "Rumia");
  return 1;
}

int stageHeld(lua_State *L) {
  lua_pushboolean(L, stageArg(L, 1).runner->isHeld() ? 1 : 0);
  return 1;
}

int closeStage(lua_State *L) {
  const int id = static_cast<int>(luaL_checkinteger(L, 1));
  gEvents.push_back("close:" + std::to_string(id));
  stageArg(L, 1).runner->close();
  return 0;
}

int holdTransition(lua_State *L) {
  gEvents.push_back(luaL_checkinteger(L, 1) == 1 ? "hold frame" : "hold");
  return 0;
}

int releaseTransition(lua_State *L) {
  gEvents.push_back("release:" + std::to_string(static_cast<int>(luaL_checkinteger(L, 1))));
  return 0;
}

int clearTransition(lua_State *) {
  gEvents.push_back("clear");
  return 0;
}

int continueStage(lua_State *L) {
  lua_pushboolean(L, stageArg(L, 1).runner->continueStage(luaL_checknumber(L, 2)) ? 1 : 0);
  return 1;
}

int stageContinues(lua_State *L) {
  lua_pushinteger(L, stageArg(L, 1).runner->continues());
  return 1;
}

// As LuauBackend::releasePackageStage: the runner lets go (a stage cut short is wiped), and the stage is forgotten
int releaseStage(lua_State *L) {
  const int id = static_cast<int>(luaL_checkinteger(L, 1));
  const auto found = gStages.find(id);
  if (found == gStages.end()) return 0;
  found->second->runner->release(!found->second->runner->isFinished());
  gReleased.push_back(std::to_string(id));
  return 0;
}

// ---- the package's HUD ----

bool gHudVisible = false;
int gHudCleared = 0;
int gScope = 0;
int gScore = 0;

int packageHud(lua_State *L) {
  dynamic_cast<LuauScript &>(*LuauRuntime::currentGroup(L)).pushTable(L);
  lua_getfield(L, -1, "hud");
  return 1;
}

int setScope(lua_State *L) {
  lua_pushinteger(L, gScope);
  gScope = static_cast<int>(luaL_checkinteger(L, 1));
  return 1;
}

int currentScope(lua_State *L) {
  lua_pushinteger(L, gScope);
  return 1;
}

int setHudVisible(lua_State *L) {
  gHudVisible = luaL_checkinteger(L, 1) != 0;
  return 0;
}

int clearHud(lua_State *) {
  ++gHudCleared;
  return 0;
}

int getScore(lua_State *L) {
  lua_pushinteger(L, gScore);
  return 1;
}

int zero(lua_State *L) {
  lua_pushinteger(L, 0);
  return 1;
}

int noPlayer(lua_State *L) {
  lua_pushinteger(L, -1);
  return 1;
}

const NativeEntry STAGE_ENTRIES[] = {
  {"startStage", startStage},         {"tickStage", tickStage},         {"stageFinished", stageFinished},
  {"stageResult", stageResult},       {"terminateStage", terminateStage}, {"pauseStage", pauseStage},
  {"stagePaused", stagePaused},       {"stageIsReplay", stageIsReplay}, {"stagePlayerName", stagePlayerName},
  {"stageHeld", stageHeld},           {"closeStage", closeStage},       {"continueStage", continueStage},
  {"stageContinues", stageContinues}, {"releaseStage", releaseStage},
  {"stageEndState", stageEndState},     {"packageHud", packageHud},
};
const NativeEntry NATIVE_ENTRIES[] = {
  {"Dnh_Graphics_HoldTransition", holdTransition},
  {"Dnh_Graphics_ReleaseTransition", releaseTransition},
  {"Dnh_Graphics_ClearTransition", clearTransition},
  {"Dnh_World_SetScope", setScope},
  {"Dnh_World_SetHudVisible", setHudVisible},
  {"Dnh_World_ClearHud", clearHud},
  {"currentScope", currentScope},
  {"Stg_Info_GetScore", getScore},
  {"Stg_Info_GetGraze", zero},
  {"Stg_Info_GetPoint", zero},
  {"Stg_GetPlayerObjectID", noPlayer},
};
const NativeEntry REPLAY_ENTRIES[] = {{"startAreas", startAreas}, {"setStartAreas", setStartAreas}, {"markRecorded", markRecorded}};
const NativeLibrary LIBRARIES[] = {{"stage", STAGE_ENTRIES}, {"native", NATIVE_ENTRIES}, {"replay", REPLAY_ENTRIES}};

// A package: `body` runs as its main loop, with Stages, Enums and Flow in scope
struct Package {
  TempDir dir;
  LuauRuntime runtime{dir.path(), FileAccessLevel::GAME, {path_t{DNH_TEST_STDLIB_DIR}}, LIBRARIES};
  Lines log;
  LuauScript *script{nullptr};

  explicit Package(const Str body) {
    gStages.clear();
    gNextStage = 1;
    gReleased.clear();
    gEvents.clear();
    gReplays.clear();
    gHudVisible = false;
    gHudCleared = gScope = gScore = 0;
    runtime.setPrintHandler([this](bool, const String &text) { log.push_back(text); });
    const String source = String{R"lua(
      local Stages = require("@std/stages")
      local Enums = require("@std/enums")
      local Flow = require("@std/flow")
      return { mainLoop = function(self)
    )lua"} + String{body} + "\nend }";
    script = runtime.loadSource("package.lua", source);
    REQUIRE(script != nullptr);
  }

  void tick(const int count = 1) {
    for (int i = 0; i < count; ++i) script->tick();
  }

  [[nodiscard]] FakeStage &stage(const int id = 1) const { return *gStages.at(id); }
  [[nodiscard]] static String calls(const FakeStage &s) { String all; for (const String &c : s.host.calls) all += c + ","; return all; }
  [[nodiscard]] bool printed(const Str what) const { return ranges::find(log, String{what}) != log.end(); }
};
} // namespace

TEST_CASE("stages: without holdWhenOver a stage whose player is out is torn down and released") {
  Package p(R"lua(
    local run = Stages.start("s.lua")
    Flow.await(run)
    print("result", run:result(), run:isHeld())
    while true do yield() end
  )lua");
  p.tick(5);
  p.stage().host.out = true;
  p.tick(4); // seen, the script's tasks cut, finished on the next frame, then awaited

  CHECK(Package::calls(p.stage()) == "ended,reset,ended,"); // (the release that follows ends it once more, as it always has)
  CHECK(gReleased == Lines{"1"});
}

TEST_CASE("stages: a held stage stays frozen with its script until close, which tears it down") {
  Package p(R"lua(
    local run = Stages.start("s.lua", { holdWhenOver = true })
    Flow.await(run)
    print("over", run:result(), run:isHeld())
    for _ = 1, 10 do yield() end
    run:close()
    print("closed", run:result(), run:isHeld(), run:isFinished())
    while true do yield() end
  )lua");
  p.tick(5);
  FakeStage &stage = p.stage();
  stage.host.out = true;
  p.tick(2);
  CHECK(p.printed("over\t2\ttrue"));
  CHECK(stage.runner->isHeld());
  CHECK(stage.host.frozen);
  const int ran = stage.scriptFrames;

  p.tick(5);
  CHECK(stage.scriptFrames == ran); // held: nothing of it runs
  CHECK(stage.host.calls.empty());  // and nothing is torn down yet
  CHECK(gReleased.empty());

  p.tick(10);
  CHECK(p.printed("closed\t2\tfalse\ttrue"));
  CHECK_FALSE(stage.host.frozen);
  CHECK(Package::calls(stage) == "ended,reset,ended,");
  CHECK(gReleased == Lines{"1"});
}

TEST_CASE("stages: a continue brings the player back and the same stage goes on") {
  Package p(R"lua(
    local run = Stages.start("s.lua", { holdWhenOver = true })
    Flow.await(run)
    print("continued", run:continue(3), run:result(), run:isHeld())
    Flow.await(run)
    print("over again", run:continues())
    run:close()
    print("continues after close", run:continues())
    while true do yield() end
  )lua");
  p.tick(3);
  FakeStage &stage = p.stage();
  stage.host.out = true;
  p.tick(2);
  CHECK(p.printed("continued\ttrue\t0\tfalse"));
  CHECK(stage.host.lives == 3);
  CHECK_FALSE(stage.host.frozen);

  const int ran = stage.scriptFrames;
  p.tick(3);
  CHECK(stage.scriptFrames == ran + 3); // its script was never cut: it carries on

  stage.host.out = true;
  p.tick(2);
  CHECK(p.printed("over again\t1"));
  CHECK(p.printed("continues after close\t1"));
  CHECK(gReleased == Lines{"1"});
}

TEST_CASE("stages: starting the next stage closes a held one, and play closes its own") {
  Package p(R"lua(
    local first = Stages.start("a.lua", { holdWhenOver = true })
    Flow.await(first)
    local second = Stages.start("b.lua")
    print("first", first:isHeld(), first:isFinished())
    second:terminate()
    print("played", Stages.play("c.lua", { holdWhenOver = true }))
    while true do yield() end
  )lua");
  p.tick(2);
  p.stage(1).host.out = true;
  p.tick(2);
  CHECK(p.printed("first\tfalse\ttrue"));
  CHECK(Package::calls(p.stage(1)) == "ended,reset,ended,");

  p.tick(2);
  p.stage(3).host.out = true;
  p.tick(2);
  CHECK(p.printed("played\t2"));
  CHECK(Package::calls(p.stage(3)) == "ended,reset,ended,");
  CHECK(gReleased == Lines{"1", "2", "3"});
}

TEST_CASE("stages: terminating a held stage closes it, and a held stage cannot be paused") {
  Package p(R"lua(
    local run = Stages.start("s.lua", { holdWhenOver = true })
    Flow.await(run)
    run:setPaused(false)
    print("still held", run:isHeld())
    run:terminate()
    print("terminated", run:result(), run:isHeld())
    while true do yield() end
  )lua");
  p.tick(2);
  p.stage().host.out = true;
  p.tick(2);
  CHECK(p.printed("still held\ttrue"));
  CHECK(p.printed("terminated\t2\tfalse")); // it keeps its own result
  CHECK(gReleased == Lines{"1"});
}

TEST_CASE("stages: transition holds before closing a held stage and releases after 2 ticks of the next stage") {
  Package p(R"lua(
    local first = Stages.start("a.lua", { holdWhenOver = true, transition = { fade = 12 } })
    Flow.await(first)
    local second = Stages.start("b.lua", { holdWhenOver = true, transition = { fade = 20 } })
    while true do yield() end
  )lua");

  // Frame 1: first stage started (hold called, 0 ticks yet)
  p.tick(1);
  CHECK(gEvents == Lines{"hold"});

  // Frame 2: first stage ticks once (still held)
  p.tick(1);
  CHECK(gEvents == Lines{"hold"});

  // Frame 3: first stage ticks twice -> release(12) fires
  p.tick(1);
  CHECK(gEvents == Lines{"hold", "release:12"});

  // End first stage (held) -> package starts second stage -> hold MUST happen BEFORE close:1!
  p.stage(1).host.out = true;
  p.tick(2);
  CHECK(gEvents == Lines{"hold", "release:12", "hold", "close:1"});

  // Tick second stage twice -> release(20) fires on its 2nd tick
  p.tick(2);
  CHECK(gEvents == Lines{"hold", "release:12", "hold", "close:1", "release:20"});
}

TEST_CASE("stages: carry hands the end of one stage to the next, and again to a retry of it") {
  Package p(R"lua(
    local first = Stages.start("a.lua")
    print("early", (pcall(first.endState, first)))
    yield() yield()
    first:terminate()
    local state = first:endState()
    state.life = 5 -- a copy: the run's own stays
    print("kept", first:endState().life)
    local second = Stages.start("b.lua", { carry = first:endState() })
    second:terminate()
    Stages.start("b.lua", { carry = first:endState() }):terminate()
    Stages.start("c.lua", { carry = { power = 4 } }):terminate()
    Stages.start("d.lua")
    while true do yield() end
  )lua");
  p.tick(2);
  p.stage(1).host.current = {.score = 700, .graze = 8, .point = 9, .life = 1, .spell = 2, .power = 3, .deathbombFrames = 11, .x = 120, .y = 300};
  p.tick(2);

  CHECK(p.printed("early\tfalse"));
  CHECK(p.printed("kept\t1"));
  const Lines carried{"score=700", "graze=8", "point=9", "life=1", "spell=2", "power=3", "deathbombFrames=11", "x=120", "y=300"};
  CHECK(p.stage(2).host.carried == carried);
  CHECK(p.stage(3).host.carried == carried);
  CHECK(p.stage(4).host.carried == Lines{"score=0", "graze=0", "point=0", "life=2", "spell=3", "power=4", "deathbombFrames=15"});
  CHECK(p.stage(5).host.carried.empty());
}

TEST_CASE("stages: a carry that is no stage state is refused before anything starts") {
  Package p(R"lua(
    print("typo", (pcall(Stages.start, "a.lua", { carry = { lives = 3 } })))
    print("text", (pcall(Stages.start, "a.lua", { carry = { life = "3" } })))
    print("areas", (pcall(Stages.start, "a.lua", { carryAreas = { 3 } })))
    print("one area", (pcall(Stages.start, "a.lua", { carryAreas = "run" })))
    print("number", (pcall(Stages.start, "a.lua", { carry = 3 })))
    while true do yield() end
  )lua");
  p.tick();
  CHECK(p.printed("typo\tfalse"));
  CHECK(p.printed("text\tfalse"));
  CHECK(p.printed("number\tfalse"));
  CHECK(p.printed("areas\tfalse"));
  CHECK(p.printed("one area\tfalse"));
  CHECK(gStages.empty());
  CHECK(gEvents.empty());
}

TEST_CASE("stages: a recording keeps the named areas as they are at the start, and playing it back puts them back") {
  Package p(R"lua(
    local CommonData = require("@std/commondata")
    local run, other = CommonData.area("run"), CommonData.area("other")
    local recording = { id = 7 }
    run:set("gauge", 40)
    other:set("best", 1)
    Stages.start("a.lua", { replay = recording, carryAreas = { "run", "new" } }):terminate()

    replay.markRecorded(recording.id)
    run:set("gauge", 99)
    run:set("later", true)
    other:set("best", 2)
    CommonData.area("new"):set("x", 1)
    Stages.start("a.lua", { replay = recording }):terminate() -- (nothing named: the recording knows)
    print("back", run:get("gauge"), run:has("later"), other:get("best"), CommonData.area("new"):has("x"))

    run:set("gauge", 5)
    Stages.start("a.lua", { carryAreas = { "run" } }):terminate() -- without a replay they are just there
    print("as it is", run:get("gauge"))
    while true do yield() end
  )lua");
  p.tick();
  CHECK(p.printed("back\t40\tfalse\t2\tfalse"));
  CHECK(p.printed("as it is\t5"));
  CHECK(gReplays.at(7).areas.size() == 2);
}

namespace {
// A package's HUD that prints what happens to it; `self` is the package
constexpr Str LOGGING_HUD = R"lua(
    local Hud = require("@std/hud")
    local Logging = Hud.define()
    function Logging:create() print("create", native.currentScope()) end
    function Logging:stageStarted() print("stage") end
    function Logging:update(state) print("update", state.score, state.isHeld, state.isPaused) end
    self.hud = Logging.new()
)lua";

String withHud(const Str body) { return String{LOGGING_HUD} + String{body}; }
} // namespace

TEST_CASE("stages: a package's HUD is made once and goes on from stage to stage, and hides when none follows") {
  Package p(withHud(R"lua(
    local first = Stages.start("a.lua", { holdWhenOver = true, transition = true })
    Flow.await(first)
    yield()
    local second = Stages.start("b.lua", { holdWhenOver = true, transition = true })
    Flow.await(second)
    second:close()
    while true do yield() end
  )lua"));
  p.tick();
  CHECK_FALSE(gHudVisible); // the stage has only been started
  CHECK(p.stage(1).packageHud); // and makes none of its own
  CHECK(gEvents == Lines{"hold"}); // the HUD is not on screen yet: the picture covers everything

  gScore = 10;
  p.tick();
  CHECK(gHudVisible);
  CHECK(p.log == Lines{"create\t2", "stage", "update\t10\tfalse\tfalse"}); // what it makes is the HUD's
  CHECK(gScope == 0);

  p.stage(1).host.out = true;
  p.tick(2); // the stage ends and is held; the package waits a frame
  CHECK(p.log.back() == "update\t10\ttrue\tfalse");
  p.log.clear();
  gEvents.clear();
  p.tick(); // the next one takes over
  CHECK(gHudVisible);
  CHECK(gEvents == Lines{"hold frame", "close:1"}); // the HUD stays live

  gScore = 25;
  p.tick();
  CHECK(p.log == Lines{"stage", "update\t25\tfalse\tfalse"}); // not made again
  CHECK(gHudVisible);

  p.stage(2).host.out = true;
  p.tick();
  CHECK(gHudVisible);
  p.tick(); // closed by the package: gone at once
  CHECK_FALSE(gHudVisible);
  p.log.clear();
  p.tick(3);
  CHECK(p.log.empty());
  CHECK(gHudCleared == 0);
}

TEST_CASE("stages: the HUD does not blink between a stage that is not held and the next") {
  Package p(withHud(R"lua(
    local first = Stages.start("a.lua")
    Flow.await(first)
    local second = Stages.start("b.lua")
    for _ = 1, 3 do yield() end
    second:terminate()
    yield()
    local third = Stages.start("c.lua")
    for _ = 1, 3 do yield() end
    third:terminate()
    while true do yield() end
  )lua"));
  p.tick(3);
  p.stage(1).host.out = true;
  bool blinked = false;
  while (gStages.size() < 3) {
    p.tick();
    blinked = blinked || !gHudVisible;
  }
  p.tick(2);
  CHECK_FALSE(blinked);
  CHECK(gHudVisible);

  p.tick(3); // the last is terminated and nothing follows
  CHECK_FALSE(gHudVisible);
}

TEST_CASE("stages: the HUD goes on while the stage is paused, and visible = false hides it") {
  Package p(withHud(R"lua(
    local run = Stages.start("a.lua")
    yield() yield()
    run:setPaused(true)
    yield()
    self.hud.visible = false
    while true do yield() end
  )lua"));
  p.tick(3);
  CHECK(p.log.back() == "update\t0\tfalse\ttrue");
  CHECK(gHudVisible);
  p.tick();
  CHECK_FALSE(gHudVisible);
}

TEST_CASE("stages: a stage with an interface of its own hides the package's HUD") {
  Package p(withHud(R"lua(
    local first = Stages.start("a.lua", { holdWhenOver = true })
    Flow.await(first)
    local second = Stages.start("custom.lua", { holdWhenOver = true, transition = true })
    Flow.await(second)
    Stages.start("b.lua", { transition = { area = "frame" } })
    while true do yield() end
  )lua"));
  p.tick(3);
  CHECK(gHudVisible);
  p.stage(1).host.out = true;
  p.tick(2);
  CHECK_FALSE(gHudVisible);
  CHECK(gEvents == Lines{"hold frame", "close:1", "hold"}); // the picture covers the HUD's place too
  p.tick(2);
  CHECK_FALSE(gHudVisible);

  p.stage(2).host.out = true;
  gEvents.clear();
  p.tick(3);
  CHECK(gHudVisible); // back for the next
  CHECK(gEvents.front() == "hold frame"); // asked for
}

TEST_CASE("stages: another HUD takes the place of the first, and what is none is refused") {
  Package p(withHud(R"lua(
    Stages.start("a.lua")
    yield() yield()
    self.hud = Logging.new()
    yield()
    print("spawn early", (pcall(Logging.spawn, Logging.new(), print)))
    self.hud = {}
    print("no hud", (pcall(Stages.start, "b.lua")))
    self.hud = nil
    print("area", (pcall(Stages.start, "b.lua", { transition = { area = "all" } })))
    while true do yield() end
  )lua"));
  p.tick(3);
  CHECK(gHudCleared == 1);
  CHECK(ranges::count(p.log, String{"create\t2"}) == 2);
  p.tick();
  CHECK(p.printed("spawn early\tfalse"));
  CHECK(p.printed("no hud\tfalse"));
  CHECK(p.printed("area\tfalse"));
  CHECK(gHudCleared == 2);
  CHECK_FALSE(gHudVisible);
  CHECK(gStages.size() == 1);
}

TEST_CASE("stages: a HUD's own tasks outlast the stage, and what they make is the HUD's") {
  Package p(R"lua(
    local Hud = require("@std/hud")
    local Flashing = Hud.define()
    function Flashing:create()
      self:spawn(function(name)
        for i = 1, 4 do
          print(name, i, native.currentScope())
          yield()
        end
      end, "flash")
    end
    self.hud = Flashing.new()
    local first = Stages.start("a.lua")
    yield() yield() yield()
    first:terminate()
    Stages.start("b.lua")
    while true do yield() end
  )lua");
  p.tick(8);
  CHECK(p.log == Lines{"flash\t1\t2", "flash\t2\t2", "flash\t3\t2", "flash\t4\t2"});
}

TEST_CASE("stages: a package without a HUD leaves the stages theirs") {
  Package p(R"lua(
    Stages.start("a.lua", { transition = true })
    while true do yield() end
  )lua");
  p.tick(4);
  CHECK_FALSE(p.stage(1).packageHud);
  CHECK(gEvents == Lines{"hold", "release:16"});
}
