#pragma once

namespace danmakufu {
class FpsRegulator;

//*******************************************************************
// FpsController
//*******************************************************************
class FpsController {
protected:
  int mFps{60};

  bool mCriticalFrame{true};
  bool mFastMode{false};

  size_t mFastModeFps{1200};

  Vec<Box<FpsRegulator>> mFpsRegulators;

public:
  virtual ~FpsController() = default;

  virtual void fps(const int fps) { mFps = fps; }

  virtual int fps() { return mFps; }

  virtual Pair<bool, bool> advance() = 0;

  virtual void criticalFrame() { mCriticalFrame = true; }

  virtual float currentFps() = 0;

  virtual float currentWorkFps() { return currentFps(); }

  virtual float currentRenderFps() { return currentFps(); }

  bool isFastMode() const { return mFastMode; }

  void isFastMode(const bool b) { mFastMode = b; }

  void fastModeRate(const size_t fpsRate) { mFastModeFps = fpsRate; }

  void addFpsRegulator(Box<FpsRegulator> &&reg) { mFpsRegulators.emplace_back(MOVE(reg)); }

  void removeFpsRegulator(const FpsRegulator *obj);

  int regulatedFps() const;
};

//*******************************************************************
// StaticFpsController
//*******************************************************************
class StaticFpsController final : public FpsController {
  float mCurrentFps{60};

  size_t mSkipRate{0};
  size_t mSkipCount{0};

  Clock::time_point mPreviousTime;
  Clock::time_point mPreviousRenderTime;
  stdch::nanoseconds mAccumulatedTime{0ns};

  Clock::time_point mTimeSincePreviousFpsUpdate;

  stdch::nanoseconds mFpsWindowAccum{0ns};
  size_t mFpsWindowFrames{0};

public:
  StaticFpsController();
  ~StaticFpsController() override = default;

  Pair<bool, bool> advance() override;

  void criticalFrame() override;

  void skipRate(const size_t value) {
    mSkipRate = value;
    mSkipCount = 0;
  }

  float currentFps() override { return mCurrentFps; }

  float currentWorkFps() override { return mCurrentFps; }

  float currentRenderFps() override { return currentFps(); }
};

//*******************************************************************
// VariableFpsController
//*******************************************************************
class VariableFpsController final : public FpsController {
  float mCurrentUpdateFps{0};
  float mCurrentRenderFps{0};
  bool mFrameRendered{false};

  size_t mSkipCount{0};

  Clock::time_point mPreviousTime;
  Clock::time_point mPreviousUpdateTime;
  Clock::time_point mPreviousRenderTime;

  stdch::nanoseconds mAccumulatedUpdateTime{0ns};
  stdch::nanoseconds mAccumulatedRenderTime{0ns};

  Clock::time_point mTimeSincePreviousFpsUpdate;

  stdch::nanoseconds mFpsWindowUpdateAccum{0ns};
  size_t mFpsWindowUpdateFrames{0};

  stdch::nanoseconds mFpsWindowRenderAccum{0ns};
  size_t mFpsWindowRenderFrames{0};

public:
  VariableFpsController();
  ~VariableFpsController() override = default;

  Pair<bool, bool> advance() override;

  void criticalFrame() override;

  float currentFps() override { return currentWorkFps(); }

  float currentWorkFps() override { return mCurrentUpdateFps; };

  float currentRenderFps() override { return mCurrentRenderFps; };
};

//*******************************************************************
// FpsRegulator
//*******************************************************************
class FpsRegulator {
public:
  virtual ~FpsRegulator() = default;
  virtual int fps() = 0;
};
} // namespace danmakufu