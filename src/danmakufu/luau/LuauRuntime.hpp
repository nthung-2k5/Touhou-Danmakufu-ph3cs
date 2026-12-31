#pragma once

#include "danmakufu/script_core/ScriptFiles.hpp"
#include "danmakufu/script_core/TaskScheduler.hpp"

#include <map>
#include <memory>
#include <unordered_map>

struct lua_State;

namespace danmakufu {
class LuauRuntime;
namespace luau {
struct BudgetScope;
struct TaskState;

// What a task belongs to, if anything: an object (a number the host's owner check knows, see LuauRuntime::setOwnerCheck) or another
// task (task.current()). Once the owner is gone the task ends at its first resume, without running again. The tasks it spawns
// belong to the same owner.
struct TaskOwner {
  i64 object{-1};                  // -1: not an object
  std::shared_ptr<TaskState> task; // null: not a task
};
} // namespace luau

// A function the host adds to the scripts' world: it is called with the Luau state, reads its arguments from the stack and
// returns how many results it pushed (the lua_CFunction convention).
using NativeFunction = int (*)(lua_State *);

struct NativeEntry {
  const char *name;
  NativeFunction function;
};

// A global table of host functions, e.g. `native` (the engine's C ABI) or `stage` (what a running stage offers).
struct NativeLibrary {
  const char *table;
  Span<const NativeEntry> entries;
};

//****************************************************************************
// TaskGroup
//	Tasks that run and end together: Luau coroutines advanced by one step per tick() in the order they were started, over
//	once none is left. A script is one; so is each step of a boss fight, and a child script a script started. The tasks a
//	running task starts with task.spawn join its own group.
//****************************************************************************
class TaskGroup {
public:
  virtual ~TaskGroup() = default;

  TaskGroup(const TaskGroup &) = delete;
  TaskGroup &operator=(const TaskGroup &) = delete;

  // What error messages call it (a script's path for a file).
  [[nodiscard]] const String &name() const { return mName; }

  // The folder the script's file is in, relative to the game folder and ending in '/' ("" for the game folder itself).
  [[nodiscard]] const String &directory() const { return mDirectory; }

  // True while it still has tasks.
  [[nodiscard]] bool running() const { return mTasks.count() > 0; }

  // Advances every task by one step.
  void tick() { mTasks.tick(); }

  // Ends every task at the end of the current tick (the old CloseScript).
  void close() { mTasks.requestStop(); }

  [[nodiscard]] TaskScheduler &tasks() { return mTasks; }
  [[nodiscard]] const TaskScheduler &tasks() const { return mTasks; }

  // Around a function that runs with this as its group (task.groupRun)
  void enter() { ++mEntered; }
  void leave() { --mEntered; }
  [[nodiscard]] bool entered() const { return mEntered > 0; }

protected:
  TaskGroup(String name, String directory) : mName{MOVE(name)}, mDirectory{MOVE(directory)} {}

private:
  String mName;
  String mDirectory;
  TaskScheduler mTasks;
  int mEntered{0};
};

//****************************************************************************
// LuauScript
//	One loaded script: the table its file returned, and its tasks (see TaskGroup) - its mainLoop first once initialize has
//	run. LuauRuntime owns it; pointers stay valid until unload().
//****************************************************************************
class LuauScript final : public TaskGroup {
public:
  ~LuauScript() override;

  // The table the script's file returned, pushed on `L` (nil once unloaded): where the handlers of its events live.
  void pushTable(lua_State *L) const;

private:
  friend class LuauRuntime;
  LuauScript(LuauRuntime &runtime, String name, String directory);

  LuauRuntime &mRuntime;
  int mTableRef{-1}; // registry reference to the table the script's file returned
};

//****************************************************************************
// LuauRuntime
//	The Luau virtual machine and everything a script can reach from it. One state for the whole process, on the main thread;
//	every script runs in its own sandboxed environment, so scripts cannot see each other's globals or change the standard
//	libraries.
//
//	A script file returns a table: { initialize = function(self) ... end, mainLoop = function(self) ... end, ... }.
//	initialize runs at once, then mainLoop is queued as a task (after any task initialize spawned, as in the managed host).
//	Scripts get the standard Luau libraries (without math.random: use the stage's random numbers so a replay plays back the
//	same) plus:
//	  print, warn          to the engine log
//	  require(name)        modules under the game folder, "./x" relative to the script, "@std/x" from the bundled library;
//	                       never outside the game folder
//	  task.spawn(f, ...)   a new task, starting next frame; returns its handle (cancel(), isDone())
//	  task.spawnFor(obj, f, ...)  the same, but the task ends once the object (a stage object's handle) is gone; tasks it
//	                       spawns belong to that object too
//	  task.newGroup() ...  groups of tasks of their own (task.groupSpawn / groupRun / groupTick / groupCount / groupStop)
//	  task.wait(n)         wait n frames (default 1) - works from any depth of calls inside a task
//	  yield()              task.wait(1)
//	  script.close()       end this script;  script.directory()  its folder
//	  fs.*, io.open        files, as far as the FileAccessLevel allows (see FilePolicy)
//****************************************************************************
class LuauRuntime {
public:
  // `libraryRoots` are folders of bundled modules (the standard library) that scripts may not overwrite at the GAME level.
  // `natives` are added as global tables before the state is sandboxed (the entries must outlive the runtime).
  LuauRuntime(
    const path_t &gameRoot, FileAccessLevel fileAccess, Vec<path_t> libraryRoots = {},
    Span<const NativeLibrary> natives = {}
  );
  ~LuauRuntime();

  LuauRuntime(const LuauRuntime &) = delete;
  LuauRuntime &operator=(const LuauRuntime &) = delete;

  // What a runaway script may use. Memory is everything the Luau state allocates (an allocation past it fails like running out
  // of memory: an error in the script's task). The budget counts function calls and loop turns - not time, so it stops a
  // script at the same point on every machine - since the task was last resumed (a frame); an endless loop ends its task with an
  // error. 0 turns a limit off.
  struct Limits {
    usize memoryBytes{512ull << 20};
    i64 instructionBudget{20'000'000};
  };
  void setLimits(const Limits &limits);
  [[nodiscard]] usize memoryUsed() const { return mMemory.used; }

  // Where print and warn go (the engine log by default); `warning` is true for warn.
  using PrintHandler = std::function<void(bool warning, const String &text)>;
  void setPrintHandler(PrintHandler handler) { mPrint = MOVE(handler); }

  // Loads the script in `file` (relative to the game folder or absolute inside it): runs it, calls its initialize and queues
  // its mainLoop. Null on failure, with the reason logged and in lastError().
  [[nodiscard]] LuauScript *load(const String &file);

  // The same from source text; `name` is what error messages call it and `directory` its folder (see LuauScript::directory).
  [[nodiscard]] LuauScript *loadSource(const String &name, Str source, const String &directory = {});

  void unload(LuauScript *script);

  // Calls method `name` of the table `script`'s file returned with numbers, now, as code of that script (what it spawns joins the
  // script's tasks), and gives the number it returns. It cannot wait. None if it failed (reported) or returned something else.
  [[nodiscard]] Option<double> callMethod(LuauScript &script, const char *name, Span<const double> arguments);

  [[nodiscard]] usize scriptCount() const { return mScripts.size(); }

  [[nodiscard]] const String &lastError() const { return mLastError; }

  [[nodiscard]] const ScriptFiles &files() const { return mFiles; }

  // See FilePolicy::setWritesBlocked: on while a replay plays back.
  void setWritesBlocked(const bool blocked) { mFiles.setWritesBlocked(blocked); }

  // ---- for the library code in this module ----
  [[nodiscard]] lua_State *state() const { return mState; }
  [[nodiscard]] const FilePolicy &moduleReader() const { return mModuleReader; }
  [[nodiscard]] const path_t &root() const { return mFiles.policy().root(); }

  // Moves the `count` values on top of `from` (a function and its arguments) into a new coroutine and queues it as a task of
  // `owner`. It first runs on the next tick. With a `belongsTo` it ends at its first resume after that object or task is gone (see
  // setOwnerCheck). Leaves the task's handle on `from` when `pushHandle`.
  void spawnTask(TaskGroup &owner, lua_State *from, int count, const luau::TaskOwner &belongsTo = {}, bool pushHandle = false,
                 bool startNow = false);

  // Whether what a task belongs to is still there (true for nothing)
  [[nodiscard]] bool ownerAlive(const luau::TaskOwner &belongsTo) const;

  // How the runtime learns whether the object a task belongs to still exists (task.spawnFor). Without one, every owner counts
  // as alive.
  using OwnerCheck = std::function<bool(i64 object)>;
  void setOwnerCheck(OwnerCheck check) { mOwnerCheck = MOVE(check); }
  [[nodiscard]] bool ownerAlive(const i64 object) const { return !mOwnerCheck || mOwnerCheck(object); }

  // Task groups made by scripts (task.newGroup): owned by the runtime, gone when `creator` unloads or on destroyGroup.
  // It takes `directory` for script.directory() if one is given, else the folder of `like`.
  [[nodiscard]] int newGroup(const TaskGroup &like, TaskGroup *creator, const String &directory = {});
  [[nodiscard]] TaskGroup *group(int handle);

  // The task group the code running on `L` belongs to (the script, or the group of the task); null outside any script.
  [[nodiscard]] static TaskGroup *currentGroup(lua_State *L);

  // The script a task group belongs to: itself, or the script that made it (through other groups, perhaps). Null if none is left.
  [[nodiscard]] LuauScript *rootScript(TaskGroup *group);
  void destroyGroup(int handle);

  // Forgets every module require() has loaded, so the next require reads the file again.
  void clearModules();

  // Every file the loaded scripts and modules came from, with its last-write time as it was read: what a watcher compares to
  // find out that the code on disk is no longer the code that runs. Emptied when the last script unloads.
  [[nodiscard]] const std::map<path_t, fs::file_time_type> &loadedFiles() const { return mLoadedFiles; }
  void noteFile(const path_t &file);

  void print(bool warning, const String &text) const;
  void reportError(const String &message);

  // Runs the module `spec` for require(): once per file, the result cached.
  int requireModule(lua_State *L, TaskGroup *requester, Str spec);

private:
  struct Module {
    int ref{-1}; // registry reference to what the module returned
    bool loading{false};
  };

  friend struct luau::BudgetScope;
  friend void interruptHook(lua_State *, int);
  friend void *allocateHook(void *, void *, size_t, size_t);

  struct Memory {
    usize used{0};
    usize limit{0}; // 0 = none
  };
  Memory mMemory; // before the state: the allocator reads it until the state is gone
  i64 mBudgetLimit{0};
  i64 mBudgetLeft{0};
  int mBudgetDepth{0};

  ScriptFiles mFiles; // before the state: file objects held by scripts are closed when the state is
  FilePolicy mModuleReader; // modules are read as a sandboxed script would, whatever the script's own access
  Vec<path_t> mLibraryRoots;
  lua_State *mState{nullptr};
  Vec<Box<LuauScript>> mScripts;
  struct OwnedGroup {
    Box<TaskGroup> group;
    TaskGroup *creator{nullptr};
  };
  std::unordered_map<int, OwnedGroup> mGroups;
  int mNextGroup{1};
  std::unordered_map<String, Module> mModules;
  std::map<path_t, fs::file_time_type> mLoadedFiles;
  PrintHandler mPrint;
  OwnerCheck mOwnerCheck;
  String mLastError;
};
} // namespace danmakufu
