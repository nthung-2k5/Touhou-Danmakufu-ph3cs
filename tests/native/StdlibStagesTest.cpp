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
  bool frozen{false};
  double lives{0};
  Lines calls;

  bool stageClosed() const override { return false; }
  bool playerIsOut() const override { return out; }
  bool scriptDone() const override { return false; } // the stage script never ends by itself here
  i64 score() const override { return 0; }
  i64 graze() const override { return 0; }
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
  lua_pushinteger(L, id);
  return 1;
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

int holdTransition(lua_State *) {
  gEvents.push_back("hold");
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

const NativeEntry STAGE_ENTRIES[] = {
  {"startStage", startStage},         {"tickStage", tickStage},         {"stageFinished", stageFinished},
  {"stageResult", stageResult},       {"terminateStage", terminateStage}, {"pauseStage", pauseStage},
  {"stagePaused", stagePaused},       {"stageIsReplay", stageIsReplay}, {"stagePlayerName", stagePlayerName},
  {"stageHeld", stageHeld},           {"closeStage", closeStage},       {"continueStage", continueStage},
  {"stageContinues", stageContinues}, {"releaseStage", releaseStage},
};
const NativeEntry NATIVE_ENTRIES[] = {
  {"Dnh_Graphics_HoldTransition", holdTransition},
  {"Dnh_Graphics_ReleaseTransition", releaseTransition},
  {"Dnh_Graphics_ClearTransition", clearTransition},
};
const NativeLibrary LIBRARIES[] = {{"stage", STAGE_ENTRIES}, {"native", NATIVE_ENTRIES}};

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
    runtime.setPrintHandler([this](bool, const String &text) { log.push_back(text); });
    const String source = String{R"lua(
      local Stages = require("@std/stages")
      local Enums = require("@std/enums")
      local Flow = require("@std/flow")
      return { mainLoop = function()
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
