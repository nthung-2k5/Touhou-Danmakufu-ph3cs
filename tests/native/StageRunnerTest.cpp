#include <doctest/doctest.h>

#include "danmakufu/script_core/StageRunner.hpp"
#include "TestSupport.hpp"

using namespace danmakufu;

namespace {
using Lines = Vec<String>;

// The engine as the runner sees it, with everything recorded.
class FakeHost final : public IStageHost {
public:
  bool closed{false};
  bool out{false};
  i64 scoreValue{0};
  i64 grazeValue{0};
  double lives{2};
  u32 seed{1234};
  Vec<u32> recorded{7, 8, 9};
  Lines calls;

  // what "the stage script is over" means here: its scheduler is empty
  const TaskScheduler *script{nullptr};

  bool stageClosed() const override { return closed; }
  bool playerIsOut() const override { return out; }
  bool scriptDone() const override { return script && script->count() == 0; }
  i64 score() const override { return scoreValue; }
  i64 graze() const override { return grazeValue; }

  StageState state() const override { return {.score = scoreValue, .graze = grazeValue, .life = lives}; }

  StageTrace::Frame traceFrame(const i32 frame) const override {
    return {.frame = frame, .score = scoreValue, .graze = grazeValue, .shots = 3};
  }

  void setFrozen(const bool frozen) override { calls.push_back(frozen ? "freeze" : "unfreeze"); }
  void resetStage() override { calls.push_back("reset"); }
  u32 randSeed() const override { return seed; }
  void setRandSeed(const u32 value) override {
    seed = value;
    calls.push_back("seed " + std::to_string(value));
  }
  void replayRecord() override { calls.push_back("record"); }
  void replayPlay(const Span<const u32> keys) override { calls.push_back("play " + std::to_string(keys.size())); }
  void replayStop() override { calls.push_back("stop"); }
  Vec<u32> replayRecorded() const override { return recorded; }
  void stageEnded() override { calls.push_back("ended"); }
  bool continuePlayer(const double lives) override {
    calls.push_back("continue " + std::to_string(static_cast<int>(lives)));
    out = false;
    return true;
  }

  bool called(const Str what) const { return ranges::find(calls, String{what}) != calls.end(); }
};

class Steps final : public ITask {
public:
  explicit Steps(std::function<TaskResult(int)> step) : mStep{MOVE(step)} {}
  TaskResult resume() override { return mStep(mIndex++); }

private:
  std::function<TaskResult(int)> mStep;
  int mIndex{0};
};

const TaskResult YIELD{TaskStatus::Yielded, {}};
const TaskResult DONE{TaskStatus::Finished, {}};

Box<ITask> forever(Lines &log, String name) {
  return std::make_unique<Steps>([&log, name = MOVE(name)](int) {
    log.push_back(name);
    return YIELD;
  });
}

// A stage with a framework task and a script task that never end
struct Stage {
  TempDir dir; // where a trace report would go
  FakeHost host;
  TaskScheduler framework;
  TaskScheduler script;
  Lines log;
  StageReplay replay;
  Option<StageTrace> trace;
  Box<StageRunner> runner;

  explicit Stage(const bool withReplay = false, const int traceFrames = -1) {
    host.script = &script;
    framework.add(forever(log, "framework"));
    script.add(forever(log, "script"));
    if (traceFrames >= 0) trace.emplace(dir / "trace.json", traceFrames);
    runner = std::make_unique<StageRunner>(host, framework, script, withReplay ? &replay : nullptr, trace ? &*trace : nullptr);
  }

  void tick(const int count = 1) {
    for (int i = 0; i < count; ++i) runner->tick();
  }
};
} // namespace

TEST_CASE("stage runner: the framework runs before the script, every frame") {
  Stage stage;
  stage.tick(2);

  CHECK(stage.log == Lines{"framework", "script", "framework", "script"});
  CHECK(stage.runner->frames() == 2);
  CHECK(stage.runner->result() == StageResult::Running);
}

TEST_CASE("stage runner: after the script ends the stage stays up for 300 frames, then it is cleared") {
  Stage stage;
  stage.script.clear(); // the script is over from the start
  stage.tick(); // the frame that sees it: the delay starts at 0 and counts this frame

  for (int i = 1; i < StageRunner::END_DELAY_FRAMES - 1; ++i) stage.tick();
  CHECK_FALSE(stage.runner->isFinished());

  stage.tick();
  CHECK(stage.runner->isFinished());
  CHECK(stage.runner->result() == StageResult::Cleared);
  CHECK(stage.runner->frames() == StageRunner::END_DELAY_FRAMES);
}

TEST_CASE("stage runner: the player going out ends the stage as soon as it is seen") {
  Stage stage;
  stage.script.clear();
  stage.tick(5);
  stage.host.out = true;
  stage.tick();

  CHECK(stage.runner->result() == StageResult::PlayerDown);
}

TEST_CASE("stage runner: with the script still running, the player going out cuts its tasks and ends the stage next frame") {
  Stage stage;
  stage.tick(3);
  stage.host.out = true;

  stage.tick(); // sees the player is out: the script's tasks are dropped, the delay starts
  CHECK_FALSE(stage.runner->isFinished());
  CHECK(stage.script.count() == 0);
  CHECK(stage.framework.count() == 1); // the framework (player, HUD) carries on

  stage.tick();
  CHECK(stage.runner->result() == StageResult::PlayerDown);
}

TEST_CASE("stage runner: closing the stage ends it at once, before the frame runs") {
  Stage stage;
  stage.tick(2);
  stage.host.closed = true;
  stage.tick();

  CHECK(stage.runner->result() == StageResult::Cleared);
  CHECK(stage.runner->frames() == 2); // the frame that saw it did not run
  CHECK(stage.log.size() == 4);

  Stage down;
  down.host.closed = true;
  down.host.out = true;
  down.tick();
  CHECK(down.runner->result() == StageResult::PlayerDown);
}

TEST_CASE("stage runner: finishing tears the stage down in order") {
  Stage stage;
  stage.runner->setResetStageOnFinish(true);
  stage.tick();
  stage.host.calls.clear();

  stage.runner->terminate();

  CHECK(stage.runner->result() == StageResult::BrokenOff);
  CHECK(stage.script.count() == 0);
  CHECK(stage.framework.count() == 0);
  CHECK(stage.host.calls == Lines{"unfreeze", "ended", "reset"});

  stage.tick(); // nothing more happens
  CHECK(stage.runner->frames() == 1);
}

TEST_CASE("stage runner: pausing freezes everything, and a finished or replayed stage cannot be paused") {
  Stage stage;
  stage.tick();
  stage.runner->setPaused(true);
  CHECK(stage.runner->paused());
  CHECK(stage.host.called("freeze"));

  stage.tick(5);
  CHECK(stage.runner->frames() == 1); // nothing advanced
  CHECK(stage.log.size() == 2);

  stage.runner->setPaused(false);
  stage.tick();
  CHECK(stage.runner->frames() == 2);

  stage.runner->terminate();
  stage.host.calls.clear();
  stage.runner->setPaused(true);
  CHECK_FALSE(stage.runner->paused());
  CHECK_FALSE(stage.host.called("freeze"));

  Stage played{true};
  played.replay.keys = {1, 2, 3};
  played.runner->startReplay();
  played.runner->setPaused(true);
  CHECK_FALSE(played.runner->paused());
}

TEST_CASE("stage runner: an empty replay records, starting from the generator's own seed") {
  Stage stage{true};
  stage.runner->startReplay();

  CHECK(stage.replay.seed == 1234);
  CHECK(stage.host.calls == Lines{"seed 1234", "record"});
  CHECK_FALSE(stage.runner->isReplay());

  stage.tick(3);
  stage.host.scoreValue = 4200;
  stage.runner->terminate();

  CHECK(stage.replay.keys == Vec<u32>{7, 8, 9}); // what the host recorded
  CHECK(stage.replay.score == 4200);
  CHECK(stage.host.called("stop"));
}

TEST_CASE("stage runner: a recorded replay restores the seed and plays its keys") {
  Stage stage{true};
  stage.replay.seed = 99;
  stage.replay.keys = {5, 6, 7, 8};
  stage.replay.score = 10;
  stage.runner->startReplay();

  CHECK(stage.runner->isReplay());
  CHECK(stage.replay.playing);
  CHECK(stage.host.calls == Lines{"seed 99", "play 4"});

  stage.host.scoreValue = 777;
  stage.runner->terminate();

  CHECK(stage.replay.keys == Vec<u32>{5, 6, 7, 8}); // a replay being watched is not rewritten
  CHECK(stage.replay.score == 10);
  CHECK(stage.host.called("stop"));
}

TEST_CASE("stage runner: the trace samples every frame and its limit ends the stage") {
  Stage stage{false, 3};
  stage.tick();
  stage.tick();
  CHECK_FALSE(stage.runner->isFinished());
  CHECK(stage.trace->frames() == 2);

  stage.tick(); // the third frame reaches the limit
  CHECK(stage.runner->result() == StageResult::BrokenOff);
  CHECK(stage.trace->frames() == 3);
  CHECK(stage.trace->peakShots() == 3);
}

TEST_CASE("stage runner: the trace report is written with the final score when the stage ends") {
  TempDir dir;
  FakeHost host;
  TaskScheduler framework;
  TaskScheduler script;
  host.script = &script;
  script.add(std::make_unique<Steps>([](int) { return YIELD; }));

  StageTrace trace{dir / "report.json", 0};
  StageRunner runner{host, framework, script, nullptr, &trace};
  runner.tick();
  host.scoreValue = 53725;
  host.grazeValue = 68;
  runner.terminate();

  const Vec<byte> written = readFile(dir / "report.json");
  const String text{reinterpret_cast<const char *>(written.data()), written.size()};
  CHECK(text.find("\"result\": \"BrokenOff\"") != String::npos);
  CHECK(text.find("\"score\": 53725") != String::npos);
  CHECK(text.find("\"graze\": 68") != String::npos);
}

TEST_CASE("stage runner: releasing a running stage ends it without a result of its own") {
  Stage stage{true};
  stage.runner->startReplay();
  stage.tick(2);
  stage.host.calls.clear();

  stage.runner->release(true);

  CHECK(stage.runner->result() == StageResult::BrokenOff);
  CHECK(stage.host.calls == Lines{"unfreeze", "ended", "stop", "reset"});
  CHECK(stage.script.count() == 0);
  CHECK(stage.framework.count() == 0);

  // a stage that already finished keeps its own result and is not "stopped" twice
  Stage done{true};
  done.runner->startReplay();
  done.host.out = true;
  done.host.closed = true;
  done.tick();
  REQUIRE(done.runner->result() == StageResult::PlayerDown);
  done.host.calls.clear();
  done.runner->release(false);
  CHECK(done.runner->result() == StageResult::PlayerDown);
  CHECK_FALSE(done.host.called("stop"));
}

// ---- holding an ended stage (a package's game over, continue and stage clear screens run over it) ----

TEST_CASE("stage runner: held, a stage whose player is out ends at once and stays frozen with everything on it") {
  Stage stage;
  stage.runner->setHoldWhenOver(true);
  stage.runner->setResetStageOnFinish(true);
  stage.tick(3);
  stage.host.out = true;
  stage.host.calls.clear();

  stage.tick(); // the frame that sees it
  CHECK(stage.runner->result() == StageResult::PlayerDown);
  CHECK(stage.runner->isHeld());
  CHECK(stage.host.calls == Lines{"unfreeze", "freeze"}); // (finishing lets go of a pause, then the hold freezes it)
  CHECK(stage.script.count() == 1); // nothing is cut or torn down
  CHECK(stage.framework.count() == 1);

  const usize logged = stage.log.size();
  stage.tick(10);
  CHECK(stage.log.size() == logged); // nothing of it runs
  CHECK(stage.runner->frames() == 4);

  stage.runner->setPaused(false); // a pause cannot let a held stage go
  CHECK(stage.host.calls.back() == "freeze");

  stage.host.calls.clear();
  stage.runner->close();
  CHECK_FALSE(stage.runner->isHeld());
  CHECK(stage.runner->result() == StageResult::PlayerDown);
  CHECK(stage.host.calls == Lines{"unfreeze", "ended", "reset"});
  CHECK(stage.script.count() == 0);
  CHECK(stage.framework.count() == 0);

  stage.host.calls.clear();
  stage.runner->close(); // only once
  CHECK(stage.host.calls.empty());
}

TEST_CASE("stage runner: held, a cleared stage waits for close after its 300 frames") {
  Stage stage;
  stage.runner->setHoldWhenOver(true);
  stage.script.clear();
  stage.tick(StageRunner::END_DELAY_FRAMES);
  CHECK(stage.runner->result() == StageResult::Cleared);
  CHECK(stage.runner->isHeld());
  CHECK(stage.framework.count() == 1); // the HUD and the player are still there
  CHECK_FALSE(stage.host.called("ended"));

  CHECK_FALSE(stage.runner->continueStage(3)); // only a player who went out can be continued
  stage.runner->close();
  CHECK(stage.host.called("ended"));
}

TEST_CASE("stage runner: a continue brings the player back and the stage goes on from where it stopped") {
  Stage stage{true};
  stage.runner->setHoldWhenOver(true);
  stage.runner->startReplay();
  stage.tick(3);
  stage.host.out = true;
  stage.tick();
  REQUIRE(stage.runner->isHeld());
  stage.host.calls.clear();

  CHECK(stage.runner->continueStage(2));
  CHECK(stage.host.calls == Lines{"continue 2", "unfreeze"});
  CHECK_FALSE(stage.runner->isHeld());
  CHECK(stage.runner->result() == StageResult::Running);
  CHECK(stage.runner->continues() == 1);
  CHECK(stage.replay.continued); // what follows is not in its keys: it cannot be saved

  stage.log.clear();
  stage.tick();
  CHECK(stage.log == Lines{"framework", "script"}); // the script's tasks were never cut
  CHECK(stage.runner->frames() == 5);

  CHECK_FALSE(stage.runner->continueStage(2)); // nothing to continue now

  // out again: held again, and continued again
  stage.host.out = true;
  stage.tick();
  CHECK(stage.runner->isHeld());
  CHECK(stage.runner->continueStage(1));
  CHECK(stage.runner->continues() == 2);
}

TEST_CASE("stage runner: a stage played back from a replay cannot be continued") {
  Stage played{true};
  played.runner->setHoldWhenOver(true);
  played.replay.keys = {1, 2, 3};
  played.runner->startReplay();
  played.host.out = true;
  played.tick();
  REQUIRE(played.runner->isHeld());
  CHECK_FALSE(played.runner->continueStage(3));
  CHECK_FALSE(played.host.called("continue 3"));
  CHECK(played.runner->isHeld());
}

TEST_CASE("stage runner: an end asked for is not held, and terminating a held stage closes it") {
  Stage stage;
  stage.runner->setHoldWhenOver(true);
  stage.tick();
  stage.runner->terminate();
  CHECK(stage.runner->result() == StageResult::BrokenOff);
  CHECK_FALSE(stage.runner->isHeld());
  CHECK(stage.host.called("ended"));

  Stage held;
  held.runner->setHoldWhenOver(true);
  held.host.out = true;
  held.tick();
  REQUIRE(held.runner->isHeld());
  held.runner->terminate();
  CHECK_FALSE(held.runner->isHeld());
  CHECK(held.runner->result() == StageResult::PlayerDown); // its own result stays
  CHECK(held.host.called("ended"));
}

TEST_CASE("stage runner: releasing a held stage tears it down and wipes it if asked to") {
  Stage stage;
  stage.runner->setHoldWhenOver(true);
  stage.runner->setResetStageOnFinish(true);
  stage.host.out = true;
  stage.tick();
  REQUIRE(stage.runner->isHeld());
  stage.host.calls.clear();

  stage.runner->release(false); // (what the backend passes for a stage that has a result)
  CHECK_FALSE(stage.runner->isHeld());
  CHECK(stage.host.calls == Lines{"unfreeze", "ended", "reset"});
  CHECK(stage.script.count() == 0);
}

TEST_CASE("stage runner: with a game over delay the stage goes on first, then it is held") {
  Stage stage;
  stage.runner->setHoldWhenOver(true);
  stage.runner->setGameOverDelay(3);
  stage.host.out = true;
  stage.tick(2);
  CHECK_FALSE(stage.runner->isFinished());
  stage.tick();
  CHECK(stage.runner->isHeld());
  CHECK(stage.runner->result() == StageResult::PlayerDown);
  CHECK(stage.script.count() == 1);
}

TEST_CASE("stage runner: the end state is what the stage had before it was torn down, and stays") {
  Stage stage;
  stage.runner->setResetStageOnFinish(true);
  stage.tick(2);
  CHECK_FALSE(stage.runner->endState().has_value()); // it still goes on

  stage.host.scoreValue = 5000;
  stage.host.lives = 1;
  stage.host.closed = true;
  stage.tick();
  stage.host.scoreValue = 0; // the native stage was wiped
  stage.runner->release(false);

  REQUIRE(stage.runner->endState().has_value());
  CHECK(stage.runner->endState()->score == 5000);
  CHECK(stage.runner->endState()->life == 1);
}

TEST_CASE("stage runner: a continued stage has no end state until it ends again, and a dropped one has") {
  Stage stage;
  stage.runner->setHoldWhenOver(true);
  stage.host.out = true;
  stage.tick();
  CHECK(stage.runner->endState().has_value());
  REQUIRE(stage.runner->continueStage(2));
  CHECK_FALSE(stage.runner->endState().has_value());

  stage.host.scoreValue = 70;
  stage.runner->release(true);
  REQUIRE(stage.runner->endState().has_value());
  CHECK(stage.runner->endState()->score == 70);
}

TEST_CASE("stage runner: a stage starts with what is carried in, and a replay with what it was recorded with") {
  const Option<StageState> carry = StageState{.score = 900, .life = 4};
  CHECK(StageRunner::startState(nullptr, carry) == carry);
  CHECK_FALSE(StageRunner::startState(nullptr, {}).has_value());

  StageReplay recording;
  CHECK(StageRunner::startState(&recording, carry) == carry);
  CHECK(recording.start == carry);

  recording.playing = true;
  CHECK(StageRunner::startState(&recording, StageState{.score = 1}) == carry); // whatever the package carries now
  CHECK(recording.start == carry);

  StageReplay fresh; // recorded without a carry: it plays back without one
  fresh.playing = true;
  CHECK_FALSE(StageRunner::startState(&fresh, carry).has_value());
}

// ---- slow motion ----

TEST_CASE("stage runner: a slowed stage runs its share of the frames evenly") {
  const auto pattern = [](const int fps, const int frames) {
    Stage stage;
    stage.runner->setSlow(fps);
    String result;
    for (int i = 0; i < frames; ++i) {
      const i32 before = stage.runner->frames();
      stage.tick();
      result += stage.runner->frames() == before ? '.' : 'R';
    }
    return result;
  };
  CHECK(pattern(30, 8) == ".R.R.R.R");
  CHECK(pattern(20, 9) == "..R..R..R");
  CHECK(pattern(45, 8) == ".RRR.RRR");
  for (const int fps : {1, 7, 59}) CHECK(ranges::count(pattern(fps, 180), 'R') == fps * 3);
}

TEST_CASE("stage runner: a continued stage goes on at the normal speed") {
  Stage stage;
  stage.runner->setHoldWhenOver(true);
  stage.runner->setSlow(30);
  stage.host.out = true;
  stage.tick(2);
  REQUIRE(stage.runner->continueStage(3));

  const i32 before = stage.runner->frames();
  stage.tick(4);
  CHECK(stage.runner->frames() == before + 4);
}
