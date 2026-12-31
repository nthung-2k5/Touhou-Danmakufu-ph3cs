#include "danmakufu/scripting/EngineStageHost.hpp"

#include "danmakufu/interop/ShotInterop.hpp"
#include "danmakufu/interop/StageInterop.hpp"
#include "danmakufu/interop/SystemInterop.hpp"
#include "danmakufu/interop/MovementInterop.hpp"
#include "danmakufu/interop/GraphicsInterop.hpp"
#include "danmakufu/stage/ProgramRunner.hpp"

using namespace danmakufu;

namespace {
constexpr int32_t PLAYER_STATE_END = 3; // stage::PlayerObject::STATE_END
constexpr int32_t REPLAY_OFF = 0;
constexpr int32_t REPLAY_RECORD = 1;
constexpr int32_t REPLAY_PLAY = 2;
} // namespace

bool EngineStageHost::playerIsOut() const {
  const int32_t player = Stg_GetPlayerObjectID();
  return player >= 0 && Stg_Player_GetState(player) == PLAYER_STATE_END;
}

i64 EngineStageHost::score() const { return static_cast<i64>(Stg_Info_GetScore()); }
i64 EngineStageHost::graze() const { return static_cast<i64>(Stg_Info_GetGraze()); }

StageState EngineStageHost::state() const {
  StageState result;
  result.score = Stg_Info_GetScore();
  result.graze = Stg_Info_GetGraze();
  result.point = Stg_Info_GetPoint();
  if (const int32_t player = Stg_GetPlayerObjectID(); player >= 0) {
    result.life = Stg_Player_GetLife(player);
    result.spell = Stg_Player_GetSpell(player);
    result.power = Stg_Player_GetPower(player);
    result.deathbombFrames = Stg_Player_GetRebirthFrame(player);
    result.x = Stg_Object_GetX(player);
    result.y = Stg_Object_GetY(player);
  }
  return result;
}

void EngineStageHost::applyState(const StageState &state) {
  Stg_Info_SetScore(state.score);
  Stg_Info_SetGraze(state.graze);
  Stg_Info_SetPoint(state.point);
  if (const int32_t player = Stg_GetPlayerObjectID(); player >= 0) {
    Stg_Player_SetLife(player, state.life);
    Stg_Player_SetSpell(player, state.spell);
    Stg_Player_SetPower(player, state.power);
    Stg_Player_SetRebirthFrame(player, state.deathbombFrames);
    if (state.x) Stg_Object_SetX(player, static_cast<float>(*state.x));
    if (state.y) Stg_Object_SetY(player, static_cast<float>(*state.y));
  }
}

StageTrace::Frame EngineStageHost::traceFrame(const i32 frame) const {
  StageTrace::Frame result;
  result.frame = frame;
  result.score = score();
  result.graze = graze();
  result.shots = Stg_GetShotCountAll();

  const int32_t player = Stg_GetPlayerObjectID();
  if (player >= 0) {
    result.hasPlayer = true;
    result.playerX = Stg_Object_GetX(player);
    result.playerY = Stg_Object_GetY(player);
    result.playerLife = Stg_Player_GetLife(player);
  }
  return result;
}

void EngineStageHost::setFrozen(const bool frozen) { Stg_SetPaused(frozen ? 1 : 0); }
void EngineStageHost::setSlowSkip(const bool skip) { Stg_SetSlowSkip(skip ? 1 : 0); }
void EngineStageHost::resetStage() { Stg_ResetStage(); }
u32 EngineStageHost::randSeed() const { return Stg_Rand_GetSeed(); }
void EngineStageHost::setRandSeed(const u32 seed) { Stg_Rand_SetSeed(seed); }
void EngineStageHost::replayRecord() { Stg_Replay_Start(REPLAY_RECORD, nullptr, 0); }

void EngineStageHost::replayPlay(const Span<const u32> keys) {
  Stg_Replay_Start(REPLAY_PLAY, keys.data(), static_cast<int32_t>(keys.size()));
}

void EngineStageHost::replayStop() { Stg_Replay_Start(REPLAY_OFF, nullptr, 0); }

Option<String> EngineStageHost::replayPrograms() const { return danmakufu::stage::programCatalog().replayRecord(); }

Vec<u32> EngineStageHost::replayRecorded() const {
  Vec<u32> keys(static_cast<usize>(std::max(Stg_Replay_GetFrameCount(), 0)));
  if (!keys.empty()) Stg_Replay_CopyFrames(keys.data(), static_cast<int32_t>(keys.size()));
  return keys;
}

bool EngineStageHost::continuePlayer(const double lives) {
  const int32_t player = Stg_GetPlayerObjectID();
  return player >= 0 && Stg_Player_Continue(player, lives) != 0;
}
