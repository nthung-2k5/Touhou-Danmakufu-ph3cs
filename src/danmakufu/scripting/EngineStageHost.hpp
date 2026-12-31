#pragma once

#include "danmakufu/script_core/StageRules.hpp"

namespace danmakufu {
//****************************************************************************
// EngineStageHost
//	What a stage run needs of the engine, over the engine's C ABI: the part of IStageHost that is the same whatever language the stage is
//	written in. LuauStage and the managed runs (interop/StageRunInterop) add what only they know: whether the script is over or has closed
//	the stage.
//****************************************************************************
class EngineStageHost : public IStageHost {
public:
  // Gives the stage and its player this state, over what the player script set (what was carried over from the stage before).
  static void applyState(const StageState &state);

  [[nodiscard]] bool playerIsOut() const override;
  [[nodiscard]] i64 score() const override;
  [[nodiscard]] i64 graze() const override;
  [[nodiscard]] StageState state() const override;
  [[nodiscard]] StageTrace::Frame traceFrame(i32 frame) const override;
  void setFrozen(bool frozen) override;
  void setSlowSkip(bool skip) override;
  void resetStage() override;
  [[nodiscard]] u32 randSeed() const override;
  void setRandSeed(u32 seed) override;
  void replayRecord() override;
  void replayPlay(Span<const u32> keys) override;
  void replayStop() override;
  [[nodiscard]] Vec<u32> replayRecorded() const override;
  [[nodiscard]] Option<String> replayPrograms() const override;
  bool continuePlayer(double lives) override;
};
} // namespace danmakufu
