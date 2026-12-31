#include "danmakufu/interop/StageRunInterop.hpp"

#include "danmakufu/scripting/EngineStageHost.hpp"

#include <map>

using namespace danmakufu;

namespace {
// What the managed side has to say about its stage comes with each call.
class ManagedStageHost final : public EngineStageHost {
public:
  bool closed{false};
  bool done{false};

  [[nodiscard]] bool stageClosed() const override { return closed; }
  [[nodiscard]] bool scriptDone() const override { return done; }
  void stageEnded() override {} // (the managed framework is torn down by the managed run)
};

struct ManagedRun {
  ManagedStageHost host;
  Option<StageReplay> replay;
  Option<StageTrace> trace;
  StageRules rules;

  ManagedRun(Option<StageReplay> stageReplay, Option<StageTrace> stageTrace)
      : replay{MOVE(stageReplay)}, trace{MOVE(stageTrace)}, rules{host, replay ? &*replay : nullptr, trace ? &*trace : nullptr} {}
};

std::map<int32_t, Box<ManagedRun>> sRuns;
int32_t sNextRun = 1;
Option<StageTrace> sArmedTrace;

ManagedRun *findRun(const int32_t run) {
  const auto found = sRuns.find(run);
  return found == sRuns.end() ? nullptr : found->second.get();
}

int32_t answer(const StageAction action) { return static_cast<int32_t>(action); }
} // namespace

int32_t Stg_Run_Create(
  const int32_t replayMode, const uint32_t seed, const uint32_t *keys, const int32_t count, const int32_t resetStage, const int32_t holdWhenOver
) {
  Option<StageReplay> replay;
  if (replayMode != 0) replay.emplace();
  if (replayMode == 2 && keys && count > 0) {
    replay->seed = seed;
    replay->keys.assign(keys, keys + count);
  }

  auto run = std::make_unique<ManagedRun>(MOVE(replay), std::exchange(sArmedTrace, {}));
  run->rules.setResetStageOnFinish(resetStage != 0);
  run->rules.setHoldWhenOver(holdWhenOver != 0);
  StageRules::startReplay(run->host, run->replay ? &*run->replay : nullptr);

  const int32_t id = sNextRun++;
  sRuns[id] = MOVE(run);
  return id;
}

void Stg_Run_Destroy(const int32_t run) { sRuns.erase(run); }

int32_t Stg_Run_BeginFrame(const int32_t run, const int32_t stageClosed) {
  ManagedRun *found = findRun(run);
  if (!found) return 0;
  found->host.closed = stageClosed != 0;
  return answer(found->rules.beginFrame());
}

int32_t Stg_Run_EndFrame(const int32_t run, const int32_t scriptDone) {
  ManagedRun *found = findRun(run);
  if (!found) return 0;
  found->host.done = scriptDone != 0;
  return answer(found->rules.endFrame());
}

int32_t Stg_Run_Terminate(const int32_t run) {
  ManagedRun *found = findRun(run);
  return found ? answer(found->rules.terminate()) : 0;
}

int32_t Stg_Run_Close(const int32_t run) {
  ManagedRun *found = findRun(run);
  return found ? answer(found->rules.close()) : 0;
}

int32_t Stg_Run_Continue(const int32_t run, const double lives) {
  ManagedRun *found = findRun(run);
  return found && found->rules.continueStage(lives) ? 1 : 0;
}

int32_t Stg_Run_BeginRelease(const int32_t run) {
  ManagedRun *found = findRun(run);
  return found && found->rules.beginRelease() ? 1 : 0;
}

void Stg_Run_EndRelease(const int32_t run) {
  if (ManagedRun *found = findRun(run)) found->rules.endRelease();
}

int32_t Stg_Run_GetResult(const int32_t run) {
  const ManagedRun *found = findRun(run);
  return found ? static_cast<int32_t>(found->rules.result()) : 0;
}

int32_t Stg_Run_IsHeld(const int32_t run) {
  const ManagedRun *found = findRun(run);
  return found && found->rules.isHeld() ? 1 : 0;
}

int32_t Stg_Run_IsPaused(const int32_t run) {
  const ManagedRun *found = findRun(run);
  return found && found->rules.paused() ? 1 : 0;
}

void Stg_Run_SetPaused(const int32_t run, const int32_t paused) {
  if (ManagedRun *found = findRun(run)) found->rules.setPaused(paused != 0);
}

void Stg_Run_SetSlow(const int32_t run, const int32_t fps) {
  if (ManagedRun *found = findRun(run)) found->rules.setSlow(fps);
}

void Stg_Run_SetGameOverDelay(const int32_t run, const int32_t frames) {
  if (ManagedRun *found = findRun(run)) found->rules.setGameOverDelay(frames);
}

int32_t Stg_Run_GetEndState(const int32_t run, int64_t *counts, double *values) {
  const ManagedRun *found = findRun(run);
  if (!found || !found->rules.endState() || !counts || !values) return 0;

  const StageState &state = *found->rules.endState();
  counts[0] = state.score;
  counts[1] = state.graze;
  counts[2] = state.point;
  values[0] = state.life;
  values[1] = state.spell;
  values[2] = state.power;
  values[3] = state.deathbombFrames;
  values[4] = state.x.value_or(0);
  values[5] = state.y.value_or(0);
  return state.x && state.y ? 2 : 1;
}

void Stg_Run_ApplyState(
  const int64_t score, const int64_t graze, const int64_t point, const double life, const double spell, const double power,
  const int32_t deathbombFrames, const int32_t hasX, const double x, const int32_t hasY, const double y
) {
  StageState state{.score = score, .graze = graze, .point = point, .life = life, .spell = spell, .power = power, .deathbombFrames = deathbombFrames};
  if (hasX) state.x = x;
  if (hasY) state.y = y;
  EngineStageHost::applyState(state);
}

void Stg_Run_ArmTrace(const char *reportPath, const int32_t maxFrames) { sArmedTrace.emplace(path_t{reportPath ? reportPath : ""}, maxFrames); }

void Stg_Run_AbortTrace() {
  const Option<StageTrace> trace = std::exchange(sArmedTrace, {});
  const ManagedStageHost host;
  if (trace) (void)trace->complete(StageResult::BrokenOff, host.score(), host.graze());
}
