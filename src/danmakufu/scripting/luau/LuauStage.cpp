#include "danmakufu/scripting/luau/LuauStage.hpp"

#include "danmakufu/configuration/DnhConfiguration.hpp"
#include "danmakufu/core/Log.hpp"
#include "danmakufu/core/Path.hpp"
#include "danmakufu/scripting/luau/LuauBackend.hpp"
#include "danmakufu/main/Application.hpp"
#include "danmakufu/script_core/ReplayFile.hpp"
#include "danmakufu/luau/LuauCatalog.hpp"
#include "danmakufu/interop/GraphicsInterop.hpp"
#include "danmakufu/interop/SystemInterop.hpp"
#include "danmakufu/interop/StageInterop.hpp"
#include "danmakufu/interop/ShotInterop.hpp"
#include "danmakufu/interop/MovementInterop.hpp"
#include "danmakufu/stage/Events.hpp"
#include "danmakufu/stage/ProgramRunner.hpp"

#include <format>

#include <lua.h>
#include <lualib.h>
#include "danmakufu/Engine.hpp"
#include "danmakufu/scripting/ScriptHost.hpp"
#include "danmakufu/scripting/ScriptWorld.hpp"

using namespace danmakufu;

namespace {
constexpr int32_t PLAYER_STATE_END = 3; // stage::PlayerObject::STATE_END
constexpr int32_t REPLAY_OFF = 0;
constexpr int32_t REPLAY_RECORD = 1;
constexpr int32_t REPLAY_PLAY = 2;

String relativeToGame(const String &path) {
  std::error_code ec;
  const path_t relative = fs::relative(path_t{path}, Path::getExecutableDirectory(), ec);
  return (ec || relative.empty() ? path_t{path} : relative).generic_string();
}

// What a script file is called in a replay: its #ReplayName if it says one, else its file name without the extension.
String replayNameOf(const String &file, const String &fallback) {
  const path_t path = path_t{file}.is_absolute() ? path_t{file} : Path::getExecutableDirectory() / file;
  if (const Option<ScriptHeader> header = readLuauScriptHeader(path); header && !header->replayName.empty()) {
    return header->replayName;
  }
  return fallback.empty() ? path.stem().generic_string() : fallback;
}

const char *kindName(const ScriptHeaderKind kind) {
  switch (kind) {
  case ScriptHeaderKind::Single:
    return "single";
  case ScriptHeaderKind::Plural:
    return "plural";
  case ScriptHeaderKind::Stage:
    return "stage";
  case ScriptHeaderKind::Package:
    return "package";
  case ScriptHeaderKind::Player:
    return "player";
  }
  return "stage";
}

String lowerAscii(String text) {
  ranges::transform(text, text.begin(), [](const unsigned char c) { return static_cast<char>(std::tolower(c)); });
  return text;
}

// Whether the script's file returned a table with a `hud` (or its initialize set one)
bool hasHud(const LuauRuntime &runtime, const LuauScript &script) {
  lua_State *L = runtime.state();
  script.pushTable(L);
  const int table = lua_gettop(L);
  const bool found = lua_istable(L, table) && lua_rawgetfield(L, table, "hud") != LUA_TNIL;
  lua_settop(L, table - 1);
  return found;
}
} // namespace

LuauStage::LuauStage(LuauRuntime &runtime, LuauStageParams params) : mRuntime{runtime}, mParams{MOVE(params)} {
  mScriptRelative = relativeToGame(mParams.scriptPath);
  if (mParams.playerPath.empty()) mParams.playerPath = DEFAULT_PLAYER;

  mScriptName = path_t{mScriptRelative}.stem().generic_string();
  mPlayerName = replayNameOf(mParams.playerPath, {});

  mReplay = mParams.externalReplay ? mParams.externalReplay : (mParams.replay ? &*mParams.replay : nullptr);
}

Option<LuauLastRun> &danmakufu::luauLastRun() {
  static Option<LuauLastRun> last;
  return last;
}

Box<LuauStage> LuauStage::start(LuauRuntime &runtime, LuauStageParams params) {
  if (sCurrent) {
    DNH_LOG_ERROR("LuauStage: a stage is already running; only one can run at a time");
    return nullptr;
  }

  Box<LuauStage> stage{new LuauStage(runtime, MOVE(params))};
  sCurrent = stage.get();

  StageReplay *replay = stage->mReplay;
  // A replay whose bullet programs changed would drift: refused before anything starts
  if (replay && replay->isRecorded()) {
    if (!danmakufu::stage::programCatalog().checkReplay(replay->programs, std::format("stage {}", stage->mScriptName), true).empty()) {
      return nullptr;
    }
  }
  StageRunner::startReplay(*stage, replay);
  stage->mReplayStarted = replay != nullptr;
  stage->mStart = StageRunner::startState(replay, stage->mParams.carry);

  const auto fail = [&]() -> Box<LuauStage> {
    // what the managed StageRun does when its script fails to load: stop everything, report the stage as broken off. What it made so far
    // goes too when a package started it, which carries on without it.
    if (stage->mParams.trace) (void)stage->mParams.trace->complete(StageResult::BrokenOff, stage->score(), stage->graze());
    stage->release(stage->mParams.resetStageOnFinish);
    return nullptr;
  };

  // All objects and sound players created while loading the framework and stage script belong to the Stage scope.
  {
    ScriptWorld::ScopedOwner stageScope(engine().scriptWorld(), ResourceScope::Stage);

    // The framework first, so the stage script finds the player and the event dispatch already there
    stage->mFramework = runtime.load(FRAMEWORK_SCRIPT);
    if (!stage->mFramework) return fail();

    if (stage->mParams.pauseMenu && !(stage->mReplay && stage->mReplay->playing)) {
      stage->mPauseMenu = runtime.load(PAUSE_CONTROLLER_SCRIPT);
      if (!stage->mPauseMenu) return fail();
    }

    if (!stage->isBossStep()) {
      stage->mStageScript = runtime.load(stage->mParams.scriptPath);
      if (!stage->mStageScript) return fail();
      if (hasHud(runtime, *stage->mStageScript)) {
        DNH_LOG_ERROR("LuauStage: [{}] sets hud, which is for package scripts; a stage draws its own with --@customHud true", stage->mScriptRelative);
        return fail();
      }
    }
  }

  TaskScheduler &script = stage->mStageScript ? stage->mStageScript->tasks() : stage->mNoScript;
  StageTrace *trace = stage->mParams.trace ? &*stage->mParams.trace : nullptr;
  stage->mRunner = std::make_unique<StageRunner>(*stage, stage->mFramework->tasks(), script, replay, trace);
  if (stage->mParams.resetStageOnFinish) stage->mRunner->setResetStageOnFinish(true);
  if (stage->mParams.holdWhenOver) stage->mRunner->setHoldWhenOver(true);
  return stage;
}

LuauStage::~LuauStage() {
  if (sCurrent == this) sCurrent = nullptr;
}

void LuauStage::tick() {
  ScriptWorld::ScopedOwner stageScope(engine().scriptWorld(), ResourceScope::Stage);
  mRunner->tick();
  if (mPauseMenu) mPauseMenu->tick(); // not part of the stage's frames: it runs while the stage is held
}

double LuauStage::decidePlayer(const stage::PlayerDecision &decision) {
  if (!mFramework) return decision.cost; // still loading: nothing listens yet

  const double arguments[] = {
    static_cast<double>(decision.kind), static_cast<double>(decision.hitObject), static_cast<double>(decision.hitType), decision.cost
  };
  ++sDeciding;
  const Option<double> answer = mRuntime.callMethod(*mFramework, "decidePlayer", arguments);
  --sDeciding;
  return answer.value_or(decision.cost);
}

void LuauStage::release(const bool resetStage) {
  if (mRunner) {
    mRunner->release(resetStage);
    // the end screen offers to save this run, and the stage will be gone by then
    if (mParams.recordLastRun && mReplay) luauLastRun() = LuauLastRun{mScriptName, mPlayerName, *mReplay};
  } else {
    // never got as far as running: only the replay and the native stage to undo
    if (mReplayStarted) replayStop();
    if (resetStage) this->resetStage();
  }

  // the scripts (and their tasks) go with the stage
  if (mStageScript) mRuntime.unload(mStageScript);
  if (mPauseMenu) mRuntime.unload(mPauseMenu);
  if (mFramework) mRuntime.unload(mFramework);
  mStageScript = nullptr;
  mPauseMenu = nullptr;
  mFramework = nullptr;
  if (sCurrent == this) sCurrent = nullptr;
}

bool LuauStage::playerIsOut() const {
  const int32_t player = Stg_GetPlayerObjectID();
  return player >= 0 && Stg_Player_GetState(player) == PLAYER_STATE_END;
}

bool LuauStage::scriptDone() const {
  // a script is over when its main loop and every task it started have finished; a boss step when the scene has played every step
  return isBossStep() ? mSceneDone : (mStageScript ? mStageScript->tasks().count() == 0 : true);
}

i64 LuauStage::score() const { return static_cast<i64>(Stg_Info_GetScore()); }
i64 LuauStage::graze() const { return static_cast<i64>(Stg_Info_GetGraze()); }

StageState LuauStage::state() const {
  StageState result;
  result.score = Stg_Info_GetScore();
  result.graze = Stg_Info_GetGraze();
  result.point = Stg_Info_GetPoint();
  if (const int32_t player = Stg_GetPlayerObjectID(); player >= 0) {
    result.life = Stg_Player_GetLife(player);
    result.spell = Stg_Player_GetSpell(player);
    result.power = Stg_Player_GetPower(player);
    result.deathbombFrames = Stg_Player_GetRebirthFrame(player);
    result.x = Stg_Object_GetX(player);
    result.y = Stg_Object_GetY(player);
  }
  return result;
}

void LuauStage::applyCarry() {
  if (!mStart) return;
  Stg_Info_SetScore(mStart->score);
  Stg_Info_SetGraze(mStart->graze);
  Stg_Info_SetPoint(mStart->point);
  if (const int32_t player = Stg_GetPlayerObjectID(); player >= 0) {
    Stg_Player_SetLife(player, mStart->life);
    Stg_Player_SetSpell(player, mStart->spell);
    Stg_Player_SetPower(player, mStart->power);
    Stg_Player_SetRebirthFrame(player, mStart->deathbombFrames);
    if (mStart->x) Stg_Object_SetX(player, static_cast<float>(*mStart->x));
    if (mStart->y) Stg_Object_SetY(player, static_cast<float>(*mStart->y));
  }
}

StageTrace::Frame LuauStage::traceFrame(const i32 frame) const {
  StageTrace::Frame result;
  result.frame = frame;
  result.score = score();
  result.graze = graze();
  result.shots = Stg_GetShotCountAll();

  const int32_t player = Stg_GetPlayerObjectID();
  if (player >= 0) {
    result.hasPlayer = true;
    result.playerX = Stg_Object_GetX(player);
    result.playerY = Stg_Object_GetY(player);
    result.playerLife = Stg_Player_GetLife(player);
  }
  return result;
}

void LuauStage::setFrozen(const bool frozen) { Stg_SetPaused(frozen ? 1 : 0); }
void LuauStage::setSlowSkip(const bool skip) { Stg_SetSlowSkip(skip ? 1 : 0); }
void LuauStage::resetStage() { Stg_ResetStage(); }
u32 LuauStage::randSeed() const { return Stg_Rand_GetSeed(); }
void LuauStage::setRandSeed(const u32 seed) { Stg_Rand_SetSeed(seed); }
void LuauStage::replayRecord() { Stg_Replay_Start(REPLAY_RECORD, nullptr, 0); }

void LuauStage::replayPlay(const Span<const u32> keys) {
  mRuntime.setWritesBlocked(true); // a recording must not be able to change the disk
  Stg_Replay_Start(REPLAY_PLAY, keys.data(), static_cast<int32_t>(keys.size()));
}

void LuauStage::replayStop() {
  mRuntime.setWritesBlocked(false);
  Stg_Replay_Start(REPLAY_OFF, nullptr, 0);
}

Option<String> LuauStage::replayPrograms() const { return danmakufu::stage::programCatalog().replayRecord(); }

Vec<u32> LuauStage::replayRecorded() const {
  Vec<u32> keys(static_cast<usize>(std::max(Stg_Replay_GetFrameCount(), 0)));
  if (!keys.empty()) Stg_Replay_CopyFrames(keys.data(), static_cast<int32_t>(keys.size()));
  return keys;
}

bool LuauStage::continuePlayer(const double lives) {
  const int32_t player = Stg_GetPlayerObjectID();
  return player >= 0 && Stg_Player_Continue(player, lives) != 0;
}

void LuauStage::stageEnded() {
  // StageFramework.End: the framework's own state (the player, the boss scene's counters) is rebuilt by the next framework
  mClosed = false;
}

// ---- the table `stage` ----

namespace {
LuauStage &currentStage(lua_State *L) {
  LuauStage *stage = LuauStage::current();
  if (!stage) luaL_error(L, "no stage is running");
  return *stage;
}

void setString(lua_State *L, const char *key, const String &value) {
  lua_pushlstring(L, value.data(), value.size());
  lua_setfield(L, -2, key);
}

// stage.info(): what the framework needs to know about the stage it builds
int stageInfo(lua_State *L) {
  const LuauStage &stage = currentStage(L);
  const LuauStageParams &params = stage.params();

  lua_createtable(L, 0, 7);
  setString(L, "kind", kindName(params.header.kind));
  setString(L, "scriptPath", stage.scriptPath());
  setString(L, "playerPath", params.playerPath);
  setString(L, "background", params.header.background);
  lua_pushboolean(L, params.header.customHud ? 1 : 0);
  lua_setfield(L, -2, "customHud");
  lua_pushboolean(L, params.packageHud ? 1 : 0);
  lua_setfield(L, -2, "packageHud");
  lua_pushboolean(L, stage.isReplay() ? 1 : 0);
  lua_setfield(L, -2, "isReplay");
  return 1;
}

// stage.applyCarry(): the stage and its player get what was carried over from the stage before, if anything
int stageApplyCarry(lua_State *L) {
  currentStage(L).applyCarry();
  return 0;
}

// stage.close(): the stage ends at once (the old CloseStgScene)
int stageClose(lua_State *L) {
  currentStage(L).requestClose();
  return 0;
}

// stage.sceneDone(): the boss scene has played every step
int stageSceneDone(lua_State *L) {
  currentStage(L).setSceneDone();
  return 0;
}

int stageIsReplay(lua_State *L) {
  lua_pushboolean(L, currentStage(L).isReplay() ? 1 : 0);
  return 1;
}

// stage.configWindowTitle(): the window title the game was set up with (GetConfigWindowTitle)
int stageConfigWindowTitle(lua_State *L) {
  const String &title = DnhConfiguration::instance().windowTitle;
  lua_pushlstring(L, title.data(), title.size());
  return 1;
}

// stage.gameName(): the name the game's saves go under, from the folder of the script that was started
int stageGameName(lua_State *L) {
  const String &name = engine().scriptHost().gameName();
  lua_pushlstring(L, name.data(), name.size());
  return 1;
}

// stage.arguments(): the list of arguments after "--" on the engine's command line. Not for a stage, whose replay would not know them.
int stageArguments(lua_State *L) {
  if (engine().scriptWorld().activeScope() == ResourceScope::Stage) {
    luaL_error(L, "a stage cannot read the command line, as its replay would not know it: read it in the package and carry the value over");
  }
  const Vec<String> &arguments = Application::scriptArguments();
  lua_createtable(L, static_cast<int>(arguments.size()), 0);
  for (usize i = 0; i < arguments.size(); ++i) {
    lua_pushlstring(L, arguments[i].data(), arguments[i].size());
    lua_rawseti(L, -2, static_cast<int>(i) + 1);
  }
  return 1;
}

// stage.encodeImage(name, left, top, right, bottom, useRect, format): texture `name` ("" for the screen) encoded as an image file, as a
// string of bytes, or nil if there is no such texture (Dnh_Image_Encode). @std/draw/texture writes it with fs, under the file rules.
int stageEncodeImage(lua_State *L) {
  const char *name = luaL_checkstring(L, 1);
  const auto arg = [L](const int index) { return static_cast<int32_t>(luaL_checkinteger(L, index)); };
  const int32_t size = Dnh_Image_Encode(name, arg(2), arg(3), arg(4), arg(5), lua_toboolean(L, 6) ? 1 : 0, arg(7));
  if (size <= 0) {
    lua_pushnil(L);
    return 1;
  }
  Vec<uint8_t> bytes(static_cast<usize>(size));
  const int32_t copied = Dnh_Image_CopyEncoded(bytes.data(), size);
  lua_pushlstring(L, reinterpret_cast<const char *>(bytes.data()), static_cast<size_t>(copied));
  return 1;
}

// stage.setReplayCommonData(name, bytes): keeps a common data area in the replay the stage records. True, or false when the stage
// records nothing (or the area is too big, or the replay already holds too many).
int stageSetReplayCommonData(lua_State *L) {
  size_t nameLength = 0;
  size_t length = 0;
  const char *name = luaL_checklstring(L, 1, &nameLength);
  const char *bytes = luaL_checklstring(L, 2, &length);

  StageReplay *replay = currentStage(L).replayData();
  const String key{name, nameLength};
  const bool fits = replay && !replay->playing && length <= static_cast<size_t>(ReplayFile::MAX_BLOB_BYTES) &&
                    (replay->commonData.contains(key) || replay->commonData.size() < static_cast<size_t>(ReplayFile::MAX_AREAS_PER_STAGE));
  if (fits) replay->commonData[key] = String{bytes, length};
  lua_pushboolean(L, fits ? 1 : 0);
  return 1;
}

// stage.getReplayCommonData(name): the bytes of the area the replay kept under that name, or nil
int stageGetReplayCommonData(lua_State *L) {
  size_t nameLength = 0;
  const char *name = luaL_checklstring(L, 1, &nameLength);

  const StageReplay *replay = currentStage(L).replayData();
  const auto found = replay ? replay->commonData.find(String{name, nameLength}) : std::map<String, String>::const_iterator{};
  if (replay && found != replay->commonData.end()) {
    lua_pushlstring(L, found->second.data(), found->second.size());
  } else {
    lua_pushnil(L);
  }
  return 1;
}

int stageSetPaused(lua_State *L) {
  LuauStage &stage = currentStage(L);
  if (stage.hasRunner()) stage.runner().setPaused(lua_toboolean(L, 1) != 0);
  return 0;
}

// stage.setSlow(fps): StartSlow / StopSlow (60 is the normal pace)
int stageSetSlow(lua_State *L) {
  LuauStage &stage = currentStage(L);
  if (stage.hasRunner()) stage.runner().setSlow(static_cast<int32_t>(luaL_checkinteger(L, 1)));
  return 0;
}

// stage.setGameOverDelay(frames): how long the stage goes on after the player has no lives left (0: it ends at once)
int stageSetGameOverDelay(lua_State *L) {
  LuauStage &stage = currentStage(L);
  if (stage.hasRunner()) stage.runner().setGameOverDelay(static_cast<int32_t>(luaL_checkinteger(L, 1)));
  return 0;
}

int stagePaused(lua_State *L) {
  const LuauStage &stage = currentStage(L);
  lua_pushboolean(L, stage.hasRunner() && const_cast<LuauStage &>(stage).runner().paused() ? 1 : 0);
  return 1;
}

// ---- stages a package script runs ----
//
// A package starts a stage (startStage), ticks it from a task of its own once a frame, and asks how it went. The stage is a number the
// package holds; the package's tasks, not the engine, decide when a frame of the stage runs - as with the managed StageRun.

LuauStage &packageStageArg(lua_State *L, const int index) {
  LuauStage *stage = engine().scriptHost().luau().packageStage(static_cast<int32_t>(luaL_checkinteger(L, index)));
  if (!stage) luaL_error(L, "bad argument #%d (no such stage: it ended and was released)", index);
  return *stage;
}

double stateField(lua_State *L, const int index, const char *key) {
  if (lua_rawgetfield(L, index, key) != LUA_TNUMBER) luaL_error(L, "bad argument #%d (%s is not a number)", index, key);
  const double value = lua_tonumber(L, -1);
  lua_pop(L, 1);
  return value;
}

// What a stage goes on from: a table with every field of pushState's (@std/game/stages fills in the missing ones, but for x and y)
StageState checkState(lua_State *L, const int index) {
  luaL_checktype(L, index, LUA_TTABLE);
  StageState state;
  state.score = static_cast<i64>(stateField(L, index, "score"));
  state.graze = static_cast<i64>(stateField(L, index, "graze"));
  state.point = static_cast<i64>(stateField(L, index, "point"));
  state.life = stateField(L, index, "life");
  state.spell = stateField(L, index, "spell");
  state.power = stateField(L, index, "power");
  state.deathbombFrames = static_cast<i32>(stateField(L, index, "deathbombFrames"));
  const auto optional = [&](const char *key) -> Option<double> {
    const bool given = lua_rawgetfield(L, index, key) != LUA_TNIL;
    lua_pop(L, 1);
    if (!given) return {};
    return stateField(L, index, key);
  };
  state.x = optional("x");
  state.y = optional("y");
  return state;
}

void pushState(lua_State *L, const StageState &state) {
  const auto set = [L](const char *key, const double value) {
    lua_pushnumber(L, value);
    lua_setfield(L, -2, key);
  };
  lua_createtable(L, 0, 9);
  set("score", static_cast<double>(state.score));
  set("graze", static_cast<double>(state.graze));
  set("point", static_cast<double>(state.point));
  set("life", state.life);
  set("spell", state.spell);
  set("power", state.power);
  set("deathbombFrames", state.deathbombFrames);
  if (state.x) set("x", *state.x);
  if (state.y) set("y", *state.y);
}

// stage.packageHud(): the `hud` of the table the running script's file returned (the package's, from any task of it), or nil
int stagePackageHud(lua_State *L) {
  const LuauScript *script = engine().scriptHost().luau().scriptOf(LuauRuntime::currentGroup(L));
  if (!script) {
    lua_pushnil(L);
    return 1;
  }
  script->pushTable(L);
  if (lua_istable(L, -1)) lua_getfield(L, -1, "hud");
  return 1;
}

// stage.startStage(scriptPath, playerPath, stageReplay, holdWhenOver, carry, packageHud): a new stage running the script, with the player script (empty =
// the default player), recording into / playing back the stage replay (0 = neither); held when it ends, until closeStage, with
// holdWhenOver; going on from the state `carry` (nil = afresh); without a HUD of its own with packageHud. Returns its number and whether
// it draws its interface itself (--@customHud), or nil and why.
int stageStartStage(lua_State *L) {
  const String path{luaL_checkstring(L, 1)};
  const String player = lua_isnoneornil(L, 2) ? String{} : String{luaL_checkstring(L, 2)};
  const int replayId = static_cast<int>(luaL_optinteger(L, 3, 0));
  const bool holdWhenOver = lua_toboolean(L, 4) != 0;

  const path_t file = path_t{path}.is_absolute() ? path_t{path} : Path::getExecutableDirectory() / path;
  const Option<ScriptHeader> header = readLuauScriptHeader(file);
  if (!header) {
    lua_pushnil(L);
    lua_pushstring(L, "the script has no \"--@kind\" header");
    return 2;
  }

  LuauStageParams params;
  params.scriptPath = file.generic_string();
  params.playerPath = player;
  params.header = *header;
  params.recordLastRun = false;
  params.resetStageOnFinish = true; // the stage's objects, shots and player go away with it
  params.holdWhenOver = holdWhenOver;
  if (!lua_isnoneornil(L, 5)) params.carry = checkState(L, 5);
  params.packageHud = lua_toboolean(L, 6) != 0;
  if (replayId != 0) {
    params.externalReplay = findStageReplay(replayId);
    if (!params.externalReplay) luaL_error(L, "bad argument #3 (no such stage replay)");
  }

  const int32_t id = engine().scriptHost().luau().startPackageStage(MOVE(params), LuauRuntime::currentGroup(L));
  if (id == 0) {
    lua_pushnil(L);
    lua_pushstring(L, "the stage could not be started");
    return 2;
  }
  lua_pushinteger(L, id);
  lua_pushboolean(L, header->customHud ? 1 : 0);
  return 2;
}

// stage.tickStage(stage): one frame of it
int stageTickStage(lua_State *L) {
  packageStageArg(L, 1).tick();
  return 0;
}

int stageStageFinished(lua_State *L) {
  lua_pushboolean(L, packageStageArg(L, 1).isFinished() ? 1 : 0);
  return 1;
}

// stage.stageResult(stage): 0 still going, 1 cleared, 2 the player went down, 3 broken off (Enums.StageResult)
int stageStageResult(lua_State *L) {
  lua_pushinteger(L, static_cast<int>(packageStageArg(L, 1).runner().result()));
  return 1;
}

// stage.stageEndState(stage): what it ended with, as startStage's `carry` takes it, or nil while it goes
int stageStageEndState(lua_State *L) {
  if (const Option<StageState> &state = packageStageArg(L, 1).runner().endState()) {
    pushState(L, *state);
  } else {
    lua_pushnil(L);
  }
  return 1;
}

// Ending a stage tears it down, which cannot be done under the engine's feet
void refuseWhileDeciding(lua_State *L) {
  if (LuauStage::isDeciding()) {
    luaL_error(L, "a stage cannot be ended from a playerHitting, playerMissing or playerBombing listener; do it in a task, after a wait");
  }
}

// stage.terminateStage(stage): ends it right now (the old TerminateStageScene)
int stageTerminateStage(lua_State *L) {
  refuseWhileDeciding(L);
  packageStageArg(L, 1).runner().terminate();
  return 0;
}

// stage.pauseStage(stage, paused): while paused nothing of the stage advances; a recorded stage cannot be paused
int stagePauseStage(lua_State *L) {
  packageStageArg(L, 1).runner().setPaused(lua_toboolean(L, 2) != 0);
  return 0;
}

int stageStagePaused(lua_State *L) {
  lua_pushboolean(L, packageStageArg(L, 1).runner().paused() ? 1 : 0);
  return 1;
}

int stageStageIsReplay(lua_State *L) {
  lua_pushboolean(L, packageStageArg(L, 1).isReplay() ? 1 : 0);
  return 1;
}

// stage.stageHeld(stage): true while it has ended and is held (started with holdWhenOver), until closeStage or a continue
int stageStageHeld(lua_State *L) {
  lua_pushboolean(L, packageStageArg(L, 1).runner().isHeld() ? 1 : 0);
  return 1;
}

// stage.closeStage(stage): tears a held stage down (its scripts, the framework, its objects)
int stageCloseStage(lua_State *L) {
  packageStageArg(L, 1).runner().close();
  return 0;
}

// stage.continueStage(stage, lives): a held stage whose player went out goes on, the player back with `lives`. False when it cannot
// (not held, not a player-out end, or a replay played back); a replay being recorded is marked continued and can no longer be saved.
int stageContinueStage(lua_State *L) {
  LuauStage &stage = packageStageArg(L, 1);
  lua_pushboolean(L, stage.runner().continueStage(luaL_checknumber(L, 2)) ? 1 : 0);
  return 1;
}

// stage.stageContinues(stage): how many times it was continued
int stageStageContinues(lua_State *L) {
  lua_pushinteger(L, packageStageArg(L, 1).runner().continues());
  return 1;
}

// stage.stagePlayerName(stage): the player script's #ReplayName
int stageStagePlayerName(lua_State *L) {
  const String &name = packageStageArg(L, 1).playerName();
  lua_pushlstring(L, name.data(), name.size());
  return 1;
}

// stage.releaseStage(stage): stops it if it still goes, takes its scripts down, forgets it
int stageReleaseStage(lua_State *L) {
  refuseWhileDeciding(L);
  engine().scriptHost().luau().releasePackageStage(static_cast<int32_t>(luaL_checkinteger(L, 1)));
  return 0;
}

const NativeEntry STAGE_NATIVES[] = {
  {"info", stageInfo},
  {"applyCarry", stageApplyCarry},
  {"close", stageClose},
  {"sceneDone", stageSceneDone},
  {"isReplay", stageIsReplay},
  {"configWindowTitle", stageConfigWindowTitle},
  {"gameName", stageGameName},
  {"arguments", stageArguments},
  {"encodeImage", stageEncodeImage},
  {"setReplayCommonData", stageSetReplayCommonData},
  {"getReplayCommonData", stageGetReplayCommonData},
  {"setPaused", stageSetPaused},
  {"setSlow", stageSetSlow},
  {"setGameOverDelay", stageSetGameOverDelay},
  {"paused", stagePaused},
  {"packageHud", stagePackageHud},
  {"startStage", stageStartStage},
  {"tickStage", stageTickStage},
  {"stageFinished", stageStageFinished},
  {"stageResult", stageStageResult},
  {"stageEndState", stageStageEndState},
  {"terminateStage", stageTerminateStage},
  {"pauseStage", stagePauseStage},
  {"stagePaused", stageStagePaused},
  {"stageIsReplay", stageStageIsReplay},
  {"stagePlayerName", stageStagePlayerName},
  {"stageHeld", stageStageHeld},
  {"closeStage", stageCloseStage},
  {"continueStage", stageContinueStage},
  {"stageContinues", stageStageContinues},
  {"releaseStage", stageReleaseStage},
};
} // namespace

Span<const NativeEntry> danmakufu::stageNatives() { return STAGE_NATIVES; }
