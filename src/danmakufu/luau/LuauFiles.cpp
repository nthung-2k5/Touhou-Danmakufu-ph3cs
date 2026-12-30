#include "danmakufu/luau/LuauRuntime.hpp"

#include "danmakufu/luau/LuauInternal.hpp"

#include <new>

using namespace danmakufu;
using namespace danmakufu::luau;

// The fs table and io.open: thin wrappers over ScriptFiles. Every operation is checked by the runtime's FilePolicy, and a
// failure comes back as `nil, message` rather than an error.

namespace {
const ScriptFiles &files(lua_State *L) { return runtimeOf(L).files(); }

int pushFailure(lua_State *L, const String &message) {
  lua_pushnil(L);
  lua_pushlstring(L, message.data(), message.size());
  return 2;
}

int pushSuccess(lua_State *L) {
  lua_pushboolean(L, 1);
  return 1;
}

int pushResult(lua_State *L, const FileResult<void> &result) { return result ? pushSuccess(L) : pushFailure(L, result.error()); }

// ---- fs ----

int fsRead(lua_State *L) {
  const FileResult<String> data = files(L).read(checkString(L, 1));
  if (!data) return pushFailure(L, data.error());
  lua_pushlstring(L, data->data(), data->size());
  return 1;
}

int fsWrite(lua_State *L) {
  const Str path = checkString(L, 1);
  const Str data = checkString(L, 2);
  return pushResult(L, files(L).write(path, data));
}

// fs.saveCommonData(path, bytes): fs.write for @std/engine/commondata, which a sandboxed script may use in the save folder. It takes nothing
// but an encoded area (commondata.lua's MAGIC), so it is no way round the sandbox for other files.
int fsSaveCommonData(lua_State *L) {
  const Str path = checkString(L, 1);
  const Str data = checkString(L, 2);
  if (!data.starts_with("DNCD")) return pushFailure(L, "not common data");
  return pushResult(L, files(L).write(path, data, FileAccess::Save));
}

int fsAppend(lua_State *L) {
  const Str path = checkString(L, 1);
  const Str data = checkString(L, 2);
  return pushResult(L, files(L).append(path, data));
}

int fsExists(lua_State *L) {
  const FileResult<bool> found = files(L).exists(checkString(L, 1));
  if (!found) return pushFailure(L, found.error());
  lua_pushboolean(L, *found ? 1 : 0);
  return 1;
}

int fsStat(lua_State *L) {
  const FileResult<FileStat> stat = files(L).stat(checkString(L, 1));
  if (!stat) return pushFailure(L, stat.error());

  lua_createtable(L, 0, 3);
  lua_pushboolean(L, stat->isDirectory ? 1 : 0);
  lua_setfield(L, -2, "isDirectory");
  lua_pushnumber(L, static_cast<double>(stat->size));
  lua_setfield(L, -2, "size");
  lua_pushnumber(L, static_cast<double>(stat->modified));
  lua_setfield(L, -2, "modified");
  return 1;
}

int fsList(lua_State *L) {
  const FileResult<Vec<DirectoryEntry>> entries = files(L).list(checkString(L, 1));
  if (!entries) return pushFailure(L, entries.error());

  lua_createtable(L, static_cast<int>(entries->size()), 0);
  int index = 1;
  for (const DirectoryEntry &entry : *entries) {
    lua_createtable(L, 0, 3);
    lua_pushlstring(L, entry.name.data(), entry.name.size());
    lua_setfield(L, -2, "name");
    lua_pushboolean(L, entry.isDirectory ? 1 : 0);
    lua_setfield(L, -2, "isDirectory");
    lua_pushnumber(L, static_cast<double>(entry.size));
    lua_setfield(L, -2, "size");
    lua_rawseti(L, -2, index++);
  }
  return 1;
}

int fsMkdir(lua_State *L) { return pushResult(L, files(L).makeDirectory(checkString(L, 1))); }

int fsRemove(lua_State *L) { return pushResult(L, files(L).remove(checkString(L, 1))); }

int fsRename(lua_State *L) {
  const Str from = checkString(L, 1);
  const Str to = checkString(L, 2);
  return pushResult(L, files(L).rename(from, to));
}

// ---- io.open: a file as an object ----

constexpr const char *FILE_METATABLE = "danmakufu.file";

// A file a script opened. Reading works on a copy of the whole file taken at open; writing collects the bytes and hands them
// to ScriptFiles on flush/close (a write handle replaces the file, an append handle adds to it).
struct FileHandle {
  enum class Mode : u8 { Read, Write, Append };

  const ScriptFiles *scriptFiles;
  String path;
  Mode mode;
  bool open{true};
  String data;
  usize position{0}; // read handles
  bool hasWritten{false};

  FileResult<void> flush() {
    if (mode == Mode::Read || !open) return {};
    if (mode == Mode::Write) return scriptFiles->write(path, data);

    FileResult<void> result = scriptFiles->append(path, data);
    if (result) data.clear();
    return result;
  }
};

FileHandle &checkFile(lua_State *L, const int index) {
  auto *handle = static_cast<FileHandle *>(luaL_checkudata(L, index, FILE_METATABLE));
  return *handle;
}

FileHandle &checkOpenFile(lua_State *L, const int index) {
  FileHandle &handle = checkFile(L, index);
  if (!handle.open) luaL_error(L, "attempt to use a closed file");
  return handle;
}

void destroyHandle(lua_State * /*L*/, void *memory) {
  auto *handle = static_cast<FileHandle *>(memory);
  (void)handle->flush(); // a file the script forgot to close still gets what it wrote
  handle->~FileHandle();
}

void pushFile(lua_State *L, const ScriptFiles *scriptFiles, const Str path, const FileHandle::Mode mode, String data) {
  void *memory = lua_newuserdatadtor(L, sizeof(FileHandle), destroyHandle);
  new (memory) FileHandle{scriptFiles, String{path}, mode, true, MOVE(data), 0, false};
  luaL_getmetatable(L, FILE_METATABLE);
  lua_setmetatable(L, -2);
}

// One line from the read position, without its line ending; false at the end of the data.
bool nextLine(FileHandle &handle, String &line, const bool keepEnding) {
  if (handle.position >= handle.data.size()) return false;

  const usize end = handle.data.find('\n', handle.position);
  const bool hasEnding = end != String::npos;
  const usize stop = hasEnding ? end : handle.data.size();

  line.assign(handle.data, handle.position, stop - handle.position);
  handle.position = hasEnding ? end + 1 : handle.data.size();

  if (keepEnding) {
    if (hasEnding) line += '\n';
  } else if (!line.empty() && line.back() == '\r') {
    line.pop_back(); // text files from Windows
  }
  return true;
}

int linesIterator(lua_State *L) {
  auto *handle = static_cast<FileHandle *>(lua_touserdata(L, lua_upvalueindex(1)));
  if (!handle || !handle->open) luaL_error(L, "file is already closed");

  String line;
  if (!nextLine(*handle, line, false)) {
    lua_pushnil(L);
    return 1;
  }
  lua_pushlstring(L, line.data(), line.size());
  return 1;
}

int fileRead(lua_State *L) {
  FileHandle &handle = checkOpenFile(L, 1);
  if (handle.mode != FileHandle::Mode::Read) return pushFailure(L, "file is not open for reading");

  // "a" the rest, "l" a line, "L" a line with its ending, a number that many bytes
  if (lua_type(L, 2) == LUA_TNUMBER) {
    const double wanted = lua_tonumber(L, 2);
    if (handle.position >= handle.data.size() && wanted > 0) {
      lua_pushnil(L);
      return 1;
    }
    const usize count = wanted > 0 ? static_cast<usize>(wanted) : 0;
    const String piece = handle.data.substr(handle.position, count);
    handle.position += piece.size();
    lua_pushlstring(L, piece.data(), piece.size());
    return 1;
  }

  const Str format = lua_isnoneornil(L, 2) ? Str{"l"} : checkString(L, 2);
  const Str spec = format.starts_with('*') ? format.substr(1) : format;

  if (spec == "a") {
    const String rest = handle.data.substr(handle.position);
    handle.position = handle.data.size();
    lua_pushlstring(L, rest.data(), rest.size());
    return 1;
  }
  if (spec == "l" || spec == "L") {
    String line;
    if (!nextLine(handle, line, spec == "L")) {
      lua_pushnil(L);
      return 1;
    }
    lua_pushlstring(L, line.data(), line.size());
    return 1;
  }
  luaL_error(L, "bad argument #2 to 'read' (invalid format)");
}

int fileWrite(lua_State *L) {
  FileHandle &handle = checkOpenFile(L, 1);
  if (handle.mode == FileHandle::Mode::Read) return pushFailure(L, "file is not open for writing");

  const int count = lua_gettop(L);
  for (int i = 2; i <= count; ++i) {
    if (lua_type(L, i) != LUA_TSTRING && lua_type(L, i) != LUA_TNUMBER) luaL_typeerror(L, i, "string");
    size_t length = 0;
    const char *piece = lua_tolstring(L, i, &length); // a number is converted
    handle.data.append(piece, length);
  }
  handle.hasWritten = true;

  lua_pushvalue(L, 1); // so writes can be chained
  return 1;
}

int fileLines(lua_State *L) {
  checkOpenFile(L, 1);
  lua_pushvalue(L, 1);
  lua_pushcclosure(L, linesIterator, "lines", 1);
  return 1;
}

int fileSeek(lua_State *L) {
  FileHandle &handle = checkOpenFile(L, 1);
  const Str whence = lua_isnoneornil(L, 2) ? Str{"cur"} : checkString(L, 2);
  const double offset = luaL_optnumber(L, 3, 0.0);

  if (handle.mode != FileHandle::Mode::Read) {
    // Output is written in order: all there is to ask is where the end is
    if (offset != 0.0 || whence == "set") return pushFailure(L, "seek is not supported on a file opened for writing");
    lua_pushnumber(L, static_cast<double>(handle.data.size()));
    return 1;
  }

  double base = 0;
  if (whence == "set") {
    base = 0;
  } else if (whence == "cur") {
    base = static_cast<double>(handle.position);
  } else if (whence == "end") {
    base = static_cast<double>(handle.data.size());
  } else {
    luaL_error(L, "bad argument #2 to 'seek' (invalid option '%s')", String{whence}.c_str());
  }

  const double target = base + offset;
  if (target < 0) return pushFailure(L, "invalid seek");
  handle.position = std::min(static_cast<usize>(target), handle.data.size());
  lua_pushnumber(L, static_cast<double>(handle.position));
  return 1;
}

int fileFlush(lua_State *L) {
  FileHandle &handle = checkOpenFile(L, 1);
  const FileResult<void> result = handle.flush();
  if (!result) return pushFailure(L, result.error());
  lua_pushvalue(L, 1);
  return 1;
}

int fileClose(lua_State *L) {
  FileHandle &handle = checkOpenFile(L, 1);
  const FileResult<void> result = handle.flush();
  handle.open = false;
  handle.data.clear();
  return pushResult(L, result);
}

int fileToString(lua_State *L) {
  const FileHandle &handle = checkFile(L, 1);
  const String text = handle.open ? "file (" + handle.path + ")" : String{"file (closed)"};
  lua_pushlstring(L, text.data(), text.size());
  return 1;
}

int ioOpen(lua_State *L) {
  const Str path = checkString(L, 1);
  const Str modeText = lua_isnoneornil(L, 2) ? Str{"r"} : checkString(L, 2);

  // r, w, a, optionally followed by b or t (no difference here); "r+" and the like are not offered
  FileHandle::Mode mode = FileHandle::Mode::Read;
  if (!modeText.empty() && modeText[0] == 'r') {
    mode = FileHandle::Mode::Read;
  } else if (!modeText.empty() && modeText[0] == 'w') {
    mode = FileHandle::Mode::Write;
  } else if (!modeText.empty() && modeText[0] == 'a') {
    mode = FileHandle::Mode::Append;
  } else {
    return pushFailure(L, "invalid mode (use r, w or a)");
  }
  if (modeText.size() > 2 || (modeText.size() == 2 && modeText[1] != 'b' && modeText[1] != 't')) {
    return pushFailure(L, "invalid mode (use r, w or a, then b or t)");
  }

  const ScriptFiles &scriptFiles = files(L);
  if (mode == FileHandle::Mode::Read) {
    FileResult<String> data = scriptFiles.read(path);
    if (!data) return pushFailure(L, data.error());
    pushFile(L, &scriptFiles, path, mode, MOVE(*data));
    return 1;
  }

  // Opening for writing creates (or empties) the file at once, like fopen, so a refusal shows up here
  const FileResult<void> created = mode == FileHandle::Mode::Write ? scriptFiles.write(path, "") : scriptFiles.append(path, "");
  if (!created) return pushFailure(L, created.error());
  pushFile(L, &scriptFiles, path, mode, {});
  return 1;
}

int ioLines(lua_State *L) {
  const Str path = checkString(L, 1);
  FileResult<String> data = files(L).read(path);
  if (!data) luaL_error(L, "%s", data.error().c_str());

  pushFile(L, &files(L), path, FileHandle::Mode::Read, MOVE(*data));
  lua_pushcclosure(L, linesIterator, "lines", 1);
  return 1;
}
} // namespace

void luau::openFileLibrary(lua_State *L) {
  const luaL_Reg fs[] = {
    {"read", fsRead},     {"write", fsWrite},   {"append", fsAppend}, {"exists", fsExists}, {"stat", fsStat},
    {"list", fsList},     {"mkdir", fsMkdir},   {"remove", fsRemove}, {"rename", fsRename}, {"saveCommonData", fsSaveCommonData},
    {nullptr, nullptr},
  };
  luaL_register(L, "fs", fs);

  // which of these a script may actually use is decided per call by the FilePolicy: this is what it was granted
  const char *level = "sandbox";
  switch (runtimeOf(L).files().policy().level()) {
  case FileAccessLevel::SANDBOX:
    level = "sandbox";
    break;
  case FileAccessLevel::GAME:
    level = "game";
    break;
  case FileAccessLevel::FULL:
    level = "full";
    break;
  }
  lua_pushstring(L, level);
  lua_setfield(L, -2, "level");
  lua_pop(L, 1);

  const luaL_Reg io[] = {{"open", ioOpen}, {"lines", ioLines}, {nullptr, nullptr}};
  luaL_register(L, "io", io);
  lua_pop(L, 1);

  // the methods of a file
  luaL_newmetatable(L, FILE_METATABLE);
  const luaL_Reg methods[] = {
    {"read", fileRead},   {"write", fileWrite}, {"lines", fileLines}, {"seek", fileSeek},
    {"flush", fileFlush}, {"close", fileClose}, {nullptr, nullptr},
  };
  lua_createtable(L, 0, 6);
  luaL_register(L, nullptr, methods);
  lua_setfield(L, -2, "__index");
  lua_pushcfunction(L, fileToString, "__tostring");
  lua_setfield(L, -2, "__tostring");
  lua_pushstring(L, "file");
  lua_setfield(L, -2, "__type");
  lua_setreadonly(L, -1, true);
  lua_pop(L, 1);
}
