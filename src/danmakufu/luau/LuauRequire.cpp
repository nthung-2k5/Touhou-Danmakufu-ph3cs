#include "danmakufu/luau/LuauRuntime.hpp"

#include "danmakufu/core/Path.hpp"
#include "danmakufu/luau/LuauInternal.hpp"

#include <fstream>

using namespace danmakufu;
using namespace danmakufu::luau;

namespace {
int luaRequire(lua_State *L) {
  const Str spec = checkString(L, 1);
  ThreadContext *context = contextOf(L);
  return runtimeOf(L).requireModule(L, context ? context->owner : nullptr, spec);
}

// Splits a module name on '/' (a '\' counts as one). Nothing for a name that tries to leave the game folder.
// "./x" is relative to the script that asks; "@std/x" is looked for in the bundled libraries only.
Option<Vec<String>> moduleParts(const Str spec, bool &relativeToScript, bool &libraryOnly) {
  if (spec.empty() || spec.find('\0') != Str::npos || spec.find(':') != Str::npos) return {};

  String normalized{spec};
  ranges::replace(normalized, '\\', '/');
  if (normalized.starts_with('/')) return {};

  relativeToScript = normalized.starts_with("./");
  if (relativeToScript) normalized.erase(0, 2);
  libraryOnly = normalized.starts_with("@std/");
  if (libraryOnly) normalized.erase(0, 5);

  Vec<String> parts;
  usize start = 0;
  while (start <= normalized.size()) {
    usize end = normalized.find('/', start);
    if (end == String::npos) end = normalized.size();
    const String part = normalized.substr(start, end - start);
    start = end + 1;

    if (part.empty() || part == ".") continue;
    if (part == "..") return {}; // no way out of the game folder, nor up out of a library
    parts.push_back(part);
  }
  if (parts.empty()) return {};
  return parts;
}

Option<path_t> canonicalOf(const path_t &path) {
  std::error_code ec;
  path_t result = fs::weakly_canonical(path, ec);
  if (ec || !result.is_absolute()) return {};
  return result;
}
} // namespace

int LuauRuntime::requireModule(lua_State *L, TaskGroup *requester, const Str spec) {
  bool relativeToScript = false;
  bool libraryOnly = false;
  const Option<Vec<String>> parts = moduleParts(spec, relativeToScript, libraryOnly);
  if (!parts) luaL_error(L, "invalid module name '%s' (no '..', no absolute paths)", String{spec}.c_str());

  path_t relative;
  for (const String &part : *parts) relative /= part;

  // Where to look: next to the requiring script for "./x", the bundled libraries for "@std/x", otherwise the game folder
  Vec<path_t> bases;
  if (relativeToScript) {
    bases.push_back(root() / (requester ? path_t{requester->directory()} : path_t{}));
  } else if (libraryOnly) {
    bases = mLibraryRoots;
  } else {
    bases.push_back(root());
  }

  // "x" is looked for as x.lua, x.luau, x/init.lua, x/init.luau; a name that already ends in .lua or .luau is that file
  const bool hasExtension = relative.extension() == ".lua" || relative.extension() == ".luau";
  Vec<String> endings = {".lua", ".luau", "/init.lua", "/init.luau"};
  if (hasExtension) endings.insert(endings.begin(), "");
  Option<path_t> found;
  for (const path_t &base : bases) {
    for (const String &ending : endings) {
      path_t candidate = base / relative;
      candidate += ending;

      std::error_code ec;
      if (!fs::is_regular_file(candidate, ec)) continue;

      // Judged by where it really is: a link or a folder junction cannot lead out
      const Option<path_t> real = canonicalOf(candidate);
      if (!real) continue;
      const bool allowed = Path::isRelativeTo(*real, root()) || ranges::any_of(mLibraryRoots, [&](const path_t &library) {
                             return Path::isRelativeTo(*real, library);
                           });
      if (!allowed) continue;

      found = *real;
      break;
    }
    if (found) break;
  }
  if (!found) luaL_error(L, "module '%s' not found", String{spec}.c_str());

  const String key = found->generic_string();
  Module &module = mModules[key];
  if (module.loading) luaL_error(L, "module '%s' requires itself (a cycle)", String{spec}.c_str());
  if (module.ref >= 0) {
    lua_getref(L, module.ref);
    return 1;
  }

  std::ifstream in{*found, std::ios::binary};
  if (!in) luaL_error(L, "cannot read module '%s'", String{spec}.c_str());
  const String source{std::istreambuf_iterator<char>{in}, std::istreambuf_iterator<char>{}};
  noteFile(*found);

  std::error_code ec;
  const path_t shown = fs::relative(*found, root(), ec);
  const String chunkName = "=" + (ec ? *found : shown).generic_string();

  // The module runs once, on a thread of its own with its own globals, as part of the script that asked for it
  lua_State *thread = lua_newthread(L); // stays on L's stack while it works
  luaL_sandboxthread(thread);
  ThreadContext context{requester, nullptr};
  lua_setthreaddata(thread, &context);

  if (const String error = compileChunk(thread, chunkName, source); !error.empty()) {
    lua_setthreaddata(thread, nullptr);
    luaL_error(L, "module '%s': %s", String{spec}.c_str(), error.c_str());
  }

  module.loading = true;
  const int status = callProtected(thread, 0, 1);
  module.loading = false;
  lua_setthreaddata(thread, nullptr);

  if (status != LUA_OK) {
    mModules.erase(key); // so a fixed module can be required again
    luaL_error(L, "module '%s': %s", String{spec}.c_str(), popError(thread).c_str());
  }

  // A module that returns nothing counts as true, so that requiring it twice is not a second run
  if (lua_isnil(thread, -1)) {
    lua_pop(thread, 1);
    lua_pushboolean(thread, 1);
  }
  module.ref = lua_ref(thread, -1);
  lua_xmove(thread, L, 1);
  lua_remove(L, -2); // the thread
  return 1;
}

void luau::openRequireLibrary(lua_State *L) {
  lua_pushcfunction(L, luaRequire, "require");
  lua_setglobal(L, "require");
}
