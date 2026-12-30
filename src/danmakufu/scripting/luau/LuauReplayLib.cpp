#include "danmakufu/scripting/luau/LuauStage.hpp"

#include "danmakufu/script_core/ReplayFile.hpp"
#include "danmakufu/stage/ProgramRunner.hpp"

#include <format>

#include <lua.h>
#include <lualib.h>

#include <unordered_map>

using namespace danmakufu;

// The table `replay`: the engine's replay files as objects a script can hold. A script never gets a path or the bytes of a replay: it
// names a store (what the replays of one script are filed under) and a slot, and gets numbers that stand for what the engine loaded,
// recorded or built - a stage replay (one stage's seed, keys and score) or a replay file (who played, when, and the stages) - and hands
// them back to ask for something done with them.

namespace {
constexpr int FIRST_SLOT = ReplayStore::FIRST_INDEX;
constexpr int LAST_SLOT = ReplayStore::LAST_INDEX;

// Held until the script releases them (a stage replay a stage is recording into has to stay where it is: the stage keeps a pointer)
std::unordered_map<int, StageReplay> sStages;
std::unordered_map<int, ReplayFile> sFiles;
int sNextId = 1;

// A store name becomes part of a file name: nothing that could lead somewhere else.
bool validStoreName(const Str name) {
  if (name.empty() || name.size() > 128 || name.find("..") != Str::npos) return false;
  return name.find_first_of("/\\:*?\"<>|") == Str::npos;
}

ReplayStore checkStore(lua_State *L, const int index) {
  size_t length = 0;
  const char *text = luaL_checklstring(L, index, &length);
  if (!validStoreName({text, length})) luaL_error(L, "bad argument #%d (not a replay store name)", index);
  return ReplayStore{String{text, length}};
}

int checkSlot(lua_State *L, const int index) {
  const int slot = static_cast<int>(luaL_checkinteger(L, index));
  if (slot < FIRST_SLOT || slot > LAST_SLOT) luaL_error(L, "bad argument #%d (a replay slot is %d to %d)", index, FIRST_SLOT, LAST_SLOT);
  return slot;
}

ReplayFile &checkFile(lua_State *L, const int index) {
  const auto it = sFiles.find(static_cast<int>(luaL_checkinteger(L, index)));
  if (it == sFiles.end()) luaL_error(L, "bad argument #%d (no such replay file)", index);
  return it->second;
}

StageReplay &checkStage(lua_State *L, const int index) {
  const auto it = sStages.find(static_cast<int>(luaL_checkinteger(L, index)));
  if (it == sStages.end()) luaL_error(L, "bad argument #%d (no such stage replay)", index);
  return it->second;
}

void setString(lua_State *L, const char *key, const String &value) {
  lua_pushlstring(L, value.data(), value.size());
  lua_setfield(L, -2, key);
}

void setNumber(lua_State *L, const char *key, const double value) {
  lua_pushnumber(L, value);
  lua_setfield(L, -2, key);
}

int addFile(ReplayFile file) {
  const int id = sNextId++;
  sFiles.emplace(id, MOVE(file));
  return id;
}

int addStage(StageReplay stage) {
  const int id = sNextId++;
  sStages.emplace(id, MOVE(stage));
  return id;
}

void pushInfo(lua_State *L, const ReplayFile &file) {
  lua_createtable(L, 0, 6);
  setNumber(L, "index", file.index);
  setString(L, "userName", file.userName);
  setString(L, "playerName", file.playerName);
  setString(L, "date", ReplayFile::formatTicks(file.dateTicks));
  setNumber(L, "totalScore", static_cast<double>(file.totalScore));
  setNumber(L, "stageCount", static_cast<double>(file.stages.size()));
}

// replay.userData(file): what a script kept with the replay file (an area of common data, as bytes), or nil if nothing
int replayUserData(lua_State *L) {
  const ReplayFile &file = checkFile(L, 1);
  if (file.userData.empty()) {
    lua_pushnil(L);
  } else {
    lua_pushlstring(L, file.userData.data(), file.userData.size());
  }
  return 1;
}

// replay.setUserData(file, bytes): keeps those bytes with the replay file (saved with it). True, or false if they are too many.
int replaySetUserData(lua_State *L) {
  ReplayFile &file = checkFile(L, 1);
  size_t length = 0;
  const char *bytes = luaL_checklstring(L, 2, &length);
  const bool fits = length <= static_cast<size_t>(ReplayFile::MAX_BLOB_BYTES);
  if (fits) file.userData.assign(bytes, length);
  lua_pushboolean(L, fits ? 1 : 0);
  return 1;
}

// ---- the stage that ran last ----

// replay.lastRun(): { scriptName, playerName, score, frames } for the stage that ran last, or nil
int replayLastRun(lua_State *L) {
  const Option<LuauLastRun> &last = luauLastRun();
  if (!last) {
    lua_pushnil(L);
    return 1;
  }

  lua_createtable(L, 0, 4);
  setString(L, "scriptName", last->scriptName);
  setString(L, "playerName", last->playerName);
  setNumber(L, "score", static_cast<double>(last->replay.score));
  setNumber(L, "frames", static_cast<double>(last->replay.frames()));
  return 1;
}

// replay.fromLastRun(): a replay file of the stage that ran last (as played by nobody yet), or nil if it recorded nothing
int replayFromLastRun(lua_State *L) {
  const Option<LuauLastRun> &last = luauLastRun();
  if (!last || !last->replay.isRecorded()) {
    lua_pushnil(L);
    return 1;
  }

  ReplayFile file;
  file.playerName = last->playerName;
  file.dateTicks = ReplayFile::nowTicks();
  file.totalScore = last->replay.score;
  file.stages.push_back(last->replay);
  lua_pushinteger(L, addFile(MOVE(file)));
  return 1;
}

// ---- saved replays ----

// replay.slots(store): a list of FIRST_SLOT..LAST_SLOT entries, each false (empty) or { index, userName, playerName, date,
// totalScore, stageCount }
int replaySlots(lua_State *L) {
  const ReplayStore store = checkStore(L, 1);

  lua_createtable(L, LAST_SLOT, 0);
  for (int slot = FIRST_SLOT; slot <= LAST_SLOT; ++slot) {
    if (const Option<ReplayFile> file = store.load(slot)) {
      pushInfo(L, *file);
    } else {
      lua_pushboolean(L, 0);
    }
    lua_rawseti(L, -2, slot);
  }
  return 1;
}

// replay.load(store, slot): the replay file in the slot, or nil
int replayLoad(lua_State *L) {
  const ReplayStore store = checkStore(L, 1);
  const int slot = checkSlot(L, 2);

  Option<ReplayFile> file = store.load(slot);
  if (!file) {
    lua_pushnil(L);
    return 1;
  }
  lua_pushinteger(L, addFile(MOVE(*file)));
  return 1;
}

// replay.list(store): every replay file of the store, by slot
int replayList(lua_State *L) {
  const ReplayStore store = checkStore(L, 1);

  lua_createtable(L, 0, 0);
  int n = 0;
  for (ReplayFile &file : store.loadAll()) {
    lua_pushinteger(L, addFile(MOVE(file)));
    lua_rawseti(L, -2, ++n);
  }
  return 1;
}

// replay.saveFile(store, slot, file, userName): files the replay in the slot, as played by `userName`. true, or nil and why.
int replaySaveFile(lua_State *L) {
  const ReplayStore store = checkStore(L, 1);
  const int slot = checkSlot(L, 2);
  ReplayFile &file = checkFile(L, 3);
  size_t length = 0;
  const char *name = luaL_checklstring(L, 4, &length);

  if (!file.canSave()) {
    lua_pushnil(L);
    lua_pushstring(L, "a stage of the replay was continued: it cannot be played back, so it is not saved");
    return 2;
  }

  file.userName = String{name, length};
  file.dateTicks = ReplayFile::nowTicks();

  if (!store.save(file, slot)) {
    lua_pushnil(L);
    lua_pushstring(L, "the replay could not be written");
    return 2;
  }
  lua_pushboolean(L, 1);
  return 1;
}

// ---- replay files ----

// replay.newFile(playerName): an empty replay file, dated now
int replayNewFile(lua_State *L) {
  size_t length = 0;
  const char *name = luaL_checklstring(L, 1, &length);

  ReplayFile file;
  file.playerName = String{name, length};
  file.dateTicks = ReplayFile::nowTicks();
  lua_pushinteger(L, addFile(MOVE(file)));
  return 1;
}

// replay.info(file): { index, userName, playerName, date, totalScore, stageCount }
int replayInfo(lua_State *L) {
  pushInfo(L, checkFile(L, 1));
  return 1;
}

// replay.canSave(file): false when a stage of it was continued (it would not play back)
int replayCanSave(lua_State *L) {
  lua_pushboolean(L, checkFile(L, 1).canSave() ? 1 : 0);
  return 1;
}

// replay.addStage(file, stage): a copy of the stage replay joins the file's stages, and the score made in it the total
int replayAddStage(lua_State *L) {
  ReplayFile &file = checkFile(L, 1);
  const StageReplay &stage = checkStage(L, 2);
  file.stages.push_back(stage);
  file.totalScore += stage.earnedScore(); // (its score goes on from what was carried in)
  return 0;
}

// replay.stage(file, n): a copy of the file's n-th stage (from 1) to play back, or nil
int replayStage(lua_State *L) {
  const ReplayFile &file = checkFile(L, 1);
  const auto n = static_cast<usize>(luaL_checkinteger(L, 2));
  if (n < 1 || n > file.stages.size()) {
    lua_pushnil(L);
    return 1;
  }
  lua_pushinteger(L, addStage(file.stages[n - 1]));
  return 1;
}

// replay.checkPrograms(file): nil if every stage may play back, else why not: a bullet program file it was recorded with has changed
// (shown and logged; with --replay-ignore-program-hash only a warning, and nil). A stage also checks itself when it starts.
int replayCheckPrograms(lua_State *L) {
  const ReplayFile &file = checkFile(L, 1);
  for (usize i = 0; i < file.stages.size(); ++i) {
    const String why =
      danmakufu::stage::programCatalog().checkReplay(file.stages[i].programs, std::format("stage {}", i + 1), false);
    if (!why.empty()) {
      lua_pushlstring(L, why.data(), why.size());
      return 1;
    }
  }
  lua_pushnil(L);
  return 1;
}

// ---- stage replays ----

// replay.newStage(): an empty stage replay: a stage started with it records into it
int replayNewStage(lua_State *L) {
  lua_pushinteger(L, addStage(StageReplay{}));
  return 1;
}

// replay.stageScore(stage): the score the stage ended with
int replayStageScore(lua_State *L) {
  lua_pushnumber(L, static_cast<double>(checkStage(L, 1).score));
  return 1;
}

// replay.setStartAreas(stage, areas): keeps the common data areas (name -> bytes) a stage about to be recorded starts with
int replaySetStartAreas(lua_State *L) {
  StageReplay &stage = checkStage(L, 1);
  luaL_checktype(L, 2, LUA_TTABLE);

  std::map<String, String> areas;
  lua_pushnil(L);
  while (lua_next(L, 2) != 0) {
    if (lua_type(L, -2) != LUA_TSTRING || lua_type(L, -1) != LUA_TSTRING) luaL_error(L, "bad argument #2 (area names and their bytes)");
    size_t nameLength = 0;
    size_t length = 0;
    const char *name = lua_tolstring(L, -2, &nameLength);
    const char *bytes = lua_tolstring(L, -1, &length);
    if (length > static_cast<size_t>(ReplayFile::MAX_BLOB_BYTES)) luaL_error(L, "the common data area '%s' is too big for a replay", name);
    areas[String{name, nameLength}] = String{bytes, length};
    lua_pop(L, 1);
  }
  if (areas.size() > static_cast<size_t>(ReplayFile::MAX_AREAS_PER_STAGE)) luaL_error(L, "too many common data areas for a replay");
  stage.startAreas = MOVE(areas);
  return 0;
}

// replay.startAreas(stage): the areas (name -> bytes) a recorded stage started with, or nil for a stage replay with no recording yet
int replayStartAreas(lua_State *L) {
  const StageReplay &stage = checkStage(L, 1);
  if (!stage.isRecorded()) {
    lua_pushnil(L);
    return 1;
  }
  lua_createtable(L, 0, static_cast<int>(stage.startAreas.size()));
  for (const auto &[name, bytes] : stage.startAreas) {
    lua_pushlstring(L, name.data(), name.size());
    lua_pushlstring(L, bytes.data(), bytes.size());
    lua_rawset(L, -3);
  }
  return 1;
}

// replay.release(id): forgets a replay file or a stage replay
int replayRelease(lua_State *L) {
  const int id = static_cast<int>(luaL_checkinteger(L, 1));
  sFiles.erase(id);
  sStages.erase(id);
  return 0;
}

const NativeEntry REPLAY_NATIVES[] = {
  {"lastRun", replayLastRun},   {"fromLastRun", replayFromLastRun}, {"slots", replaySlots},
  {"load", replayLoad},         {"list", replayList},               {"saveFile", replaySaveFile},
  {"newFile", replayNewFile},   {"info", replayInfo},               {"addStage", replayAddStage},
  {"userData", replayUserData}, {"setUserData", replaySetUserData}, {"checkPrograms", replayCheckPrograms},
  {"stage", replayStage},       {"newStage", replayNewStage},       {"stageScore", replayStageScore},
  {"release", replayRelease},   {"canSave", replayCanSave},
  {"startAreas", replayStartAreas}, {"setStartAreas", replaySetStartAreas},
};
} // namespace

StageReplay *danmakufu::findStageReplay(const int id) {
  const auto it = sStages.find(id);
  return it == sStages.end() ? nullptr : &it->second;
}

Span<const NativeEntry> danmakufu::replayNatives() { return REPLAY_NATIVES; }
