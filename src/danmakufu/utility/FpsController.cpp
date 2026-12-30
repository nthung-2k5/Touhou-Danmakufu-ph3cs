#include "danmakufu/utility/FpsController.hpp"

#include "danmakufu/core/Time.hpp"

#include "danmakufu/configuration/DnhConfiguration.hpp"
#include "danmakufu/utility/System.hpp"

using namespace danmakufu;
using namespace stdch;

//*******************************************************************
// BaseFpsController
//*******************************************************************
void BaseFpsController::removeFpsRegulator(const FpsRegulator *obj) {
  std::erase_if(mFpsRegulators, [&](const Box<FpsRegulator> &x) { return x.get() == obj; });
}

int BaseFpsController::regulatedFps() const {
  return ranges::fold_left(mFpsRegulators, mFps, [](int fps, const auto &obj) { return std::min(fps, obj->fps()); });
}

//*******************************************************************
// StaticFpsController
//*******************************************************************
StaticFpsController::StaticFpsController()
    : mPreviousTime{System::cpuTime()}, mTimeSincePreviousFpsUpdate{time_point<Clock>{0ns}} {}

void StaticFpsController::criticalFrame() {
  mCriticalFrame = true;
  mAccumulatedTime = 0ns;
  mSkipCount = 0;
}

Pair<bool, bool> StaticFpsController::advance() {
  bool renderFrame = false;
  bool updateFrame = false;

  const int targetFps = std::min<int>(static_cast<int>(mFastMode ? mFastModeFps : std::min(mFps, regulatedFps())), 1000);
  const auto targetNs = duration<double, std::nano>(std::nano::den / static_cast<double>(targetFps));

  const auto timeCurrent = System::cpuTime();
  const auto timeDelta = timeCurrent - mPreviousTime;
  mPreviousTime = timeCurrent;

  mAccumulatedTime += timeDelta;
  mFpsWindowAccum += timeDelta; // Add to our 500ms window tracker

  if (mAccumulatedTime >= targetNs) {
    if (mCriticalFrame || mSkipRate <= 1 || mSkipCount % mSkipRate == 0) {
      renderFrame = true;
    }

    updateFrame = true;
    mFpsWindowFrames++; // Count the logic tick

    ++mSkipCount;

    const nanoseconds dCast = duration_cast<nanoseconds>(targetNs);
    mAccumulatedTime -= dCast;
    if (mAccumulatedTime > targetNs) mAccumulatedTime = dCast;
  }

  if (timeCurrent - mTimeSincePreviousFpsUpdate >= 500ms) {
    if (mFpsWindowFrames > 0) {
      const double elapsedSeconds = duration_cast<duration<double>>(mFpsWindowAccum).count();
      mCurrentFps = static_cast<float>(mFpsWindowFrames / elapsedSeconds);
    } else {
      mCurrentFps = 0.f;
    }

    // Reset the tracking variables
    mFpsWindowFrames = 0;
    mFpsWindowAccum = 0ns;
    mTimeSincePreviousFpsUpdate = timeCurrent;
  }

  mCriticalFrame = false;
  return {renderFrame, updateFrame};
}

//*******************************************************************
// VariableFpsController
//*******************************************************************
static constexpr size_t MAX_SKIP = 5; // Can only skip 5 frames consecutively

VariableFpsController::VariableFpsController()
    : mPreviousTime{System::cpuTime()}, mPreviousUpdateTime{mPreviousTime}, mPreviousRenderTime{mPreviousTime},
      mTimeSincePreviousFpsUpdate{time_point<Clock>{0ns}} {}

void VariableFpsController::criticalFrame() {
  mCriticalFrame = true;
  mSkipCount = 0;
  mAccumulatedUpdateTime = 0ns;
  mAccumulatedRenderTime = 0ns;
}

Pair<bool, bool> VariableFpsController::advance() {
  bool renderFrame = false;
  bool updateFrame = false;

  const int targetFps = std::min<int>(static_cast<int>(mFastMode ? mFastModeFps : std::min(mFps, regulatedFps())), 1000);
  const auto targetNs = duration<double, std::nano>(std::nano::den / static_cast<double>(targetFps));

  const auto currentTime = System::cpuTime();
  const auto deltaTime = currentTime - mPreviousTime;
  mPreviousTime = currentTime;

  mAccumulatedUpdateTime += deltaTime;
  mFpsWindowUpdateAccum += deltaTime; // Track time elapsed for the FPS calculation window

  if (mAccumulatedUpdateTime >= targetNs) {
    updateFrame = true;
    mFrameRendered = false; // A new update means the screen state is dirty
    mFpsWindowUpdateFrames++;

    const nanoseconds dCast = duration_cast<nanoseconds>(targetNs);
    mAccumulatedUpdateTime -= dCast;

    // Cap the "debt" to 1 frame. If we are lagging hard, this drops time
    // to intentionally slow the game down rather than spiraling.
    if (mAccumulatedUpdateTime > targetNs) mAccumulatedUpdateTime = dCast;
  }

  // If mAccumulatedUpdateTime is high (e.g., > 80% of targetNs), we are taking too long
  // and the next update tick is imminent. We should skip rendering to catch up.
  if (const bool isLagging = mAccumulatedUpdateTime > duration_cast<nanoseconds>(targetNs) * 0.8;
      mCriticalFrame || (!mFrameRendered && (mSkipCount >= MAX_SKIP || !isLagging))) {
    const auto renderDeltaTime = currentTime - mPreviousRenderTime;
    mPreviousRenderTime = currentTime;

    renderFrame = true;
    mFrameRendered = true;
    mSkipCount = 0;

    mFpsWindowRenderAccum += renderDeltaTime;
    mFpsWindowRenderFrames++;
  } else if (!mFrameRendered) {
    ++mSkipCount; // We wanted to render, but skipped it to save time
  }

  if (currentTime - mTimeSincePreviousFpsUpdate >= 500ms) {

    // Calculate Update FPS
    if (mFpsWindowUpdateFrames > 0) {
      const double updateSeconds = duration_cast<duration<double>>(mFpsWindowUpdateAccum).count();
      mCurrentUpdateFps = static_cast<float>(mFpsWindowUpdateFrames / updateSeconds);
    } else {
      mCurrentUpdateFps = 0.f;
    }

    // Calculate Render FPS
    if (mFpsWindowRenderFrames > 0) {
      const double renderSeconds = duration_cast<duration<double>>(mFpsWindowRenderAccum).count();
      mCurrentRenderFps = static_cast<float>(mFpsWindowRenderFrames / renderSeconds);
    } else {
      mCurrentRenderFps = 0.f;
    }

    // Reset the 500ms window tracking variables
    mFpsWindowUpdateFrames = 0;
    mFpsWindowUpdateAccum = 0ns;
    mFpsWindowRenderFrames = 0;
    mFpsWindowRenderAccum = 0ns;
    mTimeSincePreviousFpsUpdate = currentTime;
  }

  mCriticalFrame = false;
  return {renderFrame, updateFrame};
}

//*******************************************************************
// FpsController
//*******************************************************************
void FpsController::initialize(const DnhConfiguration &config) {
  switch (config.fpsType) {
  case RefreshRate::FPS_NORMAL:
  case RefreshRate::FPS_HALF:
  case RefreshRate::FPS_THIRD: {
    const auto controller = new StaticFpsController();
    if (config.fpsType == RefreshRate::FPS_HALF)
      controller->skipRate(2);
    else if (config.fpsType == RefreshRate::FPS_THIRD)
      controller->skipRate(3);

    mController.reset(controller);
    break;
  }
  case RefreshRate::FPS_VARIABLE: {
    mController.reset(new VariableFpsController());
    break;
  }
  default:
    std::unreachable();
  }

  fps(config.standardFps);
  fastModeKey(SDL::SCANCODE_LCTRL);
}
