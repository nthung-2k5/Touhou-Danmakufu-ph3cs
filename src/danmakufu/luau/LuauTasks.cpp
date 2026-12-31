#include "danmakufu/luau/LuauRuntime.hpp"

#include "danmakufu/luau/LuauInternal.hpp"
#include "danmakufu/core/Log.hpp"

#include <chrono>
#include <cmath>
#include <cstdlib>

using namespace danmakufu;
using namespace danmakufu::luau;

LuauTask::LuauTask(LuauRuntime &runtime, TaskGroup &owner, lua_State *thread, const int ref, const int argCount,
                   TaskOwner belongsTo, std::shared_ptr<TaskState> state)
    : mRuntime{runtime}, mThread{thread}, mRef{ref}, mArgCount{argCount}, mContext{&owner, this, MOVE(belongsTo)},
      mState{MOVE(state)} {
  lua_setthreaddata(thread, &mContext);
}

LuauTask::~LuauTask() {
  mState->done = true; // however it ended: ran out, failed, cancelled, or its group was closed
  lua_setthreaddata(mThread, nullptr);
  lua_unref(mRuntime.state(), mRef); // the coroutine may now be collected
}

TaskResult LuauTask::resume() { return resumeFrom(mRuntime.state()); }

TaskResult LuauTask::resumeFrom(lua_State *from) {
  if (mEnded) return {TaskStatus::Finished, {}};
  // Cancelled, or the object or task it belongs to is gone: it ends here, at the wait it stopped in, without running again
  if (mState->cancelled) return {TaskStatus::Finished, {}};
  if (!mRuntime.ownerAlive(mContext.belongsTo)) return {TaskStatus::Finished, {}};

  if (mWait > 0) {
    --mWait;
    return {TaskStatus::Yielded, {}};
  }

  const BudgetScope budget{mRuntime};
  // DNH_PROFILE_TASKS=<ms> in the environment: name the task (by its stack) whenever one step of it takes longer than that
  static const double profileMs = [] {
    const char *value = std::getenv("DNH_PROFILE_TASKS");
    return value ? std::atof(value) : 0.0;
  }();
  const auto began = std::chrono::steady_clock::now();
  const int status = lua_resume(mThread, from, mArgCount);
  mArgCount = 0;
  if (profileMs > 0.0) {
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - began).count();
    if (ms > profileMs) {
      const char *trace = lua_debugtrace(mThread);
      DNH_LOG_INFO("Slow task step {:.1f} ms: {}", ms, trace ? trace : "(no stack)");
    }
  }

  switch (status) {
  case LUA_OK:
    return {TaskStatus::Finished, {}};
  case LUA_YIELD:
  case LUA_BREAK:
    lua_settop(mThread, 0); // whatever was yielded is not wanted back
    return {TaskStatus::Yielded, {}};
  default: {
    size_t length = 0;
    const char *message = lua_tolstring(mThread, -1, &length);
    String text = message ? String{message, length} : String{"(error object is not a string)"};
    if (const char *trace = lua_debugtrace(mThread)) {
      text += '\n';
      text += trace;
    }
    return {TaskStatus::Failed, MOVE(text)};
  }
  }
}

bool LuauRuntime::ownerAlive(const TaskOwner &belongsTo) const {
  // A task that is done, or cancelled (it ends at its next resume), is gone. A task ends as soon as its step returns, so a task that
  // belongs to it and runs later in the same tick already sees that.
  if (belongsTo.task && (belongsTo.task->done || belongsTo.task->cancelled)) return false;
  return belongsTo.object < 0 || ownerAlive(belongsTo.object);
}

TaskGroup *LuauRuntime::currentGroup(lua_State *L) {
  const ThreadContext *context = contextOf(L);
  return context ? context->owner : nullptr;
}

namespace {
constexpr const char *TASK_METATABLE = "dnh.task";

using TaskStateRef = std::shared_ptr<TaskState>;

void destroyTaskHandle(lua_State * /*L*/, void *memory) { static_cast<TaskStateRef *>(memory)->~TaskStateRef(); }

void pushTaskHandle(lua_State *L, TaskStateRef state) {
  void *memory = lua_newuserdatadtor(L, sizeof(TaskStateRef), destroyTaskHandle);
  new (memory) TaskStateRef{MOVE(state)};
  luaL_getmetatable(L, TASK_METATABLE);
  lua_setmetatable(L, -2);
}

TaskState &checkTaskHandle(lua_State *L, const int index) {
  return **static_cast<TaskStateRef *>(luaL_checkudata(L, index, TASK_METATABLE));
}

// handle:cancel(): the task ends at its next resume and never runs again (one that cancels itself goes on to its next wait). Does
// nothing to a task that has already ended. Tasks it spawned carry on, unless they belong to an object that is gone.
int taskHandleCancel(lua_State *L) {
  checkTaskHandle(L, 1).cancelled = true;
  return 0;
}

// handle:isDone(): true once the task has ended, whatever the reason
int taskHandleIsDone(lua_State *L) {
  lua_pushboolean(L, checkTaskHandle(L, 1).done);
  return 1;
}

// handle:requestStop(): asks the task to stop, as C++'s std::jthread::request_stop does: nothing is cut off. The task reads
// stopRequested() (or waits for whenStopRequested()) and ends in its own way; one that never looks goes on. handle:cancel() is the
// stop that does not ask. Tasks that belong to it are not asked; they end when it ends.
int taskHandleRequestStop(lua_State *L) {
  checkTaskHandle(L, 1).stopRequested = true;
  return 0;
}

// handle:stopRequested(): true once requestStop() was called (it stays true)
int taskHandleStopRequested(lua_State *L) {
  lua_pushboolean(L, checkTaskHandle(L, 1).stopRequested);
  return 1;
}

int pollStopRequested(lua_State *L) {
  const TaskState &state = checkTaskHandle(L, lua_upvalueindex(1));
  lua_pushboolean(L, state.stopRequested || state.done);
  return 1;
}

// handle:whenStopRequested(): something to wait for (Flow.await, Flow.race) that is done once the task is asked to stop, or has ended
int taskHandleWhenStopRequested(lua_State *L) {
  checkTaskHandle(L, 1);
  lua_createtable(L, 0, 1);
  lua_pushvalue(L, 1);
  lua_pushcclosure(L, pollStopRequested, "poll", 1);
  lua_setfield(L, -2, "poll");
  return 1;
}

int taskHandleToString(lua_State *L) {
  lua_pushstring(L, checkTaskHandle(L, 1).done ? "task (done)" : "task");
  return 1;
}
} // namespace

void LuauRuntime::spawnTask(TaskGroup &owner, lua_State *from, const int count, const TaskOwner &belongsTo, const bool pushHandle,
                            const bool startNow) {
  lua_State *thread = lua_newthread(from);
  const int ref = lua_ref(from, -1);
  lua_pop(from, 1);
  lua_xmove(from, thread, count); // the function and its arguments

  auto state = std::make_shared<TaskState>();
  auto task = std::make_unique<LuauTask>(*this, owner, thread, ref, count - 1, belongsTo, state);
  if (pushHandle) pushTaskHandle(from, state);

  // With startNow (task.spawn from script code: a task, a listener, an initialize) it starts at once, as every task call of the
  // original did: it runs up to its first wait here, then the code that spawned it carries on, the same frame. It is queued first,
  // so it keeps its place before the tasks its first step spawns; queued tasks join at the next tick, so this tick does not resume
  // it again. Otherwise (a main loop, task.groupSpawn) it is only queued, and first runs at the next tick.
  LuauTask *started = task.get();
  owner.tasks().add(MOVE(task));
  if (!startNow || !contextOf(from)) return;
  const TaskScheduler::StartScope starting{owner.tasks()}; // the step may stop the group it is in: `started` outlives the step
  TaskResult result;
  try {
    result = started->resumeFrom(from);
  } catch (const std::exception &e) {
    result = {TaskStatus::Failed, e.what()};
  }
  if (result.status == TaskStatus::Yielded) return;
  if (result.status == TaskStatus::Failed) DNH_LOG_ERROR("Task threw: {}", result.error); // its own: the spawner goes on
  started->markEnded();
}

namespace {
ThreadContext &requireContext(lua_State *L, const char *what) {
  ThreadContext *context = contextOf(L);
  if (!context || !context->owner) luaL_error(L, "%s can only be used by a running script", what);
  return *context;
}

// What a task can belong to, from a script: an object's number (the host's owner check knows them: the engine's stage and drawn
// objects) or a task handle.
TaskOwner checkOwner(lua_State *L, const int index) {
  if (lua_isuserdata(L, index)) return {-1, *static_cast<TaskStateRef *>(luaL_checkudata(L, index, TASK_METATABLE))};
  if (lua_type(L, index) != LUA_TNUMBER) luaL_typeerror(L, index, "object number or task");
  return {static_cast<i64>(lua_tonumber(L, index)), nullptr};
}

// task.spawn(f, ...): a new task running f(...) next to the others; it runs at once up to its first wait (see spawnTask), then the
// caller carries on. Returns its handle. A task spawned by a task that belongs to an object or a task belongs to that one too.
int taskSpawn(lua_State *L) {
  luaL_checktype(L, 1, LUA_TFUNCTION);
  ThreadContext &context = requireContext(L, "task.spawn");
  runtimeOf(L).spawnTask(*context.owner, L, lua_gettop(L), context.belongsTo, true, true);
  return 1;
}

// task.spawnFor(owner, f, ...): task.spawn for a task that belongs to `owner`, an object's number or a task: it ends, at the wait it
// is in, once that is gone, and so do the tasks it spawns. A nil owner is nothing: the task belongs to nothing even when the running
// task belongs to something (task.spawn would pass that on). Returns its handle.
int taskSpawnFor(lua_State *L) {
  TaskOwner belongsTo = lua_isnil(L, 1) ? TaskOwner{} : checkOwner(L, 1);
  luaL_checktype(L, 2, LUA_TFUNCTION);
  ThreadContext &context = requireContext(L, "task.spawnFor");
  lua_remove(L, 1);
  runtimeOf(L).spawnTask(*context.owner, L, lua_gettop(L), belongsTo, true, true);
  return 1;
}

// task.setOwner(owner): the running task belongs to `owner` (an object's number or a task; nil: to nothing) from now on, in place of
// what it belonged to. If that is already gone the task waits here and ends, so the code after the call never runs without its owner.
int taskSetOwner(lua_State *L) {
  ThreadContext *context = contextOf(L);
  if (!context || !context->task) luaL_error(L, "task.setOwner can only be used inside a task");
  TaskOwner belongsTo = lua_isnoneornil(L, 1) ? TaskOwner{} : checkOwner(L, 1);
  if (belongsTo.task == context->task->state()) luaL_error(L, "a task cannot belong to itself");
  context->belongsTo = MOVE(belongsTo);
  if (!runtimeOf(L).ownerAlive(context->belongsTo)) {
    context->task->setWait(0);
    return lua_yield(L, 0); // the next resume sees the owner gone and ends the task
  }
  return 0;
}

// task.current(): the handle of the running task, to give the tasks it starts as their owner (task.spawnFor(task.current(), f)): they
// end once it does.
int taskCurrent(lua_State *L) {
  ThreadContext *context = contextOf(L);
  if (!context || !context->task) luaL_error(L, "task.current can only be used inside a task");
  pushTaskHandle(L, context->task->state());
  return 1;
}

// task.wait(n): n frames (default 1) pass before the task goes on. Whatever the call depth: the task's whole Luau stack is
// suspended, so a function that waits can be called like any other.
int waitFrames(lua_State *L, const double frames) {
  ThreadContext *context = contextOf(L);
  if (!context || !context->task) luaL_error(L, "task.wait can only be used inside a task");
  if (!(frames >= 1.0)) return 0; // nothing to wait for (also NaN and negatives)

  context->task->setWait(static_cast<int>(std::min(std::floor(frames), 1.0e9)) - 1);
  return lua_yield(L, 0);
}

int taskWait(lua_State *L) { return waitFrames(L, luaL_optnumber(L, 1, 1.0)); }

int yieldOneFrame(lua_State *L) { return waitFrames(L, 1.0); }

// ---- task groups: tasks that run and end together, for a boss-fight step or a child script ----

TaskGroup &checkGroup(lua_State *L, const int index) {
  TaskGroup *group = runtimeOf(L).group(static_cast<int>(luaL_checkinteger(L, index)));
  if (!group) luaL_error(L, "bad argument #%d (no such task group)", index);
  return *group;
}

// task.newGroup([directory]): a group of its own; script.directory() in it is `directory`, or the folder of the script that made it
int taskNewGroup(lua_State *L) {
  ThreadContext &context = requireContext(L, "task.newGroup");
  const String directory = lua_isnoneornil(L, 1) ? String{} : String{checkString(L, 1)};
  lua_pushinteger(L, runtimeOf(L).newGroup(*context.owner, context.owner, directory));
  return 1;
}

// task.groupSpawn(group, f, ...): a task of the group, first running the next time the group ticks
int taskGroupSpawn(lua_State *L) {
  TaskGroup &group = checkGroup(L, 1);
  luaL_checktype(L, 2, LUA_TFUNCTION);
  lua_remove(L, 1);
  runtimeOf(L).spawnTask(group, L, lua_gettop(L), {}, true);
  return 1;
}

// task.groupRun(group, f, ...): calls f(...) now, with the group as the one task.spawn adds to; returns what f returns
int taskGroupRun(lua_State *L) {
  TaskGroup &group = checkGroup(L, 1);
  luaL_checktype(L, 2, LUA_TFUNCTION);
  ThreadContext &context = requireContext(L, "task.groupRun");

  lua_remove(L, 1);
  TaskGroup *previous = context.owner;
  context.owner = &group;
  group.enter(); // it cannot be destroyed while the function runs in it
  const int status = lua_pcall(L, lua_gettop(L) - 1, LUA_MULTRET, 0);
  group.leave();
  context.owner = previous;

  if (status != LUA_OK) lua_error(L); // the message is on top
  return lua_gettop(L);
}

int taskGroupTick(lua_State *L) {
  TaskGroup &group = checkGroup(L, 1);
  if (group.tasks().busy()) luaL_error(L, "a task group cannot tick itself");
  group.tick();
  return 0;
}

int taskGroupCount(lua_State *L) {
  lua_pushnumber(L, static_cast<double>(checkGroup(L, 1).tasks().count()));
  return 1;
}

// task.groupStop(group): ends every task of the group now, so none of them runs again; from inside the group (while it ticks) at the end
// of the tick, as script.close(). A task that does it in its first step, outside a tick, still finishes that step.
int taskGroupStop(lua_State *L) {
  checkGroup(L, 1).tasks().clear();
  return 0;
}

int taskGroupDestroy(lua_State *L) {
  const TaskGroup &group = checkGroup(L, 1);
  if (group.tasks().busy() || group.entered()) luaL_error(L, "a task group cannot be destroyed while it runs");
  runtimeOf(L).destroyGroup(static_cast<int>(luaL_checkinteger(L, 1)));
  return 0;
}

int scriptClose(lua_State *L) {
  requireContext(L, "script.close").owner->close();
  return 0;
}

int scriptDirectory(lua_State *L) {
  const String &directory = requireContext(L, "script.directory").owner->directory();
  lua_pushlstring(L, directory.data(), directory.size());
  return 1;
}

int scriptName(lua_State *L) {
  const String &name = requireContext(L, "script.name").owner->name();
  lua_pushlstring(L, name.data(), name.size());
  return 1;
}
} // namespace

void luau::openTaskLibrary(lua_State *L) {
  const luaL_Reg task[] = {
    {"spawn", taskSpawn},           {"spawnFor", taskSpawnFor},   {"setOwner", taskSetOwner}, {"current", taskCurrent}, {"wait", taskWait},           {"newGroup", taskNewGroup},
    {"groupSpawn", taskGroupSpawn}, {"groupRun", taskGroupRun},   {"groupTick", taskGroupTick},
    {"groupCount", taskGroupCount}, {"groupStop", taskGroupStop}, {"groupDestroy", taskGroupDestroy},
    {nullptr, nullptr},
  };
  luaL_register(L, "task", task);
  lua_pop(L, 1);

  // the methods of a task handle
  luaL_newmetatable(L, TASK_METATABLE);
  const luaL_Reg methods[] = {
    {"cancel", taskHandleCancel},
    {"isDone", taskHandleIsDone},
    {"requestStop", taskHandleRequestStop},
    {"stopRequested", taskHandleStopRequested},
    {"whenStopRequested", taskHandleWhenStopRequested},
    {nullptr, nullptr},
  };
  lua_createtable(L, 0, 5);
  luaL_register(L, nullptr, methods);
  lua_setfield(L, -2, "__index");
  lua_pushcfunction(L, taskHandleToString, "__tostring");
  lua_setfield(L, -2, "__tostring");
  lua_pushstring(L, "task");
  lua_setfield(L, -2, "__type");
  lua_setreadonly(L, -1, true);
  lua_pop(L, 1);

  const luaL_Reg script[] = {{"close", scriptClose}, {"directory", scriptDirectory}, {"name", scriptName}, {nullptr, nullptr}};
  luaL_register(L, "script", script);
  lua_pop(L, 1);

  lua_pushcfunction(L, yieldOneFrame, "yield");
  lua_setglobal(L, "yield");
}
