#pragma once

#include "danmakufu/core/Time.hpp"

namespace danmakufu {
struct DnhConfiguration;
//*******************************************************************
// FpsRegulator
//*******************************************************************
class FpsRegulator {
public:
  virtual ~FpsRegulator() = default;
  virtual int fps() = 0;
};

//*******************************************************************
// BaseFpsController
//*******************************************************************
class BaseFpsController {
protected:
  int mFps{60};

  bool mCriticalFrame{true};
  bool mFastMode{false};

  size_t mFastModeFps{1200};

  Vec<Box<FpsRegulator>> mFpsRegulators;

public:
  virtual ~BaseFpsController() = default;

  virtual void fps(const int fps) { mFps = fps; }

  virtual int fps() const { return mFps; }

  virtual Pair<bool, bool> advance() = 0;

  virtual void criticalFrame() { mCriticalFrame = true; }

  virtual float currentFps() = 0;

  virtual float currentWorkFps() { return currentFps(); }

  virtual float currentRenderFps() { return currentFps(); }

  virtual bool isFastMode() const { return mFastMode; }

  virtual void isFastMode(const bool b) { mFastMode = b; }

  virtual void fastModeRate(const size_t fpsRate) { mFastModeFps = fpsRate; }

  virtual void addFpsRegulator(Box<FpsRegulator> &&reg) { mFpsRegulators.emplace_back(MOVE(reg)); }

  virtual void removeFpsRegulator(const FpsRegulator *obj);

  virtual int regulatedFps() const;
};

//*******************************************************************
// StaticFpsController
//*******************************************************************
class StaticFpsController final : public BaseFpsController {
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
class VariableFpsController final : public BaseFpsController {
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
// FpsController
//*******************************************************************
class FpsController final : public BaseFpsController {
  friend class Engine; // the one owner: engine().fps()

  FpsController() = default;

  SDL::Scancode mFastModeKey;
  Rc<BaseFpsController> mController;

public:
  void initialize(const DnhConfiguration &config);

  void fps(const int fps) override { mController->fps(fps); }

  int fps() const override { return mController->fps(); }

  Pair<bool, bool> advance() override { return mController->advance(); }

  void criticalFrame() override { mController->criticalFrame(); }

  float currentFps() override { return mController->currentFps(); }

  float currentWorkFps() override { return mController->currentWorkFps(); }

  float currentRenderFps() override { return mController->currentRenderFps(); }

  bool isFastMode() const override { return mController->isFastMode(); }

  void isFastMode(const bool b) override { mController->isFastMode(b); }

  void fastModeRate(const size_t rate) override { mController->fastModeRate(rate); }

  void addFpsRegulator(Box<FpsRegulator> &&obj) override { mController->addFpsRegulator(MOVE(obj)); }

  void removeFpsRegulator(const FpsRegulator *obj) override { mController->removeFpsRegulator(obj); }

  int regulatedFps() const override { return mController->regulatedFps(); }

  SDL::Scancode fastModeKey() const { return mFastModeKey; }

  void fastModeKey(const SDL::Scancode key) { mFastModeKey = key; }

  // How long the last logic frame's update (input, assets, scenes and scripts) and its drawing took, in milliseconds
  // (GetLastFrameUpdateSpeed / GetLastFrameRenderSpeed). Application::loop measures them.
  double lastUpdateMs() const { return mLastUpdateMs; }

  double lastRenderMs() const { return mLastRenderMs; }

  void lastFrameTimes(const double updateMs, const double renderMs) {
    mLastUpdateMs = updateMs;
    mLastRenderMs = renderMs;
  }

private:
  double mLastUpdateMs = 0.0;
  double mLastRenderMs = 0.0;
};
} // namespace danmakufu