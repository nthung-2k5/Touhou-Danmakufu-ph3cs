#include <doctest/doctest.h>

#include "ScriptCore/TaskScheduler.hpp"

using namespace danmakufu;

// These are the cases of the managed TaskManagerTests that concern the scheduler. The two about yielding a sub-routine ("runs
// inside the same task", "an empty sub-routine costs no frame") are not here: a sub-routine runs on the task's own call stack
// inside one resume(), so they belong to the script runtime and are tested with it.

namespace {
using Log = Vec<String>;

// A task that calls `step` with 0, 1, 2 ... on successive ticks.
class Steps final : public ITask {
public:
  explicit Steps(std::function<TaskResult(int)> step) : mStep{MOVE(step)} {}

  TaskResult resume() override { return mStep(mIndex++); }

private:
  std::function<TaskResult(int)> mStep;
  int mIndex{0};
};

Box<ITask> steps(std::function<TaskResult(int)> step) { return std::make_unique<Steps>(MOVE(step)); }

const TaskResult YIELD{TaskStatus::Yielded, {}};
const TaskResult DONE{TaskStatus::Finished, {}};

// Logs "<name><i>" and yields, `count` times, then finishes - the managed tests' Record().
Box<ITask> record(Log &log, String name, const int count) {
  return steps([&log, name = MOVE(name), count](const int i) {
    if (i >= count) return DONE;
    log.push_back(name + std::to_string(i));
    return YIELD;
  });
}

// Never finishes; says so when it is destroyed.
class Endless final : public ITask {
public:
  explicit Endless(bool &disposed) : mDisposed{disposed} {}
  ~Endless() override { mDisposed = true; }

  TaskResult resume() override { return YIELD; }

private:
  bool &mDisposed;
};
} // namespace

TEST_CASE("tasks: a task advances once per tick and is dropped when it finishes") {
  Log log;
  TaskScheduler tasks;
  tasks.add(record(log, "a", 2));
  CHECK(tasks.count() == 1);

  tasks.tick();
  CHECK(log == Log{"a0"});
  tasks.tick();
  CHECK(log == Log{"a0", "a1"});
  CHECK(tasks.count() == 1); // finished its body but not yet observed as finished

  tasks.tick();
  CHECK(tasks.count() == 0);
}

TEST_CASE("tasks: tasks run in creation order every tick") {
  Log log;
  TaskScheduler tasks;
  tasks.add(record(log, "a", 2));
  tasks.add(record(log, "b", 2));
  tasks.add(record(log, "c", 2));

  tasks.tick();
  tasks.tick();

  CHECK(log == Log{"a0", "b0", "c0", "a1", "b1", "c1"});
}

TEST_CASE("tasks: a task added mid-tick first runs on the next tick") {
  Log log;
  TaskScheduler tasks;

  tasks.add(steps([&](const int i) {
    if (i == 0) {
      log.push_back("spawner");
      tasks.add(record(log, "child", 1));
      return YIELD;
    }
    if (i == 1) {
      log.push_back("spawner-again");
      return YIELD;
    }
    return DONE;
  }));

  tasks.tick();
  CHECK(log == Log{"spawner"}); // the child exists but has not run yet
  CHECK(tasks.count() == 2);

  tasks.tick();
  CHECK(log == Log{"spawner", "spawner-again", "child0"});
}

TEST_CASE("tasks: a failing task ends without stopping the others") {
  Log log;
  TaskScheduler tasks;

  tasks.add(steps([](const int i) -> TaskResult {
    if (i == 0) return YIELD;
    return {TaskStatus::Failed, "boom"};
  }));
  tasks.add(record(log, "ok", 3));

  tasks.tick();
  tasks.tick(); // the first task fails here
  tasks.tick();

  CHECK(log == Log{"ok0", "ok1", "ok2"});
  CHECK(tasks.count() == 1);
}

TEST_CASE("tasks: a task that throws is dropped like one that fails") {
  Log log;
  TaskScheduler tasks;

  tasks.add(steps([](const int i) -> TaskResult {
    if (i == 0) return YIELD;
    throw std::runtime_error("boom");
  }));
  tasks.add(record(log, "ok", 3));

  tasks.tick();
  tasks.tick();
  tasks.tick();

  CHECK(log == Log{"ok0", "ok1", "ok2"});
  CHECK(tasks.count() == 1);
}

TEST_CASE("tasks: requestStop ends everything at the end of the current tick") {
  Log log;
  TaskScheduler tasks;

  tasks.add(steps([&](const int i) {
    if (i == 0) {
      log.push_back("stop");
      tasks.requestStop();
      return YIELD;
    }
    log.push_back("never");
    return DONE;
  }));
  tasks.add(record(log, "other", 5));

  tasks.tick();
  CHECK(log == Log{"stop", "other0"}); // the rest of the tick still runs
  CHECK(tasks.count() == 0);

  tasks.tick();
  CHECK(log == Log{"stop", "other0"});
}

TEST_CASE("tasks: clear disposes running and pending tasks") {
  bool runningDisposed = false;
  bool pendingDisposed = false;

  TaskScheduler tasks;
  tasks.add(std::make_unique<Endless>(runningDisposed));
  tasks.tick();
  tasks.add(std::make_unique<Endless>(pendingDisposed));
  CHECK(tasks.count() == 2);

  tasks.clear();

  CHECK(tasks.count() == 0);
  CHECK(runningDisposed);
  CHECK(pendingDisposed);
}

TEST_CASE("tasks: clear from inside a tick waits for the tick to end") {
  Log log;
  TaskScheduler tasks;

  tasks.add(steps([&](int) {
    log.push_back("clearing");
    tasks.clear(); // must not destroy the task that is running
    log.push_back("still here");
    return YIELD;
  }));
  tasks.add(record(log, "other", 2));

  tasks.tick();

  CHECK(log == Log{"clearing", "still here", "other0"});
  CHECK(tasks.count() == 0);
}

TEST_CASE("tasks: destroying the scheduler disposes its tasks") {
  bool disposed = false;
  {
    TaskScheduler tasks;
    tasks.add(std::make_unique<Endless>(disposed));
    tasks.tick();
  }
  CHECK(disposed);
}
