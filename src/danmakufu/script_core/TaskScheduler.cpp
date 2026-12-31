#include "danmakufu/script_core/TaskScheduler.hpp"

#include "danmakufu/core/Log.hpp"

using namespace danmakufu;

TaskScheduler::~TaskScheduler() {
  mTicking = false;
  mStarting = 0;
  clear();
}

void TaskScheduler::add(Box<ITask> task) { mPending.push_back(MOVE(task)); }

void TaskScheduler::tick() {
  // Appended in the order they were queued, so creation order is the running order even when several tasks were queued
  // before any of them first ran.
  for (Box<ITask> &task : mPending) mRunning.push_back(MOVE(task));
  mPending.clear();

  mTicking = true;
  for (auto it = mRunning.begin(); it != mRunning.end();) {
    // A task's step may add tasks, but only ever to mPending, so this node and the next stay valid.
    const auto next = std::next(it);

    TaskResult result;
    try {
      result = (*it)->resume();
    } catch (const std::exception &e) {
      result = {TaskStatus::Failed, e.what()};
    } catch (...) {
      result = {TaskStatus::Failed, "unknown error"};
    }

    if (result.status == TaskStatus::Failed) DNH_LOG_ERROR("Task threw: {}", result.error);
    if (result.status != TaskStatus::Yielded) mRunning.erase(it);

    it = next;
  }
  mTicking = false;

  if (mStopRequested) {
    mStopRequested = false;
    clear();
  }
}

void TaskScheduler::clear() {
  if (mTicking) {
    // A task cannot be destroyed while it is running: end everything once the tick is over.
    mStopRequested = true;
    return;
  }
  if (mStarting > 0) {
    mClearAfterStart = true;
    return;
  }

  mRunning.clear();
  mPending.clear();
}
