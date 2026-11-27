#include "ScriptLuau/LuauRuntime.hpp"

#include "LuauInternal.hpp"
#include "Core/Log.hpp"

#include <chrono>
#include <cmath>
#include <cstdlib>

using namespace danmakufu;
using namespace danmakufu::luau;

LuauTask::LuauTask(LuauRuntime &runtime, TaskGroup &owner, lua_State *thread, const int ref, const int argCount)
    : mRuntime{runtime}, mThread{thread}, mRef{ref}, mArgCount{argCount}, mContext{&owner, this} {
  lua_setthreaddata(thread, &mContext);
}

LuauTask::~LuauTask() {
  lua_setthreaddata(mThread, nullptr);
  lua_unref(mRuntime.state(), mRef); // the coroutine may now be collected
}

TaskResult LuauTask::resume() {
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
  const int status = lua_resume(mThread, mRuntime.state(), mArgCount);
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

TaskGroup *LuauRuntime::currentGroup(lua_State *L) {
  const ThreadContext *context = contextOf(L);
  return context ? context->owner : nullptr;
}

void LuauRuntime::spawnTask(TaskGroup &owner, lua_State *from, const int count) {
  lua_State *thread = lua_newthread(from);
  const int ref = lua_ref(from, -1);
  lua_pop(from, 1);
  lua_xmove(from, thread, count); // the function and its arguments

  owner.tasks().add(std::make_unique<LuauTask>(*this, owner, thread, ref, count - 1));
}

namespace {
ThreadContext &requireContext(lua_State *L, const char *what) {
  ThreadContext *context = contextOf(L);
  if (!context || !context->owner) luaL_error(L, "%s can only be used by a running script", what);
  return *context;
}

// task.spawn(f, ...): a new task running f(...) next to the others, first running on the next frame.
int taskSpawn(lua_State *L) {
  luaL_checktype(L, 1, LUA_TFUNCTION);
  ThreadContext &context = requireContext(L, "task.spawn");
  runtimeOf(L).spawnTask(*context.owner, L, lua_gettop(L));
  return 0;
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
  runtimeOf(L).spawnTask(group, L, lua_gettop(L));
  return 0;
}

// task.groupRun(group, f, ...): calls f(...) now, with the group as the one task.spawn adds to; returns what f returns
int taskGroupRun(lua_State *L) {
  TaskGroup &group = checkGroup(L, 1);
  luaL_checktype(L, 2, LUA_TFUNCTION);
  ThreadContext &context = requireContext(L, "task.groupRun");

  lua_remove(L, 1);
  TaskGroup *previous = context.owner;
  context.owner = &group;
  const int status = lua_pcall(L, lua_gettop(L) - 1, LUA_MULTRET, 0);
  context.owner = previous;

  if (status != LUA_OK) lua_error(L); // the message is on top
  return lua_gettop(L);
}

int taskGroupTick(lua_State *L) {
  TaskGroup &group = checkGroup(L, 1);
  if (group.tasks().ticking()) luaL_error(L, "a task group cannot tick itself");
  group.tick();
  return 0;
}

int taskGroupCount(lua_State *L) {
  lua_pushnumber(L, static_cast<double>(checkGroup(L, 1).tasks().count()));
  return 1;
}

int taskGroupStop(lua_State *L) {
  checkGroup(L, 1).close();
  return 0;
}

int taskGroupDestroy(lua_State *L) {
  if (checkGroup(L, 1).tasks().ticking()) luaL_error(L, "a task group cannot be destroyed while it runs");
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
    {"spawn", taskSpawn},           {"wait", taskWait},           {"newGroup", taskNewGroup},
    {"groupSpawn", taskGroupSpawn}, {"groupRun", taskGroupRun},   {"groupTick", taskGroupTick},
    {"groupCount", taskGroupCount}, {"groupStop", taskGroupStop}, {"groupDestroy", taskGroupDestroy},
    {nullptr, nullptr},
  };
  luaL_register(L, "task", task);
  lua_pop(L, 1);

  const luaL_Reg script[] = {{"close", scriptClose}, {"directory", scriptDirectory}, {"name", scriptName}, {nullptr, nullptr}};
  luaL_register(L, "script", script);
  lua_pop(L, 1);

  lua_pushcfunction(L, yieldOneFrame, "yield");
  lua_setglobal(L, "yield");
}
