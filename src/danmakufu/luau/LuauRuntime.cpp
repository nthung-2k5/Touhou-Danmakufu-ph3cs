#include "danmakufu/luau/LuauRuntime.hpp"

#include "danmakufu/core/Log.hpp"
#include "danmakufu/core/Path.hpp"
#include "danmakufu/luau/LuauInternal.hpp"

#include <luacode.h>

#include <fstream>

using namespace danmakufu;
using namespace danmakufu::luau;

namespace {
int printOrWarn(lua_State *L, const bool warning) {
  const int count = lua_gettop(L);
  String text;
  for (int i = 1; i <= count; ++i) {
    size_t length = 0;
    const char *piece = luaL_tolstring(L, i, &length);
    if (i > 1) text += '\t';
    text.append(piece, length);
    lua_pop(L, 1);
  }
  runtimeOf(L).print(warning, text);
  return 0;
}

int luaPrint(lua_State *L) { return printOrWarn(L, false); }

// math.fround(x): x rounded to the nearest 32-bit float, as a number. The engine and the managed host work in floats where Luau
// works in doubles: a script that must give the same answers as the float code it was ported from rounds where that code did.
int mathFround(lua_State *L) {
  lua_pushnumber(L, static_cast<double>(static_cast<float>(luaL_checknumber(L, 1))));
  return 1;
}
int luaWarn(lua_State *L) { return printOrWarn(L, true); }

// The error handler of every protected call: the message, then where it happened.
int addTraceback(lua_State *L) {
  size_t length = 0;
  const char *message = luaL_tolstring(L, 1, &length);
  String text{message, length};
  if (const char *trace = lua_debugtrace(L)) {
    // the first frames are this handler and the function that raised the error: not where the script went wrong
    Str lines{trace};
    while (lines.starts_with("[C] function traceback") || lines.starts_with("[C] function error")) {
      const usize end = lines.find('\n');
      lines = end == Str::npos ? Str{} : lines.substr(end + 1);
    }
    if (!lines.empty()) {
      text += '\n';
      text += lines;
    }
  }
  lua_pushlstring(L, text.data(), text.size());
  return 1;
}

// A UTF-8 byte-order mark in front of the code is not part of it.
Str withoutBom(const Str source) { return source.starts_with("\xEF\xBB\xBF") ? source.substr(3) : source; }
} // namespace

namespace danmakufu {
void *allocateHook(void *userdata, void *pointer, const size_t oldSize, const size_t newSize) {
  auto &memory = *static_cast<LuauRuntime::Memory *>(userdata);
  const usize before = pointer ? oldSize : 0; // (for a new block the old size is a type tag)

  if (newSize == 0) {
    memory.used -= before;
    free(pointer);
    return nullptr;
  }
  if (newSize > before && memory.limit != 0 && memory.used - before + newSize > memory.limit) return nullptr;

  void *block = realloc(pointer, newSize);
  if (block) memory.used = memory.used - before + newSize;
  return block;
}

// Called by Luau at function calls and loop turns (and with gc >= 0 for collector steps, which are not the script's doing)
void interruptHook(lua_State *L, const int gc) {
  if (gc >= 0) return;

  LuauRuntime &runtime = runtimeOf(L);
  if (runtime.mBudgetLimit == 0 || runtime.mBudgetDepth == 0) return;
  if (--runtime.mBudgetLeft >= 0) return;

  // Stays used up until the scope ends, so a script that catches this error is stopped again at its next step
  luaL_error(L, "the script used up its instruction budget (%lld calls and loop turns in one frame): an endless loop?",
    static_cast<long long>(runtime.mBudgetLimit));
}
} // namespace danmakufu

luau::BudgetScope::BudgetScope(LuauRuntime &runtime) : mRuntime{runtime} {
  if (mRuntime.mBudgetDepth++ == 0) mRuntime.mBudgetLeft = mRuntime.mBudgetLimit;
}

luau::BudgetScope::~BudgetScope() { --mRuntime.mBudgetDepth; }

void LuauRuntime::setLimits(const Limits &limits) {
  mMemory.limit = limits.memoryBytes;
  mBudgetLimit = limits.instructionBudget;
}

String luau::compileChunk(lua_State *L, const String &chunkName, const Str source) {
  lua_CompileOptions options{};
  options.optimizationLevel = 1;
  options.debugLevel = 1; // line numbers in error messages

  const Str code = withoutBom(source);
  size_t size = 0;
  char *bytecode = luau_compile(code.data(), code.size(), &options, &size);
  const int status = luau_load(L, chunkName.c_str(), bytecode, size, 0);
  free(bytecode);

  if (status != 0) return popError(L);
  return {};
}

int luau::callProtected(lua_State *L, const int argCount, const int resultCount) {
  const BudgetScope budget{runtimeOf(L)};
  const int function = lua_gettop(L) - argCount;
  lua_pushcfunction(L, addTraceback, "traceback");
  lua_insert(L, function);
  const int status = lua_pcall(L, argCount, resultCount, function);
  lua_remove(L, function);
  return status;
}

String luau::popError(lua_State *L) {
  size_t length = 0;
  const char *message = lua_tolstring(L, -1, &length);
  String text = message ? String{message, length} : String{"(error object is not a string)"};
  lua_pop(L, 1);
  return text;
}

LuauScript::LuauScript(LuauRuntime &runtime, String name, String directory)
    : TaskGroup{MOVE(name), MOVE(directory)}, mRuntime{runtime} {}

LuauScript::~LuauScript() {
  tasks().clear();
  if (mTableRef >= 0) lua_unref(mRuntime.state(), mTableRef);
}

void LuauScript::pushTable(lua_State *L) const {
  if (mTableRef >= 0) {
    lua_getref(L, mTableRef);
  } else {
    lua_pushnil(L);
  }
}

LuauRuntime::LuauRuntime(
  const path_t &gameRoot, const FileAccessLevel fileAccess, Vec<path_t> libraryRoots, const Span<const NativeLibrary> natives
)
    : mFiles{FilePolicy{fileAccess, gameRoot, libraryRoots}},
      mModuleReader{FileAccessLevel::SANDBOX, gameRoot},
      mLibraryRoots{MOVE(libraryRoots)} {
  setLimits({});
  mState = lua_newstate(allocateHook, &mMemory);
  lua_callbacks(mState)->userdata = this;
  lua_callbacks(mState)->interrupt = interruptHook;
  luaL_openlibs(mState);

  // A replay plays back the same only if the script's random numbers come from the stage's seeded generator
  lua_getglobal(mState, "math");
  for (const char *name : {"random", "randomseed"}) {
    lua_pushnil(mState);
    lua_setfield(mState, -2, name);
  }
  lua_pushcfunction(mState, mathFround, "fround");
  lua_setfield(mState, -2, "fround");
  lua_pop(mState, 1);

  lua_pushcfunction(mState, luaPrint, "print");
  lua_setglobal(mState, "print");
  lua_pushcfunction(mState, luaWarn, "warn");
  lua_setglobal(mState, "warn");

  openTaskLibrary(mState);
  openFileLibrary(mState);
  openRequireLibrary(mState);

  for (const NativeLibrary &library : natives) {
    lua_createtable(mState, 0, static_cast<int>(library.entries.size()));
    for (const NativeEntry &entry : library.entries) {
      lua_pushcfunction(mState, entry.function, entry.name);
      lua_setfield(mState, -2, entry.name);
    }
    lua_setglobal(mState, library.table);
  }

  luaL_sandbox(mState); // the standard libraries and these become read-only
}

LuauRuntime::~LuauRuntime() {
  mGroups.clear(); // the tasks and references of scripts and groups go before the state does
  mScripts.clear();
  if (mState) lua_close(mState);
}

void LuauRuntime::print(const bool warning, const String &text) const {
  if (mPrint) {
    mPrint(warning, text);
  } else if (warning) {
    DNH_LOG_WARNING("[lua] {}", text);
  } else {
    DNH_LOG_INFO("[lua] {}", text);
  }
}

void LuauRuntime::reportError(const String &message) {
  mLastError = message;
  DNH_LOG_ERROR("Luau: {}", message);
}

LuauScript *LuauRuntime::load(const String &file) {
  mLastError.clear();

  const FileResult<path_t> resolved = mModuleReader.resolve(file, FileAccess::Read);
  if (!resolved) {
    reportError(resolved.error());
    return nullptr;
  }

  std::ifstream in{*resolved, std::ios::binary};
  if (!in) {
    reportError("cannot open script [" + file + "]");
    return nullptr;
  }
  const String source{std::istreambuf_iterator<char>{in}, std::istreambuf_iterator<char>{}};
  noteFile(*resolved);

  std::error_code ec;
  const path_t relative = fs::relative(*resolved, root(), ec);
  const String name = (ec ? *resolved : relative).generic_string();

  String directory = (ec ? resolved->parent_path() : relative.parent_path()).generic_string();
  if (directory == ".") directory.clear();
  if (!directory.empty()) directory += '/';

  return loadSource(name, source, directory);
}

LuauScript *LuauRuntime::loadSource(const String &name, const Str source, const String &directory) {
  mLastError.clear();
  Box<LuauScript> script{new LuauScript(*this, name, directory)};

  // The script's own thread, with the global table of its own: it sees the standard libraries but cannot change them or
  // another script's globals.
  lua_State *thread = lua_newthread(mState);
  const int threadRef = lua_ref(mState, -1);
  lua_pop(mState, 1);
  luaL_sandboxthread(thread);

  ThreadContext context{script.get(), nullptr};
  lua_setthreaddata(thread, &context);

  const auto fail = [&](const String &message) -> LuauScript * {
    lua_setthreaddata(thread, nullptr);
    lua_unref(mState, threadRef);
    reportError(message);
    return nullptr;
  };

  if (const String error = compileChunk(thread, "=" + name, source); !error.empty()) return fail(error);

  if (callProtected(thread, 0, 1) != LUA_OK) return fail(popError(thread));
  if (!lua_istable(thread, -1)) return fail(name + ": a script must return a table (with initialize and mainLoop)");
  script->mTableRef = lua_ref(thread, -1);
  lua_pop(thread, 1);

  lua_getref(thread, script->mTableRef);

  lua_getfield(thread, -1, "initialize");
  if (lua_isfunction(thread, -1)) {
    lua_pushvalue(thread, -2); // self
    if (callProtected(thread, 1, 0) != LUA_OK) return fail(popError(thread));
  } else {
    lua_pop(thread, 1);
  }

  // The main loop is the script's first task
  lua_getfield(thread, -1, "mainLoop");
  if (lua_isfunction(thread, -1)) {
    lua_pushvalue(thread, -2); // self
    spawnTask(*script, thread, 2);
  } else {
    lua_pop(thread, 1);
  }

  lua_pop(thread, 1); // the table
  lua_setthreaddata(thread, nullptr);
  lua_unref(mState, threadRef);

  mScripts.push_back(MOVE(script));
  return mScripts.back().get();
}

Option<double> LuauRuntime::callMethod(LuauScript &script, const char *name, const Span<const double> arguments) {
  // A thread of its own: this may be called while another one runs
  lua_State *thread = lua_newthread(mState);
  const int threadRef = lua_ref(mState, -1);
  lua_pop(mState, 1);
  ThreadContext context{&script, nullptr};
  lua_setthreaddata(thread, &context);

  Option<double> result;
  script.pushTable(thread);
  if (lua_istable(thread, -1) && lua_getfield(thread, -1, name) == LUA_TFUNCTION) {
    lua_pushvalue(thread, -2); // self
    for (const double argument : arguments) lua_pushnumber(thread, argument);
    if (callProtected(thread, static_cast<int>(arguments.size()) + 1, 1) != LUA_OK) {
      reportError(popError(thread));
    } else if (lua_type(thread, -1) == LUA_TNUMBER) {
      result = lua_tonumber(thread, -1);
    }
  }

  lua_setthreaddata(thread, nullptr);
  lua_unref(mState, threadRef);
  return result;
}

namespace {
// A task group a script made: nothing keeps it but the runtime
class PlainGroup final : public TaskGroup {
public:
  PlainGroup(String name, String directory) : TaskGroup{MOVE(name), MOVE(directory)} {}
};
} // namespace

int LuauRuntime::newGroup(const TaskGroup &like, TaskGroup *creator, const String &directory) {
  const int handle = mNextGroup++;
  mGroups[handle] = OwnedGroup{std::make_unique<PlainGroup>(like.name(), directory.empty() ? like.directory() : directory), creator};
  return handle;
}

TaskGroup *LuauRuntime::group(const int handle) {
  const auto it = mGroups.find(handle);
  return it == mGroups.end() ? nullptr : it->second.group.get();
}

void LuauRuntime::destroyGroup(const int handle) { mGroups.erase(handle); }

LuauScript *LuauRuntime::rootScript(TaskGroup *group) {
  while (group) {
    if (auto *script = dynamic_cast<LuauScript *>(group)) return script;

    const auto it = ranges::find_if(mGroups, [&](const auto &entry) { return entry.second.group.get() == group; });
    if (it == mGroups.end()) return nullptr;
    group = it->second.creator;
  }
  return nullptr;
}

void LuauRuntime::unload(LuauScript *script) {
  const auto it = ranges::find_if(mScripts, [&](const Box<LuauScript> &s) { return s.get() == script; });
  if (it == mScripts.end()) return;

  // Every group the script made goes with it, and those made by those groups
  Vec<const TaskGroup *> gone{script};
  for (bool changed = true; changed;) {
    changed = false;
    for (auto groupIt = mGroups.begin(); groupIt != mGroups.end();) {
      if (ranges::find(gone, groupIt->second.creator) != gone.end()) {
        gone.push_back(groupIt->second.group.get());
        groupIt = mGroups.erase(groupIt);
        changed = true;
      } else {
        ++groupIt;
      }
    }
  }

  mScripts.erase(it);

  // Nothing is running, so nothing can hold on to a module: the next run starts from the files as they are on disk (this is
  // what makes a restarted stage pick up an edited module)
  if (mScripts.empty()) {
    clearModules();
    mLoadedFiles.clear();
  }
}

void LuauRuntime::noteFile(const path_t &file) {
  std::error_code ec;
  const auto time = fs::last_write_time(file, ec);
  if (!ec) mLoadedFiles.try_emplace(file, time);
}

void LuauRuntime::clearModules() {
  for (auto &[key, module] : mModules) {
    if (module.ref >= 0) lua_unref(mState, module.ref);
  }
  mModules.clear();
}
