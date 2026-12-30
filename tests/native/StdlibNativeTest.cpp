// The parts of the bundled Luau library that do more than pass a call on to the engine's C ABI (they renumber, reorder, keep values or
// know the engine's defaults), run against a fake `native` table that records every call as "Name(arg, arg)". Plain wrappers are not
// tested here: tools/gen_bindings.py --check sees that the natives they call exist.
#include <doctest/doctest.h>

#include <lua.h>

#include "danmakufu/script/ScriptObject.hpp"
#include "danmakufu/script/PrimitiveObjects.hpp"
#include "danmakufu/script/MeshObject.hpp"
#include "danmakufu/luau/LuauRuntime.hpp"
#include "TestSupport.hpp"

#include <format>

using namespace danmakufu;

namespace {
using Lines = Vec<String>;

Lines gCalls;
HashMap<String, double> gAnswers; // what a native returns (0 unless set)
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
  const auto answer = gAnswers.find(name);
  lua_pushnumber(L, answer != gAnswers.end() ? answer->second : 0.0);
  return 1;
}

#define MOCKED_NATIVES(X)                                                                                             \
  X(Dnh_Texture_PreloadAsync) X(Dnh_Texture_PreloadState) X(Dnh_Sound_PreloadAsync) X(Dnh_Sound_PreloadState)         \
  X(Dnh_Trajectory3D_Create) X(Stg_CrLaser_GetNodeCount) X(Stg_CrLaser_GetNode) X(Stg_CrLaser_SetNode)                \
  X(Stg_CrLaser_SetNodePosition) X(Stg_CrLaser_SetNodeAngle) X(Stg_CrLaser_SetNodeWidthFactor)                        \
  X(Stg_CrLaser_SetNodeColor) X(Stg_CrLaser_AddNode) X(Stg_CrLaser_SetTipDecrement) X(Stg_CrLaser_SetTipCapping)      \
  X(Dnh_Camera2D_Set) X(Dnh_Camera2D_Get) X(Dnh_Camera2D_Reset) X(Dnh_Camera2D_GetMatrix) X(Dnh_Sprite3D_Create)      \
  X(Dnh_Primitive3D_Create) X(Dnh_Mesh_Create) X(Dnh_ParticleList3D_Create) X(Dnh_ParticleList2D_Create)              \
  X(Dnh_Sprite2D_Create) X(Dnh_Primitive2D_Create) X(Dnh_SpriteList2D_Create) X(Dnh_Text_Create)                      \
  X(Stg_Shot_SetIntersectionRect) X(Stg_Shot_SetIntersectionCapsule) X(Stg_Enemy_AddColliderRect)                     \
  X(Stg_Enemy_AddColliderCapsule) X(Stg_Enemy_ClearColliders) X(Stg_Spell_Create)                                     \
  X(Stg_Spell_SetIntersectionRect) X(Stg_Spell_SetIntersectionCapsule)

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

TEST_CASE("background loads: done and succeeded follow the engine's state, and the outcome stays") {
  const String script = R"lua(
    local AssetLoad = require("@std/engine/assetload")
    local Flow = require("@std/core/flow")
    local state = { 1, 1, 2, 0 }    -- PreloadState: loading, loading, ready, then let go of
    local asked = 0
    local load = AssetLoad.new("b.png", function() asked += 1 return state[asked] end)
    print(load:isDone(), load:succeeded(), load:isDone(), load:succeeded(), asked)
    local texture = require("@std/draw/texture").loadAsync("c.png")
    print(texture:isDone(), texture:succeeded(), Flow.await(texture))
    local sound = require("@std/engine/sound").preloadAsync("d.wav")
    print(sound.path, sound:isDone(), sound:succeeded(), Flow.await(sound))
  )lua";
  gAnswers = {{"Dnh_Texture_PreloadState", 3}, {"Dnh_Sound_PreloadState", 2}}; // the picture failed, the sound is ready
  const Lines log = run(script.c_str());
  CHECK_MESSAGE((log == Lines{"false\tfalse\ttrue\ttrue\t3", "true\tfalse\tfalse", "d.wav\ttrue\ttrue\ttrue"}), join(log));
}

TEST_CASE("render objects: an untouched 3D object reads the depth flags the engine made it with; 2D objects have none") {
  gAnswers = {};
  const Lines log = run(R"lua(
    local Objects = require("@std/draw/objects")
    for _, class in { "Sprite3D", "Primitive3D", "Mesh", "ParticleList3D", "Trajectory3D" } do
      local object = Objects[class].new()
      print(class, object.zWrite, object.zTest)
    end
    for _, class in { "Sprite2D", "Primitive2D", "SpriteList2D", "ParticleList2D", "Text" } do
      local object = Objects[class].new()
      print(class, object.zWrite, object.zTest, object.cullingMode)
    end
  )lua");
  const auto line = [](const Str name, script::DrawableObject &&made) {
    return std::format("{}\t{}\t{}", name, made.GetZWrite(), made.GetZTest());
  };
  const Lines engine{
    line("Sprite3D", script::SpriteObject3D{}), line("Primitive3D", script::PrimitiveObject3D{}),
    line("Mesh", script::MeshObject{}), line("ParticleList3D", script::ParticleListObject3D{}),
    line("Trajectory3D", script::TrajectoryObject3D{}), "Sprite2D\tnil\tnil\tnil", "Primitive2D\tnil\tnil\tnil",
    "SpriteList2D\tnil\tnil\tnil", "ParticleList2D\tnil\tnil\tnil", "Text\tnil\tnil\tnil"};
  CHECK_MESSAGE(log == engine, join(log));
}

TEST_CASE("curve lasers: nodes are numbered from 1 and reach the engine from 0") {
  gAnswers = {{"Stg_CrLaser_GetNodeCount", 4}};
  gMulti = {{"Stg_CrLaser_GetNode", {1, 10, 20, 90, 0.5, 4278190335.0}}};
  const Lines log = run(R"lua(
    local Shot = require("@std/bullets/shot")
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
  const Lines none = run(R"lua(print(require("@std/bullets/shot").fromHandle(6):getNode(9) == nil))lua");
  gMulti.clear();
  CHECK_MESSAGE(none == Lines{"true"}, join(none));
}

TEST_CASE("camera: the 2D camera sets one value at a time and keeps the rest") {
  gMulti = {{"Dnh_Camera2D_Get", {1, 10, 20, 30, 2, 3}}, {"Dnh_Camera2D_GetMatrix", {1, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16}}};
  const Lines log = run(R"lua(
    local C = require("@std/draw/camera").Camera2D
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

TEST_CASE("collision: rectangle and capsule hit areas reach the engine with their arguments in order") {
  gAnswers = {{"Stg_Spell_Create", 9}};
  const Lines log = run(R"lua(
    local Shot = require("@std/bullets/shot")
    local Enemy = require("@std/game/enemy")
    local SpellArea = require("@std/game/spellarea")
    local Collider = require("@std/game/collider")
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
