#pragma once

#include "ScriptLuau/LuauRuntime.hpp"

#include <lua.h>
#include <lualib.h>

namespace danmakufu::luau {
class LuauTask;

// What a Luau thread knows about where it is running, kept in the thread's user data: the script it belongs to and, for a
// task, the task itself (task.wait needs it).
struct ThreadContext {
  TaskGroup *owner{nullptr};
  LuauTask *task{nullptr};
};

inline ThreadContext *contextOf(lua_State *L) { return static_cast<ThreadContext *>(lua_getthreaddata(L)); }

// The runtime is reachable from every thread through the state's callbacks.
inline LuauRuntime &runtimeOf(lua_State *L) { return *static_cast<LuauRuntime *>(lua_callbacks(L)->userdata); }

// While alive, the code running on the state is held to the instruction budget. The outermost scope starts it afresh; a nested one
// (a module that runs while a task does) shares it.
struct BudgetScope {
  explicit BudgetScope(LuauRuntime &runtime);
  ~BudgetScope();
  BudgetScope(const BudgetScope &) = delete;
  BudgetScope &operator=(const BudgetScope &) = delete;

private:
  LuauRuntime &mRuntime;
};

// One task of a script: a Luau coroutine, resumed once per tick by the script's TaskScheduler.
class LuauTask final : public ITask {
public:
  // `thread` already holds the function and its `argCount` arguments; `ref` anchors the thread in the registry.
  LuauTask(LuauRuntime &runtime, TaskGroup &owner, lua_State *thread, int ref, int argCount);
  ~LuauTask() override;

  TaskResult resume() override;

  // Skips this many ticks before the next resume (task.wait(n) waits n frames: n - 1 are skipped).
  void setWait(const int frames) { mWait = frames; }

private:
  LuauRuntime &mRuntime;
  lua_State *mThread;
  int mRef;
  int mArgCount;
  int mWait{0};
  ThreadContext mContext;
};

// Compiles `source` and leaves it on `L` as a function (named `chunkName` in error messages). Returns the error, empty on
// success.
[[nodiscard]] String compileChunk(lua_State *L, const String &chunkName, Str source);

// Calls the function on top of the stack (below its `argCount` arguments) with an error handler that adds a traceback. Like
// lua_pcall: on failure the message is on top of the stack.
int callProtected(lua_State *L, int argCount, int resultCount);

// Removes the error message from the top of the stack and returns it.
[[nodiscard]] String popError(lua_State *L);

// The libraries; each adds its globals to the state before it is sandboxed.
void openTaskLibrary(lua_State *L);
void openFileLibrary(lua_State *L);
void openRequireLibrary(lua_State *L);

// A pointer into a Luau string argument, valid while the argument is on the stack.
inline Str checkString(lua_State *L, const int index) {
  size_t length = 0;
  const char *text = luaL_checklstring(L, index, &length);
  return {text, length};
}
} // namespace danmakufu::luau
