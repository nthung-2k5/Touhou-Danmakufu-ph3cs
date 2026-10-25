#pragma once

#include "../../Common/StgHarness.hpp"
#include "DxScriptInterop.hpp"

//****************************************************************************
// C-ABI shim for STG gameplay objects (plan M4) - the shot/enemy/item/player family driven by
// StgHarness (Common/StgHarness.hpp), NOT ScriptObjectRegistry (Scripting/Interop/DxScriptInterop.hpp) - a
// completely separate handle space, since these objects live in StgHarness's own
// StgStageScriptObjectManager/StgShotManager, not the generic render-object registry. Mirrors
// the same three-tier shape and DNH_INTEROP_API export convention as Scripting/Interop/DxScriptInterop.hpp.
//
// Covers the full shot/player/item/enemy family (plan M4/M4.1/M4.2/M4.3) - normal shots
// (StgNormalShotObject), the one player object, built-in and custom-graphic items, and enemies
// (movement/life/collision only - attack patterns and death handling are left to the script,
// same as original Danmakufu). Not covered: shot/item creation overloads beyond A1/U1 (A2/B1/
// OA1/U2/Score - acceleration/angular-velocity/relative-object/score-text variants), and boss
// scenes (StgEnemyBossSceneObject - inherently old-VM-script-loading-dependent).
//****************************************************************************

// Loads a shot-data sheet (the same #ShotData script format the old VM's LoadEnemyShotData/
// LoadPlayerShotData bound) - must be called at least once before CreateShotA1 so idShot resolves
// to a real texture/hitbox. Returns 1 on success, 0 on failure (bad path or parse error).
DNH_INTEROP_API int32_t Stg_LoadEnemyShotData(const char *pathUtf8);
DNH_INTEROP_API int32_t Stg_LoadPlayerShotData(const char *pathUtf8);

// ownerType: 0=Player, 1=Enemy (StgShotObject::OWNER_PLAYER/OWNER_ENEMY, Common/StgShot.hpp).
// angle is degrees, matching the old script API's own convention (converted to radians
// internally, same as Func_CreateShotA1). Returns a handle into StgHarness's own object space
// (StgStageScriptObjectManager), or -1 if the shot cap (StgShotManager::SHOT_MAX) is hit or no
// stage is active yet.
DNH_INTEROP_API int32_t Stg_CreateShotA1(
  float x, float y, float speed, float angle, int32_t idShot, int32_t delay, int32_t ownerType
);

// Mirrors Func_CreateShotA2 (StgStageScript.cpp) - same as CreateShotA1, plus a constant
// acceleration (px/frame^2, added to speed every frame up to maxSpeed) and angular velocity
// (degrees/frame, added to the travel angle every frame). Pass 0 for either to match plain A1
// behavior - unlike the old VM's variable-arity overload, angularVelocity is always present here.
DNH_INTEROP_API int32_t Stg_CreateShotA2(
  float x, float y, float speed, float angle, float accel, float maxSpeed, float angularVelocity, int32_t idShot,
  int32_t delay, int32_t ownerType
);

// Mirrors Func_CreateShotB1 (StgStageScript.cpp) - velocity given directly as (speedX, speedY)
// px/frame instead of speed+angle, for shots that don't need an angle-based move pattern.
DNH_INTEROP_API int32_t Stg_CreateShotB1(
  float x, float y, float speedX, float speedY, int32_t idShot, int32_t delay, int32_t ownerType
);

// --- Lasers (StgLaserObject family - genuinely different native classes from StgNormalShotObject,
// not just argument variations) ---
// StgLooseLaserObject: grows from a fixed origin point as it travels, tail lagging behind the
// head (the classic "conveyor belt" laser). Mirrors Func_CreateLooseLaserA1 exactly.
DNH_INTEROP_API int32_t Stg_CreateLooseLaserA1(
  float x, float y, float speed, float angle, int32_t length, int32_t width, int32_t idShot, int32_t delay,
  int32_t ownerType
);

// StgStraightLaserObject: a fixed-direction ray from (x, y) that appears after `delay` frames and
// auto-deletes after deleteFrame frames (0 = never) - the classic "telegraphed beam" laser.
// Mirrors Func_CreateStraightLaserA1 exactly.
DNH_INTEROP_API int32_t Stg_CreateStraightLaserA1(
  float x, float y, float angle, int32_t length, int32_t width, int32_t deleteFrame, int32_t idShot, int32_t delay,
  int32_t ownerType
);

// StgCurveLaserObject: a trail of connected nodes following the object's own path as it moves
// (the classic "snake" laser). Mirrors Func_CreateCurveLaserA1 exactly.
DNH_INTEROP_API int32_t Stg_CreateCurveLaserA1(
  float x, float y, float speed, float angle, int32_t length, int32_t width, int32_t idShot, int32_t delay,
  int32_t ownerType
);

DNH_INTEROP_API void Stg_Object_Delete(int32_t handle);
DNH_INTEROP_API float Stg_Object_GetX(int32_t handle);
DNH_INTEROP_API float Stg_Object_GetY(int32_t handle);
// Repositions an already-created object (teleport, homing correction, etc.) - every StgMoveObject
// subclass's SetX/SetY override keeps its own movement-space position field in sync with this.
DNH_INTEROP_API void Stg_Object_SetX(int32_t handle, float x);
DNH_INTEROP_API void Stg_Object_SetY(int32_t handle, float y);

// Total live shots across both owner types - lets a script self-limit spawn rate against
// StgShotManager::SHOT_MAX without needing its own bookkeeping.
DNH_INTEROP_API int32_t Stg_GetShotCountAll();

// Bomb/bullet-cancel effect - mirrors StgShotManager::DeleteInCircle (Common/StgShot.hpp)
// exactly. typeDelete: 0=All,1=Shot(-only, keeps lasers),2=Child. typeTo: 0=Immediate,
// 1=Fade,2=ConvertToItem. ownerType: 0=Player,1=Enemy,2=(both - StgShotObject::OWNER_NULL).
// hasRadius=0 clears the whole delete-clip region (radius/cx/cy ignored), matching the native
// Option<int> radius parameter's "not provided" case.
DNH_INTEROP_API void Stg_DeleteShotInCircle(
  int32_t typeDelete, int32_t typeTo, int32_t ownerType, float cx, float cy, float radius, int32_t hasRadius
);

// Generic (any StgHarness object handle) - mirrors Scripting/Interop/DxScriptInterop.hpp's Dnh_Object_SetTexture
// Tier 2 shape exactly (dynamic_cast to DxScriptPrimitiveObject), just resolved through
// StgStageScriptObjectManager instead of ScriptObjectRegistry.
DNH_INTEROP_API void Stg_Object_SetTexture(int32_t handle, const char *pathUtf8);

// --- Player (ObjPlayer) ---
// Creates the stage's one player object (StgStageScriptObjectManager::CreatePlayerObject()) -
// StgPlayerObject is a DxScriptSpriteObject2D, so Stg_Object_SetTexture/Stg_Sprite_SetSourceRect/
// Stg_Sprite_SetDestRect below all work on its handle too, same as any other sprite-backed
// object. Movement (arrow keys + slow-move) happens automatically every StgHarness::tick() via
// StgStageController::WorkMinimal() - Input::instance()'s key state, no interop call needed.
DNH_INTEROP_API int32_t Stg_CreatePlayer();
DNH_INTEROP_API void Stg_Sprite_SetSourceRect(int32_t handle, float x, float y, float w, float h);
DNH_INTEROP_API void Stg_Sprite_SetDestRect(int32_t handle, float x, float y, float w, float h);

DNH_INTEROP_API double Stg_Player_GetLife(int32_t handle);
DNH_INTEROP_API void Stg_Player_SetLife(int32_t handle, double life);
DNH_INTEROP_API double Stg_Player_GetSpell(int32_t handle);
DNH_INTEROP_API void Stg_Player_SetSpell(int32_t handle, double spell);
DNH_INTEROP_API double Stg_Player_GetPower(int32_t handle);
DNH_INTEROP_API void Stg_Player_SetPower(int32_t handle, double power);
DNH_INTEROP_API int32_t Stg_Player_GetInvincibilityFrame(int32_t handle);

// The Bomb key made the player use a bomb (stock already reduced, deathbomb already honoured) - see the PlayerSpell
// event. The script performs the bomb and calls Stg_Player_EndSpell when it is over.
DNH_INTEROP_API void Stg_Player_EndSpell(int32_t handle);

// Spell objects (ObjSpell): invisible damage areas of a bomb. Their circles are re-registered every frame.
DNH_INTEROP_API int32_t Stg_Spell_Create();
DNH_INTEROP_API void Stg_Spell_SetDamage(int32_t handle, double damage);
DNH_INTEROP_API void Stg_Spell_SetEraseShot(int32_t handle, int32_t erase);
DNH_INTEROP_API void Stg_Spell_SetIntersectionCircle(int32_t handle, float x, float y, float radius);

// The enemy hit position closest to (x, y) (GetEnemyIntersectionPosition): 1 and out2 = x, y, or 0 if there is none.
DNH_INTEROP_API int32_t Stg_GetEnemyIntersectionPosition(float x, float y, float *out2);

// Shifts everything drawn inside the stage frame by (x, y) pixels (the bomb screen shake); 0, 0 undoes it.
DNH_INTEROP_API void Stg_SetWorldShake(float x, float y);
DNH_INTEROP_API int32_t Stg_Player_GetState(int32_t handle); // StgPlayerObject::STATE_NORMAL/HIT/DOWN/END
DNH_INTEROP_API void Stg_Player_SetInvincibilityFrame(int32_t handle, int32_t frame);

// Raw virtual-key state (Core/Types.hpp's KeyState: 0=Free,1=Push,2=Pull,3=Hold), so a player
// script can implement its own shot-firing/spell-timing logic. key matches VirtualKey's own
// ordering (Core/Types.hpp): 0=Left,1=Right,2=Up,3=Down,4=Ok,5=Cancel,6=Shot,7=Bomb,8=SlowMove,
// 9=User1,10=User2,11=Pause.
DNH_INTEROP_API int32_t Stg_Input_GetVirtualKeyState(int32_t key);

// --- Item (ObjItem) ---
// Loads an item-data sheet (the classic #ItemData script format, same Scanner/Token lexer as
// shot data - VM-independent) - only needed before Stg_CreateItemU1 (built-in types render via a
// hardcoded sprite sheet baked into StgItemManager, no data file required).
DNH_INTEROP_API int32_t Stg_LoadItemData(const char *pathUtf8);

// itemType matches danmakufu::ItemType's own encoding (Common/StgItem.hpp) - not a small,
// contiguous enum (e.g. OneUp = -256*256), so the managed side mirrors the exact native values
// rather than remapping them. Mirrors Func_CreateItemA1 (StgStageScript.cpp) exactly, including
// its own pre-existing bug: ItemType::Bonus/ScoreText both fall through StgItemManager::
// CreateItem()'s switch to the StgItemObject_User branch instead of their own dedicated
// subclasses - not fixed here, out of scope for this pass.
DNH_INTEROP_API int32_t Stg_CreateItemA1(int32_t itemType, float x, float y, int64_t score);

// Custom-graphic item (StgItemObject_User) - imageId indexes the sheet loaded via
// Stg_LoadItemData, same relationship shots have to Stg_LoadEnemyShotData/idShot.
DNH_INTEROP_API int32_t Stg_CreateItemU1(int32_t imageId, float x, float y, int64_t score);

// A floating score popup (StgItemObject_ScoreText) - not collectible, fades and deletes itself
// after 30 frames (matches StgItemObject_ScoreText::Work(), Common/StgItem.cpp).
DNH_INTEROP_API int32_t Stg_CreateItemScore(int64_t score, float x, float y);

// --- Generic movement (any StgMoveObject handle - shots/items/enemies; Player drives its own
// movement from keyboard input instead, see StgHarness::tick()/WorkMinimal()) ---
// angleDegrees matches the old script API's own convention (0 = +X, increasing clockwise).
DNH_INTEROP_API void Stg_Object_SetSpeed(int32_t handle, double speed);
DNH_INTEROP_API void Stg_Object_SetDirectionAngle(int32_t handle, double angleDegrees);
DNH_INTEROP_API double Stg_Object_GetSpeed(int32_t handle);

// --- Enemy (ObjEnemy) ---
// isBoss selects StgEnemyBossObject vs plain StgEnemyObject (only affects typeObject_/cloning
// semantics - both use identical Work()/Intersect()/rendering). StgEnemyObject is a
// DxScriptSpriteObject2D, so Stg_Object_SetTexture/Stg_Sprite_SetSourceRect/SetDestRect all work
// on its handle too. life_ defaults to 0 (matches the native ctor) - call Stg_Enemy_SetLife
// right after creation. An enemy has no hitbox at all until Stg_Enemy_AddIntersectionCircle is
// called at least once (matches Func_ObjEnemy_AddIntersectionCircleA, StgStageScript.cpp) -
// without one it moves/renders but never collides with anything.
DNH_INTEROP_API int32_t Stg_CreateEnemy(int32_t isBoss);
DNH_INTEROP_API void Stg_Enemy_AddIntersectionCircle(int32_t handle, float offsetX, float offsetY, float radius);
DNH_INTEROP_API double Stg_Enemy_GetLife(int32_t handle);
DNH_INTEROP_API void Stg_Enemy_SetLife(int32_t handle, double life);
DNH_INTEROP_API void Stg_Enemy_AddLife(int32_t handle, double delta);
DNH_INTEROP_API double Stg_Enemy_GetLifeDelta(int32_t handle); // life_ delta since last frame (negative = took damage)
DNH_INTEROP_API void Stg_Enemy_SetAutoDelete(int32_t handle, int32_t enable);

//****************************************************************************
// Stage queries, movement patterns, enemy/player collision (plan M10 - what the ported sample scripts need)
//****************************************************************************
// Handle of the stage's player object, or -1 if none was created yet.
DNH_INTEROP_API int32_t Stg_GetPlayerObjectID();

// The STG frame rectangle (left, top, right, bottom) in screen pixels - out must hold 4 ints.
DNH_INTEROP_API void Stg_GetStgFrame(int32_t *out4);
DNH_INTEROP_API void Stg_SetStgFrame(int32_t left, int32_t top, int32_t right, int32_t bottom);

// Throws away everything a stage created - render objects, sounds, shots/enemies/items/the player - and starts the
// stage machinery afresh (what leaving a stage inside a package script needs; StageScene does the same on exit).
DNH_INTEROP_API void Stg_ResetStage();

// The stage's random generator seed (what a replay has to store and restore).
DNH_INTEROP_API uint32_t Stg_Rand_GetSeed();
DNH_INTEROP_API void Stg_Rand_SetSeed(uint32_t seed);

// Replay input: mode 1 records the stage's keys, 2 plays `frames` (count words) back instead of the keyboard, 0 stops.
// Stg_Replay_GetFrameCount / Stg_Replay_CopyFrames read a recording back (CopyFrames copies up to `capacity` words).
DNH_INTEROP_API void Stg_Replay_Start(int32_t mode, const uint32_t *frames, int32_t count);
DNH_INTEROP_API int32_t Stg_Replay_GetFrameCount();
DNH_INTEROP_API int32_t Stg_Replay_CopyFrames(uint32_t *out, int32_t capacity);
DNH_INTEROP_API int32_t Stg_Replay_IsExhausted();

// 1 if the handle no longer refers to a live object (deleted, never existed) - Obj_IsDeleted.
DNH_INTEROP_API int32_t Stg_Object_IsDeleted(int32_t handle);
DNH_INTEROP_API double Stg_Object_GetDirectionAngle(int32_t handle); // degrees

// Replay-safe random from the stage's RandProvider: Stg_Rand = real in [min, max], Stg_RandInt = integer in [min, max].
DNH_INTEROP_API double Stg_Rand(double min, double max);
DNH_INTEROP_API int32_t Stg_RandInt(int32_t min, int32_t max);

// ObjMove_SetDestAtFrame: moves the object to (x, y) over `frames` frames. lerpType = Math::Lerp::Type (0 = linear).
DNH_INTEROP_API void Stg_Move_SetDestAtFrame(int32_t handle, double x, double y, int32_t frames, int32_t lerpType);

// ObjMove_AddPatternA1: after `frame` frames, reset speed/accel and set (speed, angle).
DNH_INTEROP_API void Stg_Move_AddPatternA1(int32_t handle, int32_t frame, double speed, double angle);

// ObjMove_AddPatternA2..A5 in one call: after `frame` frames apply the given values. Pass StgMovePattern::NO_CHANGE
// (-0x1000000) for any value to leave it as is. shotDataId/relativeHandle: NO_CHANGE / -1 when unused.
DNH_INTEROP_API void Stg_Move_AddPattern(
  int32_t handle, int32_t frame, double speed, double angle, double accel, double maxSpeed, double angularVelocity,
  double angularAccel, double angularMax, int32_t shotDataId, int32_t relativeHandle
);

// ObjEnemy_SetIntersectionCircleToShot / ToPlayer - absolute coordinates, valid for THIS frame only (call every
// frame like the original); toShot is what player shots hit, toPlayer is the body-contact area.
DNH_INTEROP_API void Stg_Enemy_SetIntersectionCircleToShot(int32_t handle, float x, float y, float radius);
DNH_INTEROP_API void Stg_Enemy_SetIntersectionCircleToPlayer(int32_t handle, float x, float y, float radius);
DNH_INTEROP_API void Stg_Enemy_SetDamageRate(int32_t handle, double rateShot, double rateSpell);

// Score / graze / point counters of the stage (GetScore, AddScore, GetGraze ...).
DNH_INTEROP_API int64_t Stg_Info_GetScore();
DNH_INTEROP_API void Stg_Info_SetScore(int64_t value);
DNH_INTEROP_API void Stg_Info_AddScore(int64_t delta);
DNH_INTEROP_API int64_t Stg_Info_GetGraze();
DNH_INTEROP_API void Stg_Info_SetGraze(int64_t value);
DNH_INTEROP_API void Stg_Info_AddGraze(int64_t delta);
DNH_INTEROP_API int64_t Stg_Info_GetPoint();
DNH_INTEROP_API void Stg_Info_SetPoint(int64_t value);
DNH_INTEROP_API void Stg_Info_AddPoint(int64_t delta);

// ObjPlayer_AddIntersectionCircleA1: hit circle + graze circle (graze radius is rHit + rGraze, as in the original).
DNH_INTEROP_API void Stg_Player_AddIntersectionCircle(
  int32_t handle, float offsetX, float offsetY, float hitRadius, float grazeRadius
);

// CreatePlayerShotA1: a player-owned shot with damage and life (penetration) - uses the sheet from Stg_LoadPlayerShotData.
DNH_INTEROP_API int32_t Stg_CreatePlayerShotA1(
  float x, float y, double speed, double angle, double damage, double life, int32_t idShot
);

//****************************************************************************
// Pattern shots (ObjPatternShot) - a generator object in the stage's object space that fires whole
// patterns (fan / ring / arrow / ...) with per-shot transforms. All angles are degrees.
//****************************************************************************
// shotType: 0 = shot, 1 = loose laser, 2 = straight laser, 3 = curve laser.
// Returns the generator's handle (-1 on failure). Generators are deleted with Stg_Object_Delete.
DNH_INTEROP_API int32_t Stg_PatternShot_Create(int32_t ownerType);
DNH_INTEROP_API int32_t Stg_PatternShot_Clone(int32_t handle); // Obj_Clone: an independent copy of all settings
DNH_INTEROP_API void Stg_PatternShot_SetParent(int32_t handle, int32_t parentHandle);
DNH_INTEROP_API void Stg_PatternShot_SetPatternType(int32_t handle, int32_t patternType);
DNH_INTEROP_API void Stg_PatternShot_SetShotType(int32_t handle, int32_t shotType);
DNH_INTEROP_API void Stg_PatternShot_SetInitialBlend(int32_t handle, int32_t blendMode);
DNH_INTEROP_API void Stg_PatternShot_SetShotCount(int32_t handle, int32_t way, int32_t stack);
DNH_INTEROP_API void Stg_PatternShot_SetSpeed(int32_t handle, double baseSpeed, double argument);
DNH_INTEROP_API void Stg_PatternShot_SetAngle(int32_t handle, double baseAngle, double argument);
DNH_INTEROP_API void Stg_PatternShot_SetBasePoint(int32_t handle, float x, float y);
DNH_INTEROP_API void Stg_PatternShot_SetBasePointOffset(int32_t handle, float x, float y);
DNH_INTEROP_API void Stg_PatternShot_SetBasePointOffsetCircle(int32_t handle, float angle, float radius);
DNH_INTEROP_API void Stg_PatternShot_SetShootRadius(int32_t handle, float radius);
DNH_INTEROP_API void Stg_PatternShot_SetDelay(int32_t handle, int32_t delay);
DNH_INTEROP_API void Stg_PatternShot_SetGraphic(int32_t handle, int32_t shotDataId);
DNH_INTEROP_API void Stg_PatternShot_SetLaserParameter(int32_t handle, int32_t width, int32_t length);
// Transforms: `type` is StgShotPatternTransform::TRANSFORM_*, params up to 8 doubles.
DNH_INTEROP_API void Stg_PatternShot_AddTransform(int32_t handle, int32_t type, const double *params, int32_t count);
DNH_INTEROP_API void Stg_PatternShot_SetTransform(
  int32_t handle, int32_t slot, int32_t type, const double *params, int32_t count
);
// Fires the pattern; idsOut (capacity `capacity`) receives the created shots' handles. Returns how many were fired.
DNH_INTEROP_API int32_t Stg_PatternShot_Fire(int32_t handle, int32_t *idsOut, int32_t capacity);

//****************************************************************************
// Stage events (StgEvents.hpp)
//****************************************************************************
// Moves up to `capacity` pending events (oldest first) into `buffer`; returns how many. Call once per frame.
DNH_INTEROP_API int32_t Stg_DrainEvents(StgEvent *buffer, int32_t capacity);
