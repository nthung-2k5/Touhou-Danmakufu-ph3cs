// The parts of the bundled Luau library that wrap the engine's C ABI (sound objects, items, textures, trajectories, stage counters),
// run against a fake `native` table that records every call as "Name(arg, arg)". What is checked is what the wrappers promise: which
// native is called, with which arguments in which order and in which units, and what they make of the answers.
#include <doctest/doctest.h>

#include <lua.h>

#include "Objects/DxObject.hpp"
#include "ScriptLuau/LuauRuntime.hpp"
#include "TestSupport.hpp"

#include <format>

using namespace danmakufu;

namespace {
using Lines = Vec<String>;

Lines gCalls;
HashMap<String, double> gAnswers; // what a native returns (0 unless set)
HashMap<String, Vec<double>> gLists; // natives that answer with a table instead
HashMap<String, Vec<double>> gMulti; // natives that answer with several values

int record(lua_State *L, const char *name) {
  String line = String{name} + "(";
  const int count = lua_gettop(L);
  for (int i = 1; i <= count; ++i) {
    if (i > 1) line += ", ";
    switch (lua_type(L, i)) {
    case LUA_TNUMBER:
      line += std::format("{}", lua_tonumber(L, i));
      break;
    case LUA_TSTRING:
      line += lua_tostring(L, i);
      break;
    case LUA_TBOOLEAN:
      line += lua_toboolean(L, i) ? "true" : "false";
      break;
    default:
      line += "?";
    }
  }
  gCalls.push_back(line + ")");
  if (const auto multi = gMulti.find(name); multi != gMulti.end()) {
    for (const double value : multi->second) lua_pushnumber(L, value);
    return static_cast<int>(multi->second.size());
  }
  if (const auto list = gLists.find(name); list != gLists.end()) {
    lua_createtable(L, static_cast<int>(list->second.size()), 0);
    for (size_t i = 0; i < list->second.size(); ++i) {
      lua_pushnumber(L, list->second[i]);
      lua_rawseti(L, -2, static_cast<int>(i) + 1);
    }
    return 1;
  }
  const auto answer = gAnswers.find(name);
  lua_pushnumber(L, answer != gAnswers.end() ? answer->second : 0.0);
  return 1;
}

#define MOCKED_NATIVES(X)                                                                                                  \
  X(Dnh_Sound_Create) X(Dnh_Sound_Delete) X(Dnh_Sound_Play) X(Dnh_Sound_Pause) X(Dnh_Sound_Stop) X(Dnh_Sound_IsPlaying)  \
  X(Dnh_Sound_IsPaused) X(Dnh_Sound_SetVolume) X(Dnh_Sound_GetVolume) X(Dnh_Sound_SetPan) X(Dnh_Sound_GetPan)           \
  X(Dnh_Sound_SetPitch) X(Dnh_Sound_GetPitch) X(Dnh_Sound_SetLoop) X(Dnh_Sound_GetLoop) X(Dnh_Sound_SetLoopTimeSeconds) \
  X(Dnh_Sound_SetLoopTimeSamples) X(Dnh_Sound_SeekSeconds) X(Dnh_Sound_SeekSamples) X(Dnh_Sound_SetDivision)            \
  X(Dnh_Sound_GetDivision) X(Dnh_Sound_Fade) X(Dnh_Sound_GetPositionSeconds) X(Dnh_Sound_GetPositionSamples)            \
  X(Dnh_Sound_GetInfo) X(Dnh_Sound_GetLengthSamples) X(Dnh_Sound_GetLengthSeconds) X(Dnh_Sound_SetDivisionVolume)       \
  X(Dnh_Sound_GetDivisionVolume) X(Stg_LoadItemData) X(Stg_CreateItemA1) X(Stg_CreateItemU1) X(Stg_CreateItemU2)        \
  X(Stg_CreateItemScore) X(Stg_Item_MoveToPlayer) X(Stg_Item_SetRenderScoreEnable) X(Stg_Object_SetX)                   \
  X(Dnh_Texture_Preload) X(Dnh_Texture_PreloadAsync) X(Dnh_Texture_PreloadState) X(Dnh_Sound_PreloadAsync) X(Dnh_Sound_PreloadState) X(Dnh_Texture_PreloadPending) X(Dnh_Texture_Unload)                \
  X(Dnh_Trajectory3D_Create) X(Dnh_Trajectory3D_SetInitialLine) X(Dnh_Trajectory3D_SetAlphaVariation)                   \
  X(Dnh_Trajectory3D_SetComplementCount) X(Stg_GetCurrentFps) X(Stg_Rand) X(Stg_RandInt) \
 X(Stg_Shot_SetDelay) X(Stg_Shot_GetDelay) X(Stg_Shot_SetGraphic) X(Stg_Shot_SetOwnerType) X(Stg_Shot_FadeDelete)      \
  X(Stg_Shot_ToItem) X(Stg_Shot_SetFrameDeleteType) X(Stg_Shot_SetSpellFactor) X(Stg_Shot_SetItemChange)                \
  X(Stg_Shot_SetPositionRounding) X(Stg_Shot_SetAngleRounding) X(Stg_Shot_SetPenetrateShotEnable)                       \
  X(Stg_Shot_SetFixedAngle) X(Stg_Shot_SetSpinAngularVelocity) X(Stg_Shot_SetHitboxScale) X(Stg_Shot_SetGrazeInvalidFrame) \
  X(Stg_Shot_SetGrazeFrame) X(Stg_Shot_IsValidGraze) X(Stg_Shot_SetEnemyIntersectionInvalidFrame)                       \
  X(Stg_Shot_SetDelayMotionEnable) X(Stg_Shot_SetDelayAngularVelocity) X(Stg_Shot_SetDelayGraphic)                      \
  X(Stg_Shot_SetDelayBlend) X(Stg_Shot_SetDelayScale) X(Stg_Shot_SetDelayAlpha) X(Stg_Shot_SetDelayMode)                \
  X(Stg_Shot_SetDelayColor) X(Stg_Shot_SetDelayColoring) X(Stg_Shot_SetDelayScaling) X(Stg_Shot_IsSpellResist)          \
  X(Stg_Shot_GetIntersectionEnable) X(Stg_Shot_GetPenetration) X(Stg_Shot_GetDamage) X(Stg_GetAllShotId)                \
  X(Stg_Player_SetForbidShot) X(Stg_Player_SetForbidSpell) X(Stg_Player_IsPermitShot) X(Stg_Player_IsPermitSpell)       \
  X(Stg_Player_IsWaitLastSpell) X(Stg_Player_IsSpellActive) X(Stg_Player_SetItemScope) X(Stg_Player_SetInvincibleGraze) \
  X(Stg_Player_SetEraseShotOnHit) X(Stg_Player_SetStateEndEnable) X(Stg_Player_SetShootdownEventEnable)                 \
  X(Stg_Player_SetRebirthPosition) X(Stg_Player_Kill) X(Stg_Player_SetDownStateFrame) X(Stg_Player_GetItemCollectY)     \
  X(Stg_Player_GetSpeed) X(Stg_Player_GetClip) X(Stg_Player_SetItemCollectY) X(Stg_CollectItemsAll)                     \
  X(Stg_CollectItemsInCircle) X(Stg_CancelCollectItems) X(Stg_SetItemAutoDeleteClip) X(Stg_SetEnemyAutoDeleteClip)      \
  X(Stg_GetAllEnemyId) X(Stg_GetAllItemId) X(Stg_GetItemIdInCircle) X(Stg_Enemy_SetDeleteFrame)                         \
  X(Stg_Enemy_SetMaximumDamage) X(Stg_Enemy_AddLifeEx) X(Stg_Enemy_SetDamageRateByShotData)                             \
  X(Stg_Enemy_SetIntersectionPositionFetching) X(Dnh_Graphics_GetRenderWidth) X(Dnh_Graphics_GetRenderHeight)           \
  X(Dnh_Graphics_GetWindowWidth) X(Dnh_Graphics_GetWindowHeight) X(Dnh_Graphics_IsFullscreen)                           \
  X(Dnh_Graphics_IsWindowFocused) X(Dnh_System_GetTimeMilliseconds) X(Dnh_System_GetTimeNanoseconds)                    \
  X(Stg_GetCurrentRenderFps) X(Stg_IsFastMode) X(Stg_GetStageFrame) X(Stg_GetPlayerObjectID) \
  X(Stg_Move_SetAcceleration) X(Stg_Move_SetMaxSpeed) X(Stg_Move_SetAngularVelocity) X(Stg_Move_SetAngularAcceleration)       \
  X(Stg_Move_SetAngularMaxVelocity) X(Stg_Move_SetSpeedX) X(Stg_Move_SetSpeedY) X(Stg_Move_SetSpeedXY) X(Stg_Move_GetSpeedX)  \
  X(Stg_Move_GetSpeedY) X(Stg_Move_SetDestAtSpeed) X(Stg_Move_SetDestAtWeight) X(Stg_Move_SetMotion)                       \
                                \
  X(Stg_Move_SetProcessMovement)       \
  X(Stg_Move_GetProcessMovement) X(Stg_CrLaser_GetNodeCount) X(Stg_CrLaser_GetNode)                       \
  X(Stg_CrLaser_SetNode) X(Stg_CrLaser_SetNodePosition) X(Stg_CrLaser_SetNodeAngle) X(Stg_CrLaser_SetNodeWidthFactor)         \
  X(Stg_CrLaser_SetNodeColor) X(Stg_CrLaser_AddNode) X(Stg_CrLaser_SetTipDecrement) X(Stg_CrLaser_SetTipCapping)            \
  X(Stg_Col_IsIntersected) X(Stg_Col_GetIntersectedCount) X(Stg_Col_GetIntersectedEnemies) X(Stg_Col_GetIntersectedShots)   \
  X(Stg_Col_AreIntersecting) X(Dnh_Camera_SetYaw) X(Dnh_Camera_SetPitch) X(Dnh_Camera_SetRoll) X(Dnh_Camera_SetMode) \
  X(Dnh_Camera_SetLookAt) X(Dnh_Camera_SetPerspectiveClip) X(Dnh_Camera_GetPosition) X(Dnh_Camera_GetAngles) \
  X(Dnh_Camera_GetMatrix) X(Dnh_Camera_Set) X(Dnh_Camera2D_Set) X(Dnh_Camera2D_Get) X(Dnh_Camera2D_Reset) X(Dnh_Camera2D_GetMatrix) \
  X(Dnh_Object_SetRenderLayer) X(Dnh_Object_SetDrawOrder) X(Dnh_Object_GetDrawOrder) X(Dnh_Object_BringToFront) \
  X(Dnh_Object_SendToBack) X(Dnh_Object_BringInFrontOf) X(Dnh_Object_SendBehind) \
  X(Dnh_Object_SetTextureFilter) X(Dnh_Object_GetType) X(Dnh_Object_GetExistFrame) \
  X(Dnh_Primitive_GetVertex) X(Dnh_Primitive_SetVertexColor) X(Dnh_SpriteList2D_SetAutoClearVertexCount)                    \
  X(Dnh_Text_SetTransCenter) X(Dnh_Text_SetAutoTransCenter) X(Dnh_Text_GetLineCount) X(Dnh_Text_GetLineLength)              \
  X(Dnh_Sprite3D_Create) X(Dnh_Primitive3D_Create) X(Dnh_Mesh_Create) X(Dnh_ParticleList3D_Create) X(Dnh_ParticleList2D_Create) \
  X(Dnh_Sprite2D_SetSourceRect) X(Dnh_Sprite2D_SetDestCenter) X(Dnh_Sprite3D_SetSourceRect) X(Dnh_Sprite3D_SetDestRect)          \
  X(Dnh_ParticleList_SetSourceRect) X(Dnh_ParticleList_SetDestRect)                                                          \
  X(Dnh_Sprite2D_Create) X(Dnh_Primitive2D_Create) X(Dnh_SpriteList2D_Create) X(Dnh_Text_Create) X(Dnh_Text_SetText)          \
  X(Dnh_Text_SetFontBold) X(Stg_Object_GetType) X(Stg_Object_GetExistFrame) X(Dnh_Trajectory3D_GetPointCount) \
  X(Dnh_Input_GetKeyState) X(Dnh_Input_GetMouseState) X(Dnh_Input_GetMouseX) X(Dnh_Input_GetMouseY) X(Dnh_Input_GetMouseMoveZ)  \
  X(Dnh_Input_SetVirtualKeyState) X(Dnh_Input_GetVirtualKeyMapping) X(Dnh_Input_AddVirtualKey)                                \
  X(Dnh_Input_AddReplayTargetVirtualKey) X(Dnh_Input_SetSkipModeKey) X(Stg_Input_GetVirtualKeyState)                          \
  X(Dnh_Graphics_GetMonitorSize) X(Dnh_Window_SetTitle) X(Dnh_System_SetUnfocusedProcessing)                              X(Stg_Shot_SetIntersectionRect) X(Stg_Shot_SetIntersectionCapsule) X(Stg_Enemy_AddColliderRect)                        X(Stg_Enemy_AddColliderCapsule) X(Stg_Enemy_ClearColliders)        X(Stg_Spell_Create)                   X(Stg_Spell_SetIntersectionRect) X(Stg_Spell_SetIntersectionCapsule) X(Stg_Spell_SetEraseShot) X(Stg_Spell_SetDamage)

#define DEFINE_MOCK(name) int mock_##name(lua_State *L) { return record(L, #name); }
MOCKED_NATIVES(DEFINE_MOCK)
#undef DEFINE_MOCK

#define LIST_MOCK(name) {#name, mock_##name},
const NativeEntry NATIVE_ENTRIES[] = {MOCKED_NATIVES(LIST_MOCK)};
#undef LIST_MOCK

const NativeLibrary LIBRARIES[] = {{"native", NATIVE_ENTRIES}};

String join(const Lines &lines) {
  String all;
  for (const String &line : lines) all += line + "\n";
  return all;
}

// Runs `body` as the initialize of a script with the library and the fake natives; returns what the script printed, and leaves the
// native calls in gCalls.
Lines run(const Str body) {
  gCalls.clear();
  TempDir dir;
  LuauRuntime runtime{dir.path(), FileAccessLevel::SANDBOX, {path_t{DNH_TEST_STDLIB_DIR}}, LIBRARIES};
  Lines log;
  runtime.setPrintHandler([&](bool, const String &text) { log.push_back(text); });
  const String source = "return { initialize = function()\n" + String{body} + "\nend }";
  REQUIRE_MESSAGE(runtime.loadSource("t.lua", source) != nullptr, "the script did not run: " << join(log));
  return log;
}
} // namespace

TEST_CASE("sound objects: every setter reaches its native, in the engine's units") {
  gAnswers = {{"Dnh_Sound_Create", 7}};
  run(R"lua(
    local Sound = require("@std/sound")
    local s = Sound.create("a.ogg")
    s:play()
    s.volume = 0.5
    s.pan = -1
    s.pitch = 2
    s.loop = true
    s.division = Sound.Division.Voice
    s:setLoopTime(1.5, 0)
    s:setLoopSamples(100, 0)
    s:seek(2)
    s:seekSamples(44100)
    s:fade(-0.5)
    s:pause()
    s:stop(250)
    s:stop()
    s:delete()
    Sound.create("b.ogg", Sound.Division.Bgm)
    Sound.setDivisionVolume(Sound.Division.Se, 0.8)
  )lua");
  CHECK(gCalls == Lines{
                      "Dnh_Sound_Create(a.ogg, 1)", "Dnh_Sound_Play(7)", "Dnh_Sound_SetVolume(7, 0.5)", "Dnh_Sound_SetPan(7, -1)",
                      "Dnh_Sound_SetPitch(7, 2)", "Dnh_Sound_SetLoop(7, 1)", "Dnh_Sound_SetDivision(7, 2)",
                      "Dnh_Sound_SetLoopTimeSeconds(7, 1.5, 0)", "Dnh_Sound_SetLoopTimeSamples(7, 100, 0)",
                      "Dnh_Sound_SeekSeconds(7, 2)", "Dnh_Sound_SeekSamples(7, 44100)", "Dnh_Sound_Fade(7, -0.5)",
                      "Dnh_Sound_Pause(7)", "Dnh_Sound_Stop(7, 250)", "Dnh_Sound_Stop(7, 0)", "Dnh_Sound_Delete(7)",
                      "Dnh_Sound_Create(b.ogg, 0)", "Dnh_Sound_SetDivisionVolume(1, 0.8)"});
}

TEST_CASE("sound objects: what they read, and a file that does not load") {
  gAnswers = {{"Dnh_Sound_Create", 3},  {"Dnh_Sound_IsPlaying", 1}, {"Dnh_Sound_IsPaused", 0}, {"Dnh_Sound_GetVolume", 0.25},
              {"Dnh_Sound_GetLoop", 1}, {"Dnh_Sound_GetLengthSeconds", 93.5}, {"Dnh_Sound_GetInfo", 44100}};
  Lines log = run(R"lua(
    local Sound = require("@std/sound")
    local s = Sound.create("a.ogg")
    print(s.isPlaying, s.isPaused, s.volume, s.loop, s.length, s.sampleRate)
    s:setFrequency(22050)
  )lua");
  CHECK_MESSAGE(log == Lines{"true\tfalse\t0.25\ttrue\t93.5\t44100"}, join(log));
  REQUIRE(gCalls.size() >= 2);
  CHECK(gCalls[gCalls.size() - 2] == "Dnh_Sound_GetInfo(3, 2)");
  CHECK(gCalls.back() == "Dnh_Sound_SetPitch(3, 0.5)"); // 22050 Hz on a 44100 Hz recording: half speed

  gAnswers = {{"Dnh_Sound_Create", -1}};
  log = run(R"lua(print(require("@std/sound").create("missing.ogg") == nil))lua");
  CHECK(log == Lines{"true"});
}

TEST_CASE("items: creating, steering and the cap") {
  gAnswers = {{"Stg_CreateItemA1", 12}, {"Stg_CreateItemU1", 13}, {"Stg_CreateItemU2", 14}, {"Stg_CreateItemScore", 15},
              {"Stg_LoadItemData", 1}};
  run(R"lua(
    local Item = require("@std/item")
    local Enums = require("@std/enums")
    print(Item.loadData("items.txt"))
    local power = Item.create(Enums.ItemType.Power, 100, 50, 10)
    Item.create(Item.Type.OneUp, 1, 2)
    Item.createUser(3, 10, 20, 500)
    Item.createUser(3, 10, 20, 500, 30, 40)
    Item.createScoreText(1000, 5, 6)
    power:moveToPlayer()
    power.renderScore = false
    power.x = 5
  )lua");
  CHECK(gCalls == Lines{"Stg_LoadItemData(items.txt)", "Stg_CreateItemA1(-65532, 100, 50, 10)", "Stg_CreateItemA1(-65536, 1, 2, 0)",
                        "Stg_CreateItemU1(3, 10, 20, 500)", "Stg_CreateItemU2(3, 10, 20, 30, 40, 500)",
                        "Stg_CreateItemScore(1000, 5, 6)", "Stg_Item_MoveToPlayer(12)", "Stg_Item_SetRenderScoreEnable(12, 0)",
                        "Stg_Object_SetX(12, 5)"});

  gAnswers = {{"Stg_CreateItemA1", -1}, {"Stg_CreateItemU1", -1}, {"Stg_CreateItemScore", -1}, {"Stg_LoadItemData", 0}};
  const Lines log = run(R"lua(
    local Item = require("@std/item")
    print(Item.create(0, 0, 0) == nil, Item.createUser(1, 0, 0) == nil, Item.createScoreText(1, 0, 0) == nil, Item.loadData("x"))
  )lua");
  CHECK_MESSAGE(log == Lines{"true\ttrue\ttrue\tfalse"}, join(log));
}

TEST_CASE("textures: kept ready and let go") {
  gAnswers = {{"Dnh_Texture_Preload", 1}, {"Dnh_Texture_PreloadPending", 3}};
  const Lines log = run(R"lua(
    local Texture = require("@std/texture")
    print(Texture.load("a.png"), Texture.loadAsync("b.png").path, Texture.pending())
    Texture.unload("a.png")
  )lua");
  CHECK_MESSAGE(log == Lines{"true\tb.png\t3"}, join(log));
  CHECK(gCalls == Lines{"Dnh_Texture_Preload(a.png)", "Dnh_Texture_PreloadAsync(b.png)", "Dnh_Texture_PreloadPending()",
                        "Dnh_Texture_Unload(a.png)"});
}

TEST_CASE("background loads: done and succeeded follow the engine's state, and the outcome stays") {
  const String script = R"lua(
    local AssetLoad = require("@std/assetload")
    local Flow = require("@std/flow")
    local state = { 1, 1, 2, 0 }    -- PreloadState: loading, loading, ready, then let go of
    local asked = 0
    local load = AssetLoad.new("b.png", function() asked += 1 return state[asked] end)
    print(load:isDone(), load:succeeded(), load:isDone(), load:succeeded(), asked)
    local texture = require("@std/texture").loadAsync("c.png")
    print(texture:isDone(), texture:succeeded(), Flow.await(texture))
    local sound = require("@std/sound").preloadAsync("d.wav")
    print(sound.path, sound:isDone(), sound:succeeded(), Flow.await(sound))
  )lua";
  gAnswers = {{"Dnh_Texture_PreloadState", 3}, {"Dnh_Sound_PreloadState", 2}}; // the picture failed, the sound is ready
  const Lines log = run(script.c_str());
  CHECK_MESSAGE((log == Lines{"false\tfalse\ttrue\ttrue\t3", "true\tfalse\tfalse", "d.wav\ttrue\ttrue\ttrue"}), join(log));
}

TEST_CASE("trajectories: the ribbon's settings reach the engine") {
  gAnswers = {{"Dnh_Trajectory3D_Create", 5}};
  run(R"lua(
    local Objects = require("@std/objects")
    local Types = require("@std/types")
    local trail = Objects.Trajectory3D.new()
    trail:setInitialLine(Types.vec3(1, 2, 3), { x = 4, y = 5 })
    trail.alphaVariation = 1
    trail.complementCount = 4
    print(trail.pointCount)
  )lua");
  CHECK(gCalls == Lines{"Dnh_Trajectory3D_Create()", "Dnh_Trajectory3D_SetInitialLine(5, 1, 2, 3, 4, 5, 0)",
                        "Dnh_Trajectory3D_SetAlphaVariation(5, 1)", "Dnh_Trajectory3D_SetComplementCount(5, 4)",
                        "Dnh_Trajectory3D_GetPointCount(5)"});
}

TEST_CASE("render objects: an untouched 3D object reads the depth flags the engine made it with; 2D objects have none") {
  gAnswers = {};
  const Lines log = run(R"lua(
    local Objects = require("@std/objects")
    for _, class in { "Sprite3D", "Primitive3D", "Mesh", "ParticleList3D", "Trajectory3D" } do
      local object = Objects[class].new()
      print(class, object.zWrite, object.zTest)
    end
    for _, class in { "Sprite2D", "Primitive2D", "SpriteList2D", "ParticleList2D", "Text" } do
      local object = Objects[class].new()
      print(class, object.zWrite, object.zTest, object.cullingMode)
    end
  )lua");
  const auto line = [](const Str name, DxScriptRenderObject &&made) {
    return std::format("{}\t{}\t{}", name, made.GetZWrite(), made.GetZTest());
  };
  const Lines engine{
    line("Sprite3D", DxScriptSpriteObject3D{}), line("Primitive3D", DxScriptPrimitiveObject3D{}),
    line("Mesh", DxScriptMeshObject{}), line("ParticleList3D", DxScriptParticleListObject3D{}),
    line("Trajectory3D", DxScriptTrajectoryObject3D{}), "Sprite2D\tnil\tnil\tnil", "Primitive2D\tnil\tnil\tnil",
    "SpriteList2D\tnil\tnil\tnil", "ParticleList2D\tnil\tnil\tnil", "Text\tnil\tnil\tnil"};
  CHECK_MESSAGE(log == engine, join(log));
}

TEST_CASE("quads: setSourceDestRect centres the destination; 2D sprites centre with the engine's own call") {
  gAnswers = {{"Dnh_Sprite3D_Create", 6}, {"Dnh_Sprite2D_Create", 7}, {"Dnh_ParticleList2D_Create", 8}};
  run(R"lua(
    local Objects = require("@std/objects")
    local Types = require("@std/types")
    Objects.Sprite3D.new():setSourceDestRect(Types.rect(10, 20, 30, 40))
    Objects.Sprite2D.new():setSourceDestRect(Types.rect(1, 2, 3, 4))
    local particles = Objects.ParticleList2D.new()
    particles.sourceRect = Types.rect(0, 0, 8, 6)
    particles:setDestCenter()
  )lua");
  const Lines expected{"Dnh_Sprite3D_Create()", "Dnh_Sprite3D_SetSourceRect(6, 10, 20, 30, 40)",
                       "Dnh_Sprite3D_SetDestRect(6, -15, -20, 30, 40)", "Dnh_Sprite2D_Create()",
                       "Dnh_Sprite2D_SetSourceRect(7, 1, 2, 3, 4)", "Dnh_Sprite2D_SetDestCenter(7)",
                       "Dnh_ParticleList2D_Create()", "Dnh_ParticleList_SetSourceRect(8, 0, 0, 0, 8, 6)",
                       "Dnh_ParticleList_SetDestRect(8, 0, -4, -3, 8, 6)"};
  CHECK_MESSAGE(gCalls == expected, join(gCalls));
}

TEST_CASE("render objects: the draw order, and moving to the front and the back") {
  gAnswers = {{"Dnh_Sprite2D_Create", 3}, {"Dnh_Text_Create", 4}, {"Dnh_Object_GetDrawOrder", 2.5}, {"Dnh_Object_BringInFrontOf", 1}};
  const Lines log = run(R"lua(
    local Objects = require("@std/objects")
    local panel = Objects.Sprite2D.new { drawLayer = "hud" }
    local label = Objects.Text.new()
    label.drawOrder = 1.5
    print(label.drawOrder)
    label:bringToFront()
    label:sendToBack()
    label:sendBehind(panel) -- (answers 0 here: the engine did not move it)
    print(label.drawLayer)
    label:bringInFrontOf(panel)
    print(label.drawLayer)

    local enemy = require("@std/shot").fromHandle(3)
    print((pcall(label.bringInFrontOf, label, enemy)), (pcall(label.sendBehind, label, nil)))
    print(select(2, pcall(label.bringInFrontOf, label, enemy)))
  )lua");
  REQUIRE_MESSAGE(log.size() == 5, join(log));
  CHECK(log[0] == "2.5");
  CHECK(log[1] == "nil");
  CHECK(log[2] == "hud");
  CHECK(log[3] == "false\tfalse");
  CHECK_MESSAGE(log[4].contains("bringInFrontOf needs another render object"), log[4]);
  const Lines expected{"Dnh_Sprite2D_Create()", "Dnh_Object_SetRenderLayer(3, 1, 70)", "Dnh_Text_Create()",
                       "Dnh_Object_SetDrawOrder(4, 1.5)", "Dnh_Object_GetDrawOrder(4)", "Dnh_Object_BringToFront(4)",
                       "Dnh_Object_SendToBack(4)", "Dnh_Object_SendBehind(4, 3)", "Dnh_Object_BringInFrontOf(4, 3)"};
  CHECK_MESSAGE(gCalls == expected, join(gCalls));
}

TEST_CASE("stage: the frame rate, and the count of numbers drawn from the stage's generator") {
  gAnswers = {{"Stg_GetCurrentFps", 58}};
  const Lines log = run(R"lua(
    local Stage = require("@std/stage")
    print(Stage.currentFps())
    Stage.rand(0, 1)
    Stage.rand(2, 3)
    Stage.randInt(1, 6)
    print(Stage.randCount())
    Stage.resetRandCount()
    print(Stage.randCount())
    Stage.rand(0, 1)
    print(Stage.randCount())
  )lua");
  const Lines expected{"58", "3", "0", "1"};
  CHECK_MESSAGE(log == expected, join(log));
  CHECK(gCalls == Lines{"Stg_GetCurrentFps()", "Stg_Rand(0, 1)", "Stg_Rand(2, 3)", "Stg_RandInt(1, 6)", "Stg_Rand(0, 1)"});
}

TEST_CASE("shots: every setter reaches its native") {
  gAnswers = {{"Stg_Shot_GetDelay", 12}, {"Stg_Shot_IsValidGraze", 1}, {"Stg_Shot_IsSpellResist", 1}, {"Stg_Shot_GetIntersectionEnable", 0},
              {"Stg_Shot_GetPenetration", 3}, {"Stg_Shot_GetDamage", 2.5}};
  const Lines log = run(R"lua(
    local Shot = require("@std/shot")
    local s = Shot.fromHandle(9)
    s.delay = 20
    s.graphic = 5
    s.owner = 0
    s:fadeDelete()
    s:toItem()
    s.deleteEffect = 2
    s.spellFactor = true
    s.itemChange = false
    s.positionRounding = true
    s.angleRounding = 45
    s.penetrateShots = true
    s.fixedAngle = true
    s.spin = 3
    s:setHitScale(2)
    s:setHitScale(2, 3)
    s.grazeInvalidFrame = 10
    s.grazeFrame = 4
    s.enemyHitInterval = 6
    s.delayMotion = true
    s.delaySpin = 1.5
    s.delayGraphic = 7
    s.delayBlend = 2
    s:setDelayScale(1, 2, 3)
    s:setDelayAlpha(0.5, 1, 15)
    s:setDelayMode(1, 3, 4)
    s:setDelayMode(0)
    s:setDelayColor(0xFF112233)
    s.delayColoring = true
    s.delayScaling = false
    print(s.delay, s.isGrazeValid, s.spellResist, s.intersectionEnable, s.penetration, s.damage)
  )lua");
  CHECK_MESSAGE(log == Lines{"12\ttrue\ttrue\tfalse\t3\t2.5"}, join(log));
  const Lines expected{
      "Stg_Shot_SetDelay(9, 20)", "Stg_Shot_SetGraphic(9, 5)", "Stg_Shot_SetOwnerType(9, 0)", "Stg_Shot_FadeDelete(9)",
      "Stg_Shot_ToItem(9)", "Stg_Shot_SetFrameDeleteType(9, 2)", "Stg_Shot_SetSpellFactor(9, 1)", "Stg_Shot_SetItemChange(9, 0)",
      "Stg_Shot_SetPositionRounding(9, 1)", "Stg_Shot_SetAngleRounding(9, 45)", "Stg_Shot_SetPenetrateShotEnable(9, 1)",
      "Stg_Shot_SetFixedAngle(9, 1)", "Stg_Shot_SetSpinAngularVelocity(9, 3)", "Stg_Shot_SetHitboxScale(9, 2, 2)",
      "Stg_Shot_SetHitboxScale(9, 2, 3)", "Stg_Shot_SetGrazeInvalidFrame(9, 10)", "Stg_Shot_SetGrazeFrame(9, 4)",
      "Stg_Shot_SetEnemyIntersectionInvalidFrame(9, 6)", "Stg_Shot_SetDelayMotionEnable(9, 1)",
      "Stg_Shot_SetDelayAngularVelocity(9, 1.5)", "Stg_Shot_SetDelayGraphic(9, 7)", "Stg_Shot_SetDelayBlend(9, 2)",
      "Stg_Shot_SetDelayScale(9, 1, 2, 3)", "Stg_Shot_SetDelayAlpha(9, 0.5, 1, 15)", "Stg_Shot_SetDelayMode(9, 1, 3, 4)",
      "Stg_Shot_SetDelayMode(9, 0, 0, 0)", "Stg_Shot_SetDelayColor(9, 4279312947)", "Stg_Shot_SetDelayColoring(9, 1)",
      "Stg_Shot_SetDelayScaling(9, 0)", "Stg_Shot_GetDelay(9)", "Stg_Shot_IsValidGraze(9)", "Stg_Shot_IsSpellResist(9)",
      "Stg_Shot_GetIntersectionEnable(9)", "Stg_Shot_GetPenetration(9)", "Stg_Shot_GetDamage(9)"};
  CHECK_MESSAGE(gCalls == expected, join(gCalls));
}

TEST_CASE("shots: all of one side's, as objects") {
  gLists = {{"Stg_GetAllShotId", {4, 8}}};
  const Lines log = run(R"lua(
    local Shot = require("@std/shot")
    local shots = Shot.all(0)
    print(#shots, shots[1].handle, shots[2].handle)
    Shot.all()
  )lua");
  gLists.clear();
  CHECK_MESSAGE(log == Lines{"2\t4\t8"}, join(log));
  CHECK(gCalls == Lines{"Stg_GetAllShotId(0, 10000)", "Stg_GetAllShotId(2, 10000)"});
}

TEST_CASE("players: flags, reads and the other one-way settings") {
  gAnswers = {{"Stg_GetPlayerObjectID", 1}, {"Stg_Player_IsPermitShot", 1}, {"Stg_Player_IsPermitSpell", 0},
              {"Stg_Player_IsWaitLastSpell", 0}, {"Stg_Player_IsSpellActive", 1}, {"Stg_Player_GetItemCollectY", 77},
              {"Stg_Player_GetSpeed", 4.5}, {"Stg_Player_GetClip", 9}};
  const Lines log = run(R"lua(
    local Player = require("@std/player")
    local p = Player.current()
    p.forbidShot = true
    p.forbidSpell = false
    print(p.canShoot, p.canBomb, p.isWaitingLastSpell, p.isSpellActive, p.itemCollectLine)
    p.itemScope = 24
    p.grazeWhileInvincible = true
    p.eraseShotsOnHit = false
    p.stateEndEnabled = true
    p.shootdownEvent = false
    p.downStateFrame = 30
    p:setRebirthPosition(100, 200)
    p:kill()
    p.itemCollectLine = 120
    print(p:getSpeed())
    print(p:getClip())
  )lua");
  const Lines expectedLog{"true\tfalse\tfalse\ttrue\t77", "4.5\t4.5", "9\t9\t9\t9"};
  CHECK_MESSAGE(log == expectedLog, join(log));
  const Lines expected{
      "Stg_GetPlayerObjectID()", "Stg_Player_SetForbidShot(1, 1)", "Stg_Player_SetForbidSpell(1, 0)", "Stg_Player_IsPermitShot(1)",
      "Stg_Player_IsPermitSpell(1)", "Stg_Player_IsWaitLastSpell(1)", "Stg_Player_IsSpellActive(1)", "Stg_Player_GetItemCollectY(1)",
      "Stg_Player_SetItemScope(1, 24)", "Stg_Player_SetInvincibleGraze(1, 1)", "Stg_Player_SetEraseShotOnHit(1, 0)",
      "Stg_Player_SetStateEndEnable(1, 1)", "Stg_Player_SetShootdownEventEnable(1, 0)", "Stg_Player_SetDownStateFrame(1, 30)",
      "Stg_Player_SetRebirthPosition(1, 100, 200)", "Stg_Player_Kill(1)", "Stg_Player_SetItemCollectY(1, 120)",
      "Stg_Player_GetSpeed(1, 0)", "Stg_Player_GetSpeed(1, 1)", "Stg_Player_GetClip(1, 0)", "Stg_Player_GetClip(1, 1)",
      "Stg_Player_GetClip(1, 2)", "Stg_Player_GetClip(1, 3)"};
  CHECK_MESSAGE(gCalls == expected, join(gCalls));
}

TEST_CASE("enemies: the extra settings, and all of them") {
  gLists = {{"Stg_GetAllEnemyId", {2, 5}}};
  const Lines log = run(R"lua(
    local Enemy = require("@std/enemy")
    local e = Enemy.fromHandle(3)
    e.deleteFrame = 120
    e.maximumDamage = 50
    e:addLifeEx(-10)
    e:setDamageRateByShot(6, 0.5)
    e.positionFetching = false
    Enemy.setDeleteClip(10, 20, 30, 40)
    local all = Enemy.all()
    print(#all, all[2].handle)
  )lua");
  gLists.clear();
  CHECK_MESSAGE(log == Lines{"2\t5"}, join(log));
  const Lines expected{"Stg_Enemy_SetDeleteFrame(3, 120)", "Stg_Enemy_SetMaximumDamage(3, 50)", "Stg_Enemy_AddLifeEx(3, -10)",
                       "Stg_Enemy_SetDamageRateByShotData(3, 6, 0.5)", "Stg_Enemy_SetIntersectionPositionFetching(3, 0)",
                       "Stg_SetEnemyAutoDeleteClip(10, 20, 30, 40)", "Stg_GetAllEnemyId(10000)"};
  CHECK_MESSAGE(gCalls == expected, join(gCalls));
}

TEST_CASE("items: collecting, clips and queries") {
  gLists = {{"Stg_GetAllItemId", {11}}, {"Stg_GetItemIdInCircle", {}}};
  const Lines log = run(R"lua(
    local Item = require("@std/item")
    local Enums = require("@std/enums")
    Item.collectAll()
    Item.collectInCircle(10, 20, 30)
    Item.cancelCollect()
    Item.setDeleteClip(1, 2, 3, 4)
    print(#Item.all(), Item.all()[1].handle)
    print(#Item.inCircle(5, 6, 7))
    Item.inCircle(5, 6, 7, Enums.ItemType.Point)
  )lua");
  gLists.clear();
  const Lines expectedLog{"1\t11", "0"};
  CHECK_MESSAGE(log == expectedLog, join(log));
  const Lines expected{"Stg_CollectItemsAll()", "Stg_CollectItemsInCircle(10, 20, 30)", "Stg_CancelCollectItems()",
                       "Stg_SetItemAutoDeleteClip(1, 2, 3, 4)", "Stg_GetAllItemId(10000)", "Stg_GetAllItemId(10000)",
                       "Stg_GetItemIdInCircle(5, 6, 7, 0, 0, 10000)", "Stg_GetItemIdInCircle(5, 6, 7, -65530, 1, 10000)"};
  CHECK_MESSAGE(gCalls == expected, join(gCalls));
}

TEST_CASE("system: the window, the frame rate and the clock") {
  gAnswers = {{"Dnh_Graphics_GetRenderWidth", 640},  {"Dnh_Graphics_GetRenderHeight", 480},     {"Dnh_Graphics_GetWindowWidth", 1280},
              {"Dnh_Graphics_GetWindowHeight", 960}, {"Dnh_Graphics_IsFullscreen", 0},          {"Dnh_Graphics_IsWindowFocused", 1},
              {"Stg_IsFastMode", 1},                 {"Stg_GetCurrentFps", 58},                 {"Stg_GetCurrentRenderFps", 30},
              {"Dnh_System_GetTimeMilliseconds", 1700000000000.0}, {"Dnh_System_GetTimeNanoseconds", 123456789},
              {"Stg_GetStageFrame", 600}};
  const Lines log = run(R"lua(
    local System = require("@std/system")
    local Stage = require("@std/stage")
    print(System.renderSize())
    print(System.windowSize())
    print(System.isFullscreen(), System.isWindowFocused(), System.isFastMode(), System.updateFps(), System.renderFps(),
      System.timeMilliseconds(), System.timeNanoseconds(), Stage.currentFrame(), #System.dateTime())
  )lua");
  const Lines expected{"640\t480", "1280\t960", "false\ttrue\ttrue\t58\t30\t1700000000000\t123456789\t600\t14"};
  CHECK_MESSAGE(log == expected, join(log));
}

TEST_CASE("movement: the ObjMove setters and getters, and moving by a motion") {
  gAnswers = {{"Stg_Move_GetSpeedX", 3}, {"Stg_Move_GetSpeedY", 4}, {"Stg_Move_GetProcessMovement", 1}};
  const Lines log = run(R"lua(
    local Enemy = require("@std/enemy")
    local Motion = require("@std/motion")
    local e = Enemy.fromHandle(3)
    e.acceleration = 0.1
    e.maxSpeed = 5
    e.angularVelocity = 2
    e.angularAcceleration = 0.5
    e.angularMaxVelocity = 9
    e.speedX = 1.5
    e.speedY = -2
    e:setSpeedXY(3, 4)
    print(e.speedX, e.speedY, e.processMovement)
    e.processMovement = false
    e:moveToAtSpeed(10, 20, 2)
    e:moveToWeighted(30, 40, 0.05, 8)
    -- the frames until the last change, whatever order the changes were given in
    print(e:move(Motion.linear{ speed = 2, angle = 90 }:after(60, Motion.linear{ speed = 0 }):after(20, Motion.change{ angle = 0 })))
    print((pcall(e.move, e, {})))
  )lua");
  const Lines expectedLog{"3	4	true", "60", "false"};
  CHECK_MESSAGE(log == expectedLog, join(log));
  const Lines expected{
      "Stg_Move_SetAcceleration(3, 0.1)", "Stg_Move_SetMaxSpeed(3, 5)", "Stg_Move_SetAngularVelocity(3, 2)",
      "Stg_Move_SetAngularAcceleration(3, 0.5)", "Stg_Move_SetAngularMaxVelocity(3, 9)", "Stg_Move_SetSpeedX(3, 1.5)",
      "Stg_Move_SetSpeedY(3, -2)", "Stg_Move_SetSpeedXY(3, 3, 4)", "Stg_Move_GetSpeedX(3)", "Stg_Move_GetSpeedY(3)",
      "Stg_Move_GetProcessMovement(3)", "Stg_Move_SetProcessMovement(3, 0)", "Stg_Move_SetDestAtSpeed(3, 10, 20, 2)",
      "Stg_Move_SetDestAtWeight(3, 30, 40, 0.05, 8)", "Stg_Move_SetMotion(3, ?)"};
  CHECK_MESSAGE(gCalls == expected, join(gCalls));
}

TEST_CASE("curve lasers: nodes are numbered from 1 and reach the engine from 0") {
  gAnswers = {{"Stg_CrLaser_GetNodeCount", 4}};
  gMulti = {{"Stg_CrLaser_GetNode", {1, 10, 20, 90, 0.5, 4278190335.0}}};
  const Lines log = run(R"lua(
    local Shot = require("@std/shot")
    local s = Shot.fromHandle(6)
    s.tipDecrement = 0.5
    s.tipCapping = true
    print(s:nodeCount())
    local n = s:getNode(2)
    print(n.x, n.y, n.angle, n.widthScale, n.color)
    s:setNode(1, 1, 2, 45)
    s:setNode(1, 1, 2, 45, 0xFF00FF00, 2)
    s:setNodePosition(3, 5, 6)
    s:setNodeAngle(3, 10)
    s:setNodeWidthScale(3, 0.5)
    s:setNodeColor(3, 255)
    s:addNode(7, 8, 90)
    s:addNode(7, 8, 90, 1, 3)
    print(#s:nodes())
  )lua");
  const Lines expectedLog{"4", "10\t20\t90\t0.5\t4278190335", "4"};
  CHECK_MESSAGE(log == expectedLog, join(log));
  const Lines expected{
      "Stg_CrLaser_SetTipDecrement(6, 0.5)", "Stg_CrLaser_SetTipCapping(6, 1)", "Stg_CrLaser_GetNodeCount(6)",
      "Stg_CrLaser_GetNode(6, 1)", "Stg_CrLaser_SetNode(6, 0, 1, 2, 45, 4294967295, 1)",
      "Stg_CrLaser_SetNode(6, 0, 1, 2, 45, 4278255360, 2)", "Stg_CrLaser_SetNodePosition(6, 2, 5, 6)",
      "Stg_CrLaser_SetNodeAngle(6, 2, 10)", "Stg_CrLaser_SetNodeWidthFactor(6, 2, 0.5)", "Stg_CrLaser_SetNodeColor(6, 2, 255)",
      "Stg_CrLaser_AddNode(6, 7, 8, 90, 4294967295, 1)", "Stg_CrLaser_AddNode(6, 7, 8, 90, 1, 3)", "Stg_CrLaser_GetNodeCount(6)",
      "Stg_CrLaser_GetNode(6, 0)", "Stg_CrLaser_GetNode(6, 1)", "Stg_CrLaser_GetNode(6, 2)", "Stg_CrLaser_GetNode(6, 3)"};
  CHECK_MESSAGE(gCalls == expected, join(gCalls));

  gMulti = {{"Stg_CrLaser_GetNode", {0, 0, 0, 0, 0, 0}}};
  const Lines none = run(R"lua(print(require("@std/shot").fromHandle(6):getNode(9) == nil))lua");
  gMulti.clear();
  CHECK_MESSAGE(none == Lines{"true"}, join(none));
}

TEST_CASE("collisions: what touched an object, and whether two objects overlap") {
  gAnswers = {{"Stg_Col_IsIntersected", 1}, {"Stg_Col_GetIntersectedCount", 3}, {"Stg_Col_AreIntersecting", 1}};
  gLists = {{"Stg_Col_GetIntersectedEnemies", {2, 5}}, {"Stg_Col_GetIntersectedShots", {9}}};
  const Lines log = run(R"lua(
    local Player = require("@std/player")
    local Enemy = require("@std/enemy")
    local Enums = require("@std/enums")
    local e = Enemy.fromHandle(4)
    local other = Enemy.fromHandle(8)
    print(e.isIntersected, e.intersectedCount)
    local enemies = e:intersectedEnemies()
    print(#enemies, enemies[2].handle)
    local shots = e:intersectedShots(Enums.ShotOwner.Player)
    print(#shots, shots[1].handle)
    e:intersectedShots(Enums.ShotOwner.Enemy)
    print(e:intersects(other), e:intersectsAll(other))
  )lua");
  gLists.clear();
  const Lines expectedLog{"true\t3", "2\t5", "1\t9", "true\ttrue"};
  CHECK_MESSAGE(log == expectedLog, join(log));
  const Lines expected{"Stg_Col_IsIntersected(4)", "Stg_Col_GetIntersectedCount(4)", "Stg_Col_GetIntersectedEnemies(4, 10000)",
                       "Stg_Col_GetIntersectedShots(4, 0, 10000)", "Stg_Col_GetIntersectedShots(4, 1, 10000)",
                       "Stg_Col_AreIntersecting(4, 8, 0)", "Stg_Col_AreIntersecting(4, 8, 1)"};
  CHECK_MESSAGE(gCalls == expected, join(gCalls));
}

TEST_CASE("camera: the 3D camera's turn, mode, clip and what it reports") {
  gMulti = {{"Dnh_Camera_GetAngles", {1, 10, 20, 30}},
            {"Dnh_Camera_GetPosition", {1, 1, 2, 3}},
            {"Dnh_Camera_GetMatrix", {1, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16}}};
  const Lines log = run(R"lua(
    local Camera = require("@std/camera").Camera
    Camera.setMode(Camera.Mode.LookAt)
    Camera.setLookAt({ x = 1, y = 2, z = 3 })
    Camera.setLookAt({ x = 4, y = 5 })
    Camera.setYaw(10)
    Camera.setPitch(20)
    Camera.setRoll(30)
    Camera.setPerspectiveClip(5, 900)
    print(Camera.getYaw(), Camera.getPitch(), Camera.getRoll())
    local p = Camera.getPosition()
    print(p.x, p.y, p.z)
    print(#Camera.getViewMatrix(), Camera.getProjectionMatrix()[16], Camera.getViewProjectionMatrix()[1])
  )lua");
  gMulti.clear();
  const Lines expectedLog{"10\t20\t30", "1\t2\t3", "16\t16\t1"};
  CHECK_MESSAGE(log == expectedLog, join(log));
  const Lines expected{"Dnh_Camera_SetMode(1)", "Dnh_Camera_SetLookAt(1, 2, 3)", "Dnh_Camera_SetLookAt(4, 5, 0)",
                       "Dnh_Camera_SetYaw(10)", "Dnh_Camera_SetPitch(20)", "Dnh_Camera_SetRoll(30)",
                       "Dnh_Camera_SetPerspectiveClip(5, 900)", "Dnh_Camera_GetAngles()", "Dnh_Camera_GetAngles()",
                       "Dnh_Camera_GetAngles()", "Dnh_Camera_GetPosition()", "Dnh_Camera_GetMatrix(0)", "Dnh_Camera_GetMatrix(1)",
                       "Dnh_Camera_GetMatrix(2)"};
  CHECK_MESSAGE(gCalls == expected, join(gCalls));
}

TEST_CASE("camera: the 2D camera sets one value at a time and keeps the rest") {
  gMulti = {{"Dnh_Camera2D_Get", {1, 10, 20, 30, 2, 3}}, {"Dnh_Camera2D_GetMatrix", {1, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16}}};
  const Lines log = run(R"lua(
    local C = require("@std/camera").Camera2D
    print(C.getFocus())
    print(C.getFocusX(), C.getFocusY(), C.getAngleZ(), C.getRatioX(), C.getRatioY(), C.getRatio())
    C.setFocus(1, 2)
    C.setFocusX(5)
    C.setFocusY(6)
    C.setAngleZ(45)
    C.setRatio(2)
    C.setRatioX(7)
    C.setRatioY(8)
    C.reset()
    print(#C.getMatrix())
  )lua");
  gMulti.clear();
  const Lines expectedLog{"10\t20", "10\t20\t30\t2\t3\t2", "16"};
  CHECK_MESSAGE(log == expectedLog, join(log));
  const Lines expected{
      "Dnh_Camera2D_Get()", "Dnh_Camera2D_Get()", "Dnh_Camera2D_Get()", "Dnh_Camera2D_Get()", "Dnh_Camera2D_Get()",
      "Dnh_Camera2D_Get()", "Dnh_Camera2D_Get()", "Dnh_Camera2D_Get()", "Dnh_Camera2D_Set(1, 2, 30, 2, 3)",
      "Dnh_Camera2D_Get()", "Dnh_Camera2D_Set(5, 20, 30, 2, 3)", "Dnh_Camera2D_Get()", "Dnh_Camera2D_Set(10, 6, 30, 2, 3)",
      "Dnh_Camera2D_Get()", "Dnh_Camera2D_Set(10, 20, 45, 2, 3)", "Dnh_Camera2D_Get()", "Dnh_Camera2D_Set(10, 20, 30, 2, 2)",
      "Dnh_Camera2D_Get()", "Dnh_Camera2D_Set(10, 20, 30, 7, 3)", "Dnh_Camera2D_Get()", "Dnh_Camera2D_Set(10, 20, 30, 2, 8)",
      "Dnh_Camera2D_Reset()", "Dnh_Camera2D_GetMatrix()"};
  CHECK_MESSAGE(gCalls == expected, join(gCalls));
}

TEST_CASE("objects: texture filters, vertex getters, text lengths and centre, object type and age") {
  gAnswers = {{"Dnh_Sprite2D_Create", 11}, {"Dnh_Primitive2D_Create", 12}, {"Dnh_SpriteList2D_Create", 14}, {"Dnh_Text_Create", 13},
              {"Dnh_Object_GetType", 2}, {"Dnh_Object_GetExistFrame", 40}, {"Dnh_Text_GetLineCount", 3}, {"Dnh_Text_GetLineLength", 5}};
  gMulti = {{"Dnh_Primitive_GetVertex", {1, 1.5, 2.5, 3.5, 128, 10, 20, 30}}};
  const Lines log = run(R"lua(
    local Objects = require("@std/objects")
    local Enums = require("@std/enums")
    local sprite = Objects.Sprite2D.new()
    sprite.filterMin = Enums.TextureFilter.Point
    sprite:setTextureFilter(3)
    sprite:setTextureFilter(1, 2)
    print(sprite.objectType == Enums.ObjectType.Sprite2D, sprite.existFrame)
    local prim = Objects.Primitive2D.new()
    local v = prim:getVertex(3)
    print(v.position.x, v.position.z, v.alpha, v.color.g, prim:getVertexAlpha(3))
    prim:setVertexColorHsv(2, 120, 255, 255)
    local list = Objects.SpriteList2D.new()
    list.autoClearVertexCount = true
    local text = Objects.Text.new()
    text.content = "A\u{3042}\u{FF61}"
    print(text:getLength())
    text.fontWeight = 800
    text.fontWeight = 300
    text.transCenter = { x = 1, y = 2 }
    text.autoTransCenter = false
    local lines = text:getLengthCUL()
    print(#lines, lines[3], text:getLengthCU())
  )lua");
  gMulti.clear();
  const Lines expectedLog{"true\t40", "1.5\t3.5\t128\t20\t128", "4", "3\t5\t15"};
  CHECK_MESSAGE(log == expectedLog, join(log));
  const Lines expected{
      "Dnh_Sprite2D_Create()", "Dnh_Object_SetTextureFilter(11, 1, 2, 2)", "Dnh_Object_SetTextureFilter(11, 3, 3, 3)",
      "Dnh_Object_SetTextureFilter(11, 1, 2, 1)", "Dnh_Object_GetType(11)",
      "Dnh_Object_GetExistFrame(11)", "Dnh_Primitive2D_Create()",
      "Dnh_Primitive_GetVertex(12, 3)", "Dnh_Primitive_GetVertex(12, 3)", "Dnh_Primitive_SetVertexColor(12, 2, 0, 255, 0)",
      "Dnh_SpriteList2D_Create()", "Dnh_SpriteList2D_SetAutoClearVertexCount(14, 1)", "Dnh_Text_Create()",
      "Dnh_Text_SetText(13, A\xE3\x81\x82\xEF\xBD\xA1)", "Dnh_Text_SetFontBold(13, 1)", "Dnh_Text_SetFontBold(13, 0)",
      "Dnh_Text_SetTransCenter(13, 1, 2)", "Dnh_Text_SetAutoTransCenter(13, 0)", "Dnh_Text_GetLineCount(13)",
      "Dnh_Text_GetLineLength(13, 0)", "Dnh_Text_GetLineLength(13, 1)", "Dnh_Text_GetLineLength(13, 2)", "Dnh_Text_GetLineCount(13)",
      "Dnh_Text_GetLineLength(13, 0)", "Dnh_Text_GetLineLength(13, 1)", "Dnh_Text_GetLineLength(13, 2)"};
  CHECK_MESSAGE(gCalls == expected, join(gCalls));

  gMulti = {{"Dnh_Primitive_GetVertex", {0, 0, 0, 0, 0, 0, 0, 0}}};
  const Lines none = run(R"lua(
    local prim = require("@std/objects").Primitive2D.new()
    print(prim:getVertex(9) == nil, prim:getVertexPosition(9) == nil)
  )lua");
  gMulti.clear();
  CHECK_MESSAGE(none == Lines{"true\ttrue"}, join(none));

  gAnswers = {{"Stg_Object_GetType", 131}, {"Stg_Object_GetExistFrame", 77}};
  const Lines stage = run(R"lua(
    local Enemy = require("@std/enemy")
    local Enums = require("@std/enums")
    local e = Enemy.fromHandle(3)
    print(e.objectType == Enums.ObjectType.Enemy, e.existFrame)
  )lua");
  CHECK_MESSAGE(stage == Lines{"true\t77"}, join(stage));
}

TEST_CASE("input: keys, mouse and virtual keys reach the engine as the library promises") {
  gCalls.clear();
  gAnswers = {{"Dnh_Input_GetKeyState", 1}, {"Dnh_Input_GetMouseState", 3}, {"Dnh_Input_GetMouseX", 12.5}, {"Dnh_Input_GetMouseY", 40},
              {"Dnh_Input_GetMouseMoveZ", -1}, {"Stg_Input_GetVirtualKeyState", 2}, {"Dnh_Input_AddReplayTargetVirtualKey", 1}};
  gMulti = {{"Dnh_Input_GetVirtualKeyMapping", {1, 44, -1}}};
  const Lines log = run(R"lua(
    local Input = require("@std/input")
    local Enums = require("@std/enums")
    print(Input.keyState(Enums.Key.Space), Input.mouseState(Enums.MouseButton.X1))
    print(Input.mouseX(), Input.mouseY(), Input.mousePosition())
    print(Input.mouseWheel(), Input.virtualKeyState(Enums.VirtualKey.Shot))
    Input.setVirtualKeyState(Enums.VirtualKey.Bomb, Enums.KeyState.Push)
    print(Input.virtualKeyMapping(Enums.VirtualKey.Ok))
    Input.addVirtualKey(Enums.VirtualKey.FirstStageKey, Enums.Key.F, Enums.GamepadButton.West)
    Input.addVirtualKey(Enums.VirtualKey.FirstStageKey + 1, Enums.Key.G)
    Input.addVirtualKey(Enums.VirtualKey.FirstPlayerKey, nil, Enums.GamepadButton.South)
    print(Input.addReplayTarget(Enums.VirtualKey.FirstStageKey))
    Input.setSkipKey(Enums.Key.LeftShift)
    Input.setSkipKey(nil)
    print(Enums.Key.A, Enums.Key.Z, Enums.Key.Num0, Enums.Key.Space, Enums.Key.F12, Enums.Key.Numpad0, Enums.Key.RightGui)
  )lua");
  gAnswers.clear();
  gMulti.clear();
  const Lines expectedLog{"1\t3", "12.5\t40\t12.5\t40", "-1\t2", "44\tnil", "true", "4\t29\t39\t44\t69\t98\t231"};
  CHECK_MESSAGE(log == expectedLog, join(log));
  const Lines expected{
      "Dnh_Input_GetKeyState(44)", "Dnh_Input_GetMouseState(3)", "Dnh_Input_GetMouseX()", "Dnh_Input_GetMouseY()",
      "Dnh_Input_GetMouseX()", "Dnh_Input_GetMouseY()", "Dnh_Input_GetMouseMoveZ()", "Stg_Input_GetVirtualKeyState(6)",
      "Dnh_Input_SetVirtualKeyState(7, 1)", "Dnh_Input_GetVirtualKeyMapping(4)", "Dnh_Input_AddVirtualKey(256, 9, 2)",
      "Dnh_Input_AddVirtualKey(257, 10, -1)", "Dnh_Input_AddVirtualKey(512, 0, 0)", "Dnh_Input_AddReplayTargetVirtualKey(256)",
      "Dnh_Input_SetSkipModeKey(225)", "Dnh_Input_SetSkipModeKey(0)"};
  CHECK_MESSAGE(gCalls == expected, join(gCalls));
}

TEST_CASE("input: the window functions of System") {
  gCalls.clear();
  gMulti = {{"Dnh_Graphics_GetMonitorSize", {1, 2560, 1440}}};
  const Lines log = run(R"lua(
    local System = require("@std/system")
    print(System.monitorSize())
    System.setWindowTitle("A new title")
    System.setUnfocusedProcessing(true)
    System.setUnfocusedProcessing(false)
  )lua");
  gMulti.clear();
  CHECK_MESSAGE(log == Lines{"2560\t1440"}, join(log));
  const Lines expected{"Dnh_Graphics_GetMonitorSize()", "Dnh_Window_SetTitle(A new title)", "Dnh_System_SetUnfocusedProcessing(1)",
                       "Dnh_System_SetUnfocusedProcessing(0)"};
  CHECK_MESSAGE(gCalls == expected, join(gCalls));
}

TEST_CASE("collision: rectangle and capsule hit areas reach the engine with their arguments in order") {
  gAnswers = {{"Stg_Spell_Create", 9}};
  const Lines log = run(R"lua(
    local Shot = require("@std/shot")
    local Enemy = require("@std/enemy")
    local SpellArea = require("@std/spellarea")
    local Collider = require("@std/collider")
    local shot, enemy = Shot.fromHandle(7), Enemy.fromHandle(8)
    shot:setHitRect(10, 20)
    shot:addHitRect(10, 20, 1, 2, 30, 4)
    shot:setHitCapsule(5, 1, 2, 3, 4)
    shot:addHitCapsule(5, 1, 2, 3, 4)
    enemy:collider {
      both = { Collider.rect(10, 20, 1, 2), Collider.capsule(1, 2, 3, 4, 5) },
      hurtbox = Collider.rect(10, 20, 1, 2, 30, 4),
      body = Collider.capsule(1, 2, 3, 4, 6),
    }
    local spell = SpellArea.create()
    spell:setRect(1, 2, 10, 20, 30)
    spell:setCapsule(1, 2, 3, 4, 5)
  )lua");
  gAnswers.clear();
  CHECK_MESSAGE(log.empty(), join(log));

  // the hit areas only: making the spell area calls other natives too
  Lines calls;
  for (const String &call : gCalls)
    if (call.find("Intersection") != String::npos || call.find("Collider") != String::npos) calls.push_back(call);
  const Lines expected{
      // a shot: handle, then the shape, then whether it adds to the others
      "Stg_Shot_SetIntersectionRect(7, 0, 0, 10, 20, 0, 0, 0)", "Stg_Shot_SetIntersectionRect(7, 1, 2, 10, 20, 30, 4, 1)",
      "Stg_Shot_SetIntersectionCapsule(7, 1, 2, 3, 4, 5, 0)", "Stg_Shot_SetIntersectionCapsule(7, 1, 2, 3, 4, 5, 1)",
      // an enemy: every shape again, after clearing the last set; route 0 both, 1 shots, 2 the player
      "Stg_Enemy_ClearColliders(8)", "Stg_Enemy_AddColliderRect(8, 0, 1, 2, 10, 20, 0, 0)",
      "Stg_Enemy_AddColliderCapsule(8, 0, 1, 2, 3, 4, 5)", "Stg_Enemy_AddColliderRect(8, 1, 1, 2, 10, 20, 30, 4)",
      "Stg_Enemy_AddColliderCapsule(8, 2, 1, 2, 3, 4, 6)",
      "Stg_Spell_SetIntersectionRect(9, 1, 2, 10, 20, 30, 0)", "Stg_Spell_SetIntersectionCapsule(9, 1, 2, 3, 4, 5)"};
  CHECK_MESSAGE(calls == expected, join(calls));
}
