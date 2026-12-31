#pragma once

#include <list>
#include <utility>

namespace danmakufu {
enum class TaskStatus : u8 {
  Yielded,  // waiting for the next frame
  Finished, // ran to its end
  Failed,   // raised an error; the scheduler logs it and drops the task
};

struct TaskResult {
  TaskStatus status{TaskStatus::Yielded};
  String error; // Failed only
};

// One task: a coroutine of the script runtime that runs until its next wait. Destroying it disposes the coroutine, so
// dropping a task from the scheduler is all it takes to end it.
class ITask {
public:
  virtual ~ITask() = default;

  // Runs the task up to its next frame boundary. Called at most once per tick.
  virtual TaskResult resume() = 0;
};

//****************************************************************************
// TaskScheduler
//	One script's cooperative multitasking: the tasks a script started (its main loop is the first), advanced one step per
//	tick in the order they were added - the order the original Danmakufu ran concurrent tasks in. A task added during a tick
//	(typically by another task) only starts on the NEXT tick, never the one it was added in. A task that fails is logged and
//	dropped without affecting the others. requestStop() ends every task at the end of the current tick, which is how a script
//	closes itself. The script is over once count() reaches 0.
//
//	Sub-routines that wait (a task calling a function that yields) are not the scheduler's business: they run on the task's
//	own call stack, inside the one resume().
//****************************************************************************
class TaskScheduler {
public:
  TaskScheduler() = default;
  ~TaskScheduler();

  TaskScheduler(const TaskScheduler &) = delete;
  TaskScheduler &operator=(const TaskScheduler &) = delete;

  // Queues a task; it joins the running order on the next tick.
  void add(Box<ITask> task);

  // Advances every task by one step.
  void tick();

  // Every task ends at the end of the current tick (safe to call from inside a task).
  void requestStop() { mStopRequested = true; }

  // Disposes every running and queued task. Called from inside a tick it behaves like requestStop(); while a task is being
  // started (see StartScope) it waits until that has returned.
  void clear();

  // Tasks running or queued to start: 0 means the whole task tree has finished.
  [[nodiscard]] usize count() const { return mRunning.size() + mPending.size(); }

  // True while one of its tasks is running, in tick() or being started (a task cannot take the scheduler apart then).
  [[nodiscard]] bool busy() const { return mTicking || mStarting > 0; }

  // Held while a queued task takes its first step outside tick(), so that the step cannot destroy the task it is part of.
  class StartScope {
    TaskScheduler &mScheduler;

  public:
    explicit StartScope(TaskScheduler &scheduler) : mScheduler{scheduler} { ++mScheduler.mStarting; }
    StartScope(const StartScope &) = delete;
    StartScope &operator=(const StartScope &) = delete;
    ~StartScope() {
      if (--mScheduler.mStarting == 0 && std::exchange(mScheduler.mClearAfterStart, false)) mScheduler.clear();
    }
  };

private:
  std::list<Box<ITask>> mRunning; // a list: adding a task never invalidates the one being resumed
  Vec<Box<ITask>> mPending;
  bool mStopRequested{false};
  bool mTicking{false};
  int mStarting{0}; // how many StartScopes are open: a task's first step may start another
  bool mClearAfterStart{false};
};
} // namespace danmakufu
