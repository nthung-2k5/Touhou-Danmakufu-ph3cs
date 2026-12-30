#pragma once

#include "Stage/StageWorld.hpp"
#include "Scripting/Interop/DxScriptInterop.hpp"

//****************************************************************************
// C-ABI shim for STG gameplay objects - the shot/enemy/item/player family driven by stage::StageWorld
// (Stage/StageWorld.hpp), NOT ScriptObjectRegistry (Scripting/Interop/DxScriptInterop.hpp) - a
// completely separate handle space, since these objects live in the stage's own stage::ObjectManager
// and stage::ShotManager, not the generic render-object registry. Same three-tier shape and
// DNH_INTEROP_API export convention as DxScriptInterop.hpp.
//
// Covers shots and lasers, the one player object, built-in and custom-graphic items, enemies
// (movement/life/collision only - attack patterns and death handling are left to the script,
// as in original Danmakufu), and the stage's event queue. Boss scenes live in managed code
// (script/stdlib/bossscene.lua).
//
// Errors: nothing here throws or raises a script error. A handle that is not (or no longer) an object, or no running stage, makes a
// call do nothing and return 0, -1 or an empty result; what is worth knowing (a bad file, a malformed description) goes to the log.
// The libraries on top turn that into null, nil, false or an exception.
//
// Safety: engine thread only, no function takes a lock. A string or buffer passed in is read or filled during the call and never kept.
// A handle is a number and owns nothing: the stage deletes its objects, whatever a script still holds.
//****************************************************************************

// Loads a shot-data sheet (a .toml file, read by Stage/SheetReader.hpp) - must be called at least once before Stg_Fire so idShot
// resolves to a real texture/hitbox. Returns 1 on success, 0 on failure (bad path or a mistake in the sheet, which is logged).
DNH_INTEROP_API int32_t Stg_LoadEnemyShotData(const char *pathUtf8);
DNH_INTEROP_API int32_t Stg_LoadPlayerShotData(const char *pathUtf8);

// --- Bullets as data (Stage/Fire.hpp): a style, a shape and a motion in one flat description, fired in one call ---
// Fires the description `spec` (see FireSpec::parse for its layout) from (x, y). Returns how many shots it made, up to `capacity`,
// and their handles in idsOut; 0 for a malformed description (logged) or no stage. Shots past the shot cap are not made.
DNH_INTEROP_API int32_t Stg_Fire(const double *spec, int32_t count, float x, float y, int32_t *idsOut, int32_t capacity);
// An emitter: fires `spec` from the object `sourceHandle` every `every` frames, `times` times (0 = until stopped), as long as the
// object exists. Its first fire is in this frame. Returns its id (> 0), or 0 for a malformed description, no stage or no object.
DNH_INTEROP_API int32_t Stg_Emitter_Create(const double *spec, int32_t count, int32_t sourceHandle, int32_t every, int32_t times);
DNH_INTEROP_API void Stg_Emitter_Stop(int32_t id);
// Sprite animation assets (Stage/Animation.hpp): attach one to a sprite object (enemy, player, 2D sprite), then set the values its
// rules read. Attach returns 0 if the file is missing or malformed (logged) or the object is not a 2D sprite.
DNH_INTEROP_API int32_t Stg_Animation_Attach(int32_t handle, const char *pathUtf8);
DNH_INTEROP_API void Stg_Animation_Detach(int32_t handle);
DNH_INTEROP_API void Stg_Animation_Set(int32_t handle, const char *name, double value);
// 1 if the object shows clip `name` now.
DNH_INTEROP_API int32_t Stg_Animation_IsPlaying(int32_t handle, const char *name);

// 1 while the emitter has fires left and its object exists
DNH_INTEROP_API int32_t Stg_Emitter_IsActive(int32_t id);

// --- Bullet programs (Stage/ProgramRunner.hpp): loaded once, given to fired bullets through the program section of a description ---
// Loads a program file (with the programs it names), or compiles program text: its id (>= 0), or -1 if it does not compile (the
// errors are logged). Loading the same file again gives the same id. Programs outlive stages.
DNH_INTEROP_API int32_t Stg_Program_Load(const char *pathUtf8);
DNH_INTEROP_API int32_t Stg_Program_Source(const char *sourceUtf8);
// The built-in program every bullet fired without one runs (the Motion presets: no hooks, the motion's changes kept)
DNH_INTEROP_API int32_t Stg_Program_MotionPreset();
// The errors of the last load or compile that failed, one per line (path:line:column: message): their length in bytes, and a copy
DNH_INTEROP_API int32_t Stg_Program_LastErrorsLength();
DNH_INTEROP_API int32_t Stg_Program_CopyLastErrors(uint8_t *out, int32_t capacity);
// The program a shot runs (the Motion preset's for a bullet fired without one), or -1
DNH_INTEROP_API int32_t Stg_Program_Of(int32_t handle);
// The manual tier: takeControl pauses a shot's program (its hooks stop; AGE and state are kept) so a script can drive it; release
// resumes the same program where it stopped. 1 if the shot has a program, else 0. Whether it is paused now.
DNH_INTEROP_API int32_t Stg_Program_TakeControl(int32_t handle);
DNH_INTEROP_API int32_t Stg_Program_Release(int32_t handle);
DNH_INTEROP_API int32_t Stg_Program_IsControlled(int32_t handle);
// Gives a shot a program from now on (its AGE and state start again): a laser program for a straight or loose laser, a motion
// program for any other shot (not a curvy laser). `section` is a description's program section: program, group (0 a new one),
// L, then L doubles of uniforms. 1 if it took, 0 if not (logged).
DNH_INTEROP_API int32_t Stg_Program_Bind(int32_t handle, const double *section, int32_t count);
// A style name programs may use (style "BALL_S_RED"), and the shot-data id it stands for
DNH_INTEROP_API void Stg_Program_DefineStyle(const char *name, int32_t shotDataId);
// A uniform of a program: its index (-1 if it has none of that name), how many numbers it holds and whether it is a group uniform
DNH_INTEROP_API int32_t Stg_Program_UniformIndex(int32_t program, const char *name);
DNH_INTEROP_API int32_t Stg_Program_UniformLanes(int32_t program, int32_t index);
DNH_INTEROP_API int32_t Stg_Program_UniformIsGroup(int32_t program, int32_t index);
// How many programmed bullets are alive, and how many emits the limits or the shot cap dropped so far (this stage)
DNH_INTEROP_API int32_t Stg_Program_BulletCount();
DNH_INTEROP_API int32_t Stg_Program_DroppedEmits();
// Groups: one handle steers the group uniforms of every bullet fired into it. 0 when there is no stage.
DNH_INTEROP_API int32_t Stg_ProgramGroup_Create();
// Sets a group uniform by name (1 to 3 numbers), for every program its bullets run, from the next hook on
DNH_INTEROP_API void Stg_ProgramGroup_Set(int32_t group, const char *name, const double *values, int32_t count);
// The numbers last set, in `out`; returns how many (0 if never set)
DNH_INTEROP_API int32_t Stg_ProgramGroup_Get(int32_t group, const char *name, double *out, int32_t capacity);
// Deletes the group's bullets (with the delete effect when `effect` is 1); returns how many
DNH_INTEROP_API int32_t Stg_ProgramGroup_DeleteBullets(int32_t group, int32_t effect);
DNH_INTEROP_API int32_t Stg_ProgramGroup_Count(int32_t group);

// --- Lasers (stage::LaserObject family - genuinely different native classes from stage::NormalShotObject,
// not just argument variations) ---
// stage::LooseLaserObject: grows from a fixed origin point as it travels, tail lagging behind the
// head (the classic "conveyor belt" laser). CreateLooseLaserA1.
DNH_INTEROP_API int32_t Stg_CreateLooseLaserA1(
  float x, float y, float speed, float angle, int32_t length, int32_t width, int32_t idShot, int32_t delay,
  int32_t ownerType
);

// stage::StraightLaserObject: a fixed-direction ray from (x, y) that appears after `delay` frames and
// auto-deletes after deleteFrame frames (0 = never) - the classic "telegraphed beam" laser.
// CreateStraightLaserA1.
DNH_INTEROP_API int32_t Stg_CreateStraightLaserA1(
  float x, float y, float angle, int32_t length, int32_t width, int32_t deleteFrame, int32_t idShot, int32_t delay,
  int32_t ownerType
);

// stage::CurveLaserObject: a trail of connected nodes following the object's own path as it moves
// (the classic "snake" laser). CreateCurveLaserA1.
DNH_INTEROP_API int32_t Stg_CreateCurveLaserA1(
  float x, float y, float speed, float angle, int32_t length, int32_t width, int32_t idShot, int32_t delay,
  int32_t ownerType
);

DNH_INTEROP_API void Stg_Object_Delete(int32_t handle);
DNH_INTEROP_API float Stg_Object_GetX(int32_t handle);
DNH_INTEROP_API float Stg_Object_GetY(int32_t handle);
// Repositions an already-created object (teleport, homing correction, etc.) - every stage::MoveObject
// subclass's SetX/SetY override keeps its own movement-space position field in sync with this.
DNH_INTEROP_API void Stg_Object_SetX(int32_t handle, float x);
DNH_INTEROP_API void Stg_Object_SetY(int32_t handle, float y);

// Total live shots across both owner types - lets a script self-limit spawn rate against
// stage::ShotManager::SHOT_MAX without needing its own bookkeeping.
DNH_INTEROP_API int32_t Stg_GetShotCountAll();

// Bomb/bullet-cancel effect - mirrors stage::ShotManager::DeleteInCircle (Stage/Shot.hpp)
// exactly. typeDelete: 0=All,1=Shot(-only, keeps lasers),2=Child. typeTo: 0=Immediate,
// 1=Fade,2=ConvertToItem. ownerType: 0=Player,1=Enemy,2=(both - stage::ShotObject::OWNER_NULL).
// hasRadius=0 clears the whole delete-clip region (radius/cx/cy ignored), matching the native
// Option<int> radius parameter's "not provided" case.
DNH_INTEROP_API void Stg_DeleteShotInCircle(
  int32_t typeDelete, int32_t typeTo, int32_t ownerType, float cx, float cy, float radius, int32_t hasRadius
);

// Generic (any stage object handle) - same as DxScriptInterop.hpp's Dnh_Object_SetTexture
// (dynamic_cast to script::PrimitiveObject), just resolved through the stage's stage::ObjectManager
// instead of ScriptObjectRegistry.
DNH_INTEROP_API void Stg_Object_SetTexture(int32_t handle, const char *pathUtf8);
// How a stage object is drawn, the counterparts of Dnh_Object_SetAlpha/SetColor/SetVisible/SetBlendMode for the objects of the
// stage (enemies, shots, items, the player), which the Dnh_Object_* functions cannot reach: they live in the stage's own object
// manager, not in the script object registry.
DNH_INTEROP_API void Stg_Object_SetAlpha(int32_t handle, int32_t alpha);
DNH_INTEROP_API void Stg_Object_SetColor(int32_t handle, int32_t r, int32_t g, int32_t b);
DNH_INTEROP_API void Stg_Object_SetVisible(int32_t handle, int32_t visible);
DNH_INTEROP_API void Stg_Object_SetScale(int32_t handle, float x, float y);
DNH_INTEROP_API void Stg_Object_SetAngleZ(int32_t handle, float degrees);
// What those set, read back: fills out with alpha, red, green, blue (0-255), scale x, scale y and the angle about Z in degrees, and
// returns 1; 0 (out untouched) when there is no such object.
DNH_INTEROP_API int32_t Stg_Object_GetLooks(int32_t handle, double *out);
// ObjShot_SetIntersectionEnable: whether a shot can hit anything (a shot that fades in is harmless until it is solid).
DNH_INTEROP_API void Stg_Shot_SetIntersectionEnable(int32_t handle, int32_t enable);
// ObjShot_SetDeleteFrame: the shot is deleted once this many frames have passed (after its delay).
DNH_INTEROP_API void Stg_Shot_SetDeleteFrame(int32_t handle, int32_t frame);
// ObjStLaser_SetSource: whether a straight laser draws the round bullet at its start (on by default).
DNH_INTEROP_API void Stg_Laser_SetSourceEnable(int32_t handle, int32_t enable);
DNH_INTEROP_API void Stg_Object_SetBlendMode(int32_t handle, int32_t mode); // danmakufu::BlendMode

// --- Player (ObjPlayer) ---
// Creates the stage's one player object (stage::ObjectManager::CreatePlayerObject()) -
// stage::PlayerObject is a script::SpriteObject2D, so Stg_Object_SetTexture/Stg_Sprite_SetSourceRect/
// Stg_Sprite_SetDestRect below all work on its handle too, same as any other sprite-backed
// object. Movement (arrow keys + slow-move) happens automatically every stage::StageWorld::tick() via
// stage::StageController::Work() - Input::instance()'s key state, no interop call needed.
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
// The same with a rectangle (about x, y; width runs along angle, in degrees; corners rounded by cornerRadius within that
// size) or a capsule (everything within radius of the segment). A shape with no area is not added.
DNH_INTEROP_API void Stg_Spell_SetIntersectionRect(
  int32_t handle, float x, float y, float width, float height, float angle, float cornerRadius
);
DNH_INTEROP_API void Stg_Spell_SetIntersectionCapsule(int32_t handle, float x1, float y1, float x2, float y2, float radius);

// The enemy hit position closest to (x, y) (GetEnemyIntersectionPosition): 1 and out2 = x, y, or 0 if there is none.
DNH_INTEROP_API int32_t Stg_GetEnemyIntersectionPosition(float x, float y, float *out2);

// GetShotIdInCircleA1/A2: the handles of the shots of an owner (0 player, 1 enemy, 2 both - ShotOwner) inside a circle; returns how
// many were written to out (at most max).
DNH_INTEROP_API int32_t Stg_GetShotIdInCircle(int32_t owner, float x, float y, float radius, int32_t *out, int32_t max);

// GetEnemyIntersectionPosition(x, y, count): up to `count` enemy hit areas, nearest first, as x, y pairs in out (2 * count floats);
// returns how many were found.
DNH_INTEROP_API int32_t Stg_GetEnemyIntersectionPositions(float x, float y, int32_t count, float *out);

// Shifts everything drawn inside the stage frame by (x, y) pixels (the bomb screen shake); 0, 0 undoes it.
DNH_INTEROP_API void Stg_SetWorldShake(float x, float y);

// The hitbox display: draws every hit area the collision checks test, over the stage (--show-hitboxes starts a stage with it on).
DNH_INTEROP_API void Stg_SetHitboxDisplay(int32_t enable);
DNH_INTEROP_API int32_t Stg_GetHitboxDisplay();

// The world-layer render priorities of new enemy/player shots and new items (defaults 50 and 40); the player has 30, enemies 40
// (SetShotRenderPriority / SetItemRenderPriority). Affects what is created afterwards.
DNH_INTEROP_API void Stg_SetShotRenderPriorities(int32_t shot, int32_t item);

// SetShotAutoDeleteClip: how far outside the playfield a shot may go before it is deleted (the default is 64 on every side).
DNH_INTEROP_API void Stg_SetShotAutoDeleteClip(int32_t left, int32_t top, int32_t right, int32_t bottom);
// How many player shots touched an enemy since the last call (the count of ObjCol_IsIntersected over the player's shots).
DNH_INTEROP_API int32_t Stg_TakePlayerShotHits();
DNH_INTEROP_API void Stg_SetPaused(int32_t paused);
DNH_INTEROP_API int32_t Stg_GetPaused();
DNH_INTEROP_API int32_t Stg_Player_GetState(int32_t handle); // stage::PlayerObject::STATE_NORMAL/HIT/DOWN/END
// A continue: the player gets `life` lives and, if it was out, comes back as after any lost life (with the PlayerRebirth event).
// 0 when there is no such player.
DNH_INTEROP_API int32_t Stg_Player_Continue(int32_t handle, double life);
DNH_INTEROP_API void Stg_Player_SetInvincibilityFrame(int32_t handle, int32_t frame);

// Raw virtual-key state (Core/Types.hpp's KeyState: 0=Free,1=Push,2=Pull,3=Hold), so a player
// script can implement its own shot-firing/spell-timing logic. key matches VirtualKey's own
// ordering (Core/Types.hpp): 0=Left,1=Right,2=Up,3=Down,4=Ok,5=Cancel,6=Shot,7=Bomb,8=SlowMove,
// 9=User1,10=User2,11=Pause.
DNH_INTEROP_API int32_t Stg_Input_GetVirtualKeyState(int32_t key);

// --- Item (ObjItem) ---
// Loads an item-data sheet (a .toml file, like the shot data) - needed before Stg_CreateItemU1; the engine loads the one of the
// built-in types itself.
DNH_INTEROP_API int32_t Stg_LoadItemData(const char *pathUtf8);

// itemType matches danmakufu::stage::ItemType's own encoding (Stage/Item.hpp) - not a small,
// contiguous enum (e.g. OneUp = -256*256), so the managed side mirrors the exact native values
// rather than remapping them. How each looks, moves and scores is in game/resource/stg/DefaultItems.toml.
// stage::ItemType::ScoreText makes an item without a picture, as in the original (Stg_CreateItemScore makes the number).
DNH_INTEROP_API int32_t Stg_CreateItemA1(int32_t itemType, float x, float y, int64_t score);

// Custom-graphic item - imageId indexes the sheet loaded via
// Stg_LoadItemData, same relationship shots have to Stg_LoadEnemyShotData/idShot.
DNH_INTEROP_API int32_t Stg_CreateItemU1(int32_t imageId, float x, float y, int64_t score);

// CreateItemU2: a custom item that first moves to (destX, destY) and then falls.
DNH_INTEROP_API int32_t Stg_CreateItemU2(
  int32_t imageId, float x, float y, float destX, float destY, int64_t score
);

// ObjItem_SetRenderScoreEnable: whether collecting the item shows its score as a floating number (on by default; a score of 0
// shows "0").
DNH_INTEROP_API void Stg_Item_SetRenderScoreEnable(int32_t handle, int32_t enable);

// SetDefaultBonusItemEnable: whether a shot that is cleared into an item makes the engine's own bonus item (off: the script
// makes its own on the shot-deleted event).
DNH_INTEROP_API void Stg_SetDefaultBonusItemEnable(int32_t enable);

// Which item a shot that is cleared into an item leaves from now on: a block of a loaded item sheet, or a built-in stage::ItemType (Bonus at
// first). 1 if there is such an item, 0 (and no change) if not or if no stage is active.
DNH_INTEROP_API int32_t Stg_SetBonusItem(int32_t id);

// An item's drawing: uniform scale, spin (degrees, around its own centre), and ITEM_MOVE_TOPLAYER.
DNH_INTEROP_API void Stg_Item_SetScale(int32_t handle, float scale);
DNH_INTEROP_API void Stg_Item_SetAngleZ(int32_t handle, float degrees);
DNH_INTEROP_API void Stg_Item_MoveToPlayer(int32_t handle);

// A floating score popup (stage::ScoreTextItem) - not collectible, fades and deletes itself
// after 30 frames (matches stage::ScoreTextItem::Work(), Stage/Item.cpp).
DNH_INTEROP_API int32_t Stg_CreateItemScore(int64_t score, float x, float y);

// --- Generic movement (any stage::MoveObject handle - shots/items/enemies; Player drives its own
// movement from keyboard input instead, see stage::StageWorld::tick()) ---
// angleDegrees matches the old script API's own convention (0 = +X, increasing clockwise).
// Obj_GetType (a TypeObject: see Enums.ObjectType) and Obj_GetExistFrame (the frames the object has lived) of a stage object.
DNH_INTEROP_API int32_t Stg_Object_GetType(int32_t handle);
DNH_INTEROP_API int32_t Stg_Object_GetExistFrame(int32_t handle);
DNH_INTEROP_API void Stg_Object_SetSpeed(int32_t handle, double speed);
DNH_INTEROP_API void Stg_Object_SetDirectionAngle(int32_t handle, double angleDegrees);
DNH_INTEROP_API double Stg_Object_GetSpeed(int32_t handle);

// --- Enemy (ObjEnemy) ---
// isBoss selects stage::EnemyBossObject vs plain stage::EnemyObject (only affects typeObject_/cloning
// semantics - both use identical Work()/Intersect()/rendering). stage::EnemyObject is a
// script::SpriteObject2D, so Stg_Object_SetTexture/Stg_Sprite_SetSourceRect/SetDestRect all work
// on its handle too. life_ defaults to 0 (matches the native ctor) - call Stg_Enemy_SetLife
// right after creation. An enemy has no hitbox at all until a Stg_Enemy_AddCollider* call
// gives it one - without one it moves/renders but never collides with anything.
DNH_INTEROP_API int32_t Stg_CreateEnemy(int32_t isBoss);
// Hit areas that follow the enemy and meet only one side: `route` 0 = both, 1 = the
// player's shots and spells only (a hurtbox), 2 = the player only (the body). Offsets from the enemy's position. They
// are registered after the enemy moved, so they sit where it is drawn this frame.
DNH_INTEROP_API void Stg_Enemy_AddColliderCircle(int32_t handle, int32_t route, float offsetX, float offsetY, float radius);
DNH_INTEROP_API void Stg_Enemy_AddColliderRect(
  int32_t handle, int32_t route, float offsetX, float offsetY, float width, float height, float angle, float cornerRadius
);
DNH_INTEROP_API void Stg_Enemy_AddColliderCapsule(
  int32_t handle, int32_t route, float x1, float y1, float x2, float y2, float radius
);
// Removes every hit area added with the AddIntersection and AddCollider functions (not the ones set for this frame only).
DNH_INTEROP_API void Stg_Enemy_ClearColliders(int32_t handle);
DNH_INTEROP_API double Stg_Enemy_GetLife(int32_t handle);
DNH_INTEROP_API void Stg_Enemy_SetLife(int32_t handle, double life);
DNH_INTEROP_API void Stg_Enemy_AddLife(int32_t handle, double delta);
DNH_INTEROP_API double Stg_Enemy_GetLifeDelta(int32_t handle); // the life lost in the previous frame (positive after damage)
DNH_INTEROP_API void Stg_Enemy_SetAutoDelete(int32_t handle, int32_t enable);

//****************************************************************************
// Stage queries, movement patterns, enemy/player collision
//****************************************************************************
// Handle of the stage's player object, or -1 if none was created yet.
DNH_INTEROP_API int32_t Stg_GetPlayerObjectID();

// The STG frame rectangle (left, top, right, bottom) in screen pixels - out must hold 4 ints.
DNH_INTEROP_API void Stg_GetStgFrame(int32_t *out4);
DNH_INTEROP_API void Stg_SetStgFrame(int32_t left, int32_t top, int32_t right, int32_t bottom);

// Throws away everything a stage created - render objects, sound objects, shots/enemies/items/the player - and starts the
// stage machinery afresh (what leaving a stage inside a package script needs). Preloaded files stay; StageScene, on exit, lets go
// of the preloaded sounds too.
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
// The bullet programs a recording ran (one "<hash> <path>" a line), kept with each stage of a replay; and the check before one plays
// back: 1 if it may, 0 if a program file changed since (logged and shown; --replay-ignore-program-hash plays it anyway). `hasRecord`
// 0 is a replay older than programs (nothing to check). `stage` names the stage in the message.
DNH_INTEROP_API int32_t Stg_Replay_ProgramRecordLength();
DNH_INTEROP_API int32_t Stg_Replay_CopyProgramRecord(uint8_t *out, int32_t capacity);
DNH_INTEROP_API int32_t Stg_Replay_CheckPrograms(const uint8_t *record, int32_t count, int32_t hasRecord, const char *stage);

// 1 if the handle no longer refers to a live object (deleted, never existed) - Obj_IsDeleted.
DNH_INTEROP_API int32_t Stg_Object_IsDeleted(int32_t handle);
DNH_INTEROP_API double Stg_Object_GetDirectionAngle(int32_t handle); // degrees

// Replay-safe random from the stage's RandProvider: Stg_Rand = real in [min, max], Stg_RandInt = integer in [min, max].
DNH_INTEROP_API double Stg_Rand(double min, double max);
DNH_INTEROP_API int32_t Stg_RandInt(int32_t min, int32_t max);

// ObjMove_SetDestAtFrame: moves the object to (x, y) over `frames` frames. lerpType = Math::Lerp::Type (0 = linear).
DNH_INTEROP_API void Stg_Move_SetDestAtFrame(int32_t handle, double x, double y, int32_t frames, int32_t lerpType);

// ObjMove_SetAcceleration / SetMaxSpeed / SetAngularVelocity / SetAngularAcceleration / SetAngularMaxVelocity: change the pattern the
// object moves by now (a different kind of movement is turned into the kind that has the value, keeping the motion). The angular ones
// take degrees.
DNH_INTEROP_API void Stg_Move_SetAcceleration(int32_t handle, double acceleration);
DNH_INTEROP_API void Stg_Move_SetMaxSpeed(int32_t handle, double maxSpeed);
DNH_INTEROP_API void Stg_Move_SetAngularVelocity(int32_t handle, double degrees);
DNH_INTEROP_API void Stg_Move_SetAngularAcceleration(int32_t handle, double degrees);
DNH_INTEROP_API void Stg_Move_SetAngularMaxVelocity(int32_t handle, double degrees);
// ObjMove_SetSpeedX / SetSpeedY / SetSpeedXY and GetSpeedX / GetSpeedY: the velocity along the axes.
DNH_INTEROP_API void Stg_Move_SetSpeedX(int32_t handle, double speedX);
DNH_INTEROP_API void Stg_Move_SetSpeedY(int32_t handle, double speedY);
DNH_INTEROP_API void Stg_Move_SetSpeedXY(int32_t handle, double speedX, double speedY);
DNH_INTEROP_API double Stg_Move_GetSpeedX(int32_t handle);
DNH_INTEROP_API double Stg_Move_GetSpeedY(int32_t handle);
// ObjMove_SetDestAtSpeed (go to (x, y) at this speed) and SetDestAtWeight (go to (x, y), slowing down as it gets there: `weight` is
// how quickly, `maxSpeed` the top speed).
DNH_INTEROP_API void Stg_Move_SetDestAtSpeed(int32_t handle, double x, double y, double speed);
DNH_INTEROP_API void Stg_Move_SetDestAtWeight(int32_t handle, double x, double y, double weight, double maxSpeed);
// A motion (the motion part of a bullet description, see Stg_Fire) for any stage object, in place of how it moved and of the changes
// it still had coming: the start applies now, each change that many frames from now. Returns 1, or 0 for a malformed motion (logged)
// or no object.
DNH_INTEROP_API int32_t Stg_Move_SetMotion(int32_t handle, const double *motion, int32_t count);
// ObjMove_SetProcessMovement / GetProcessMovement (false: the object does not move by itself at all).
DNH_INTEROP_API void Stg_Move_SetProcessMovement(int32_t handle, int32_t enable);
DNH_INTEROP_API int32_t Stg_Move_GetProcessMovement(int32_t handle);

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

// ObjPlayer_ClearIntersection: removes the hit and graze circles, ready for new ones.
DNH_INTEROP_API void Stg_Player_ClearIntersection(int32_t handle);

// SetPlayerRebirthFrame: how many frames the deathbomb window lasts after a hit.
DNH_INTEROP_API void Stg_Player_SetRebirthFrame(int32_t handle, int32_t frame);
// GetPlayerRebirthFrame: the length of the window now.
DNH_INTEROP_API int32_t Stg_Player_GetRebirthFrame(int32_t handle);

// SetPlayerAutoItemCollectY: items fly to the player while it is at or above this height (a very low value switches it off).
DNH_INTEROP_API void Stg_Player_SetItemCollectY(int32_t handle, int32_t y);

// ObjCol_IsIntersected for a player shot: how many frames it has touched an enemy so far (compare with the last answer).
// A frame a slowed stage skips (StartSlow): the stage does not advance, but the player's input is still read, unlike a pause.
DNH_INTEROP_API void Stg_SetSlowSkip(int32_t skip);

// GetCurrentFps: the frames per second the game is really running at (rounded).
DNH_INTEROP_API int32_t Stg_GetCurrentFps();
// GetCurrentRenderFps: the frames per second drawn (rounded); IsEngineFastMode: the fast-forward key is held.
DNH_INTEROP_API int32_t Stg_GetCurrentRenderFps();
DNH_INTEROP_API int32_t Stg_IsFastMode();
// GetStageTimeF: the frames the stage has run (one per update, whatever the speed of the game).
DNH_INTEROP_API int32_t Stg_GetStageFrame();

DNH_INTEROP_API int32_t Stg_Shot_GetHitCount(int32_t handle);

// ObjShot_GetImageID: the shot-data id (the graphic) the shot was made with; 0 when it is not a shot.
DNH_INTEROP_API int32_t Stg_Shot_GetImageId(int32_t handle);

// ObjShot_SetIntersectionCircleA1 / A2 for a shot: its own hit circle (offset and radius) instead of the one of its graphic.
DNH_INTEROP_API void Stg_Shot_SetIntersectionCircle(int32_t handle, float offsetX, float offsetY, float radius, int32_t add);
// A rectangle or capsule of the shot's own, offsets in the stage from the shot (they do not turn with it). As with circles,
// add = 0 replaces every hit area the script gave before, and any of these replaces the graphic's.
DNH_INTEROP_API void Stg_Shot_SetIntersectionRect(
  int32_t handle, float offsetX, float offsetY, float width, float height, float angle, float cornerRadius, int32_t add
);
DNH_INTEROP_API void Stg_Shot_SetIntersectionCapsule(
  int32_t handle, float x1, float y1, float x2, float y2, float radius, int32_t add
);
// ObjShot_SetSpellResist, SetEraseShot (it clears enemy shots it touches), SetAutoDelete (it leaves with the playfield), SetDamage
// and the penetration (life: how many hits it survives).
DNH_INTEROP_API void Stg_Shot_SetSpellResist(int32_t handle, int32_t enable);
DNH_INTEROP_API void Stg_Shot_SetEraseShot(int32_t handle, int32_t enable);
DNH_INTEROP_API void Stg_Shot_SetAutoDelete(int32_t handle, int32_t enable);
DNH_INTEROP_API void Stg_Shot_SetDamage(int32_t handle, double damage);
DNH_INTEROP_API void Stg_Shot_SetPenetration(int32_t handle, double life);

// ObjShot_GetPenetration / IsSpellResist / GetIntersectionEnable: what the setters above and Stg_Shot_SetIntersectionEnable put there.
DNH_INTEROP_API double Stg_Shot_GetDamage(int32_t handle);
DNH_INTEROP_API double Stg_Shot_GetPenetration(int32_t handle);
DNH_INTEROP_API int32_t Stg_Shot_IsSpellResist(int32_t handle);
DNH_INTEROP_API int32_t Stg_Shot_GetIntersectionEnable(int32_t handle);

// ObjShot_SetDelay / GetDelay: the frames the shot spends in its spawn animation, before it moves and can hurt.
DNH_INTEROP_API void Stg_Shot_SetDelay(int32_t handle, int32_t frames);
DNH_INTEROP_API int32_t Stg_Shot_GetDelay(int32_t handle);
// ObjShot_SetGraphic (the shot-data id) and SetOwnerType (0 the player, 1 the enemy).
DNH_INTEROP_API void Stg_Shot_SetGraphic(int32_t handle, int32_t shotDataId);
DNH_INTEROP_API void Stg_Shot_SetOwnerType(int32_t handle, int32_t owner);
// ObjShot_FadeDelete (starts the fade-out), ToItem (turns the shot into an item), SetFrameDeleteType (what the delete frame does:
// 0 deletes at once, 1 fades, 2 turns into an item).
DNH_INTEROP_API void Stg_Shot_FadeDelete(int32_t handle);
DNH_INTEROP_API void Stg_Shot_ToItem(int32_t handle);
DNH_INTEROP_API void Stg_Shot_SetFrameDeleteType(int32_t handle, int32_t effect);
// ObjShot_SetSpellFactor, SetItemChange (whether clearing the shot may leave an item), SetPositionRounding (draw at whole pixels),
// SetAngleRounding (draw angles in steps of this many degrees; 0 = off), SetPenetrateShotEnable (a player shot also loses life
// against enemy shots), SetFixedAngle (the picture does not turn with the heading) and SetSpinAngularVelocity (the picture turns
// by this many degrees a frame).
DNH_INTEROP_API void Stg_Shot_SetSpellFactor(int32_t handle, int32_t enable);
DNH_INTEROP_API void Stg_Shot_SetItemChange(int32_t handle, int32_t enable);
DNH_INTEROP_API void Stg_Shot_SetPositionRounding(int32_t handle, int32_t enable);
DNH_INTEROP_API void Stg_Shot_SetAngleRounding(int32_t handle, double degrees);
DNH_INTEROP_API void Stg_Shot_SetPenetrateShotEnable(int32_t handle, int32_t enable);
DNH_INTEROP_API void Stg_Shot_SetFixedAngle(int32_t handle, int32_t enable);
DNH_INTEROP_API void Stg_Shot_SetSpinAngularVelocity(int32_t handle, double degreesPerFrame);
// ObjShot_SetIntersectionScaleX / Y / XY: stretches the hit circles of the shot.
DNH_INTEROP_API void Stg_Shot_SetHitboxScale(int32_t handle, float x, float y);
// ObjShot_SetGrazeInvalidFrame (frames the shot cannot be grazed again after a graze), SetGrazeFrame (frames left before it can
// be grazed), IsValidGraze and SetEnemyIntersectionInvalidFrame (frames an enemy it hit cannot be hit again).
DNH_INTEROP_API void Stg_Shot_SetGrazeInvalidFrame(int32_t handle, int32_t frames);
DNH_INTEROP_API void Stg_Shot_SetGrazeFrame(int32_t handle, int32_t frames);
DNH_INTEROP_API int32_t Stg_Shot_IsValidGraze(int32_t handle);
DNH_INTEROP_API void Stg_Shot_SetEnemyIntersectionInvalidFrame(int32_t handle, int32_t frames);
// The spawn animation: ObjShot_SetDelayMotionEnable (the shot already moves during it), SetDelayAngularVelocity (degrees a frame),
// SetDelayGraphic (shot-data id), SetDelayBlendType, SetDelayScaleParameter and SetDelayAlphaParameter (end, start and rate),
// SetDelayMode (the style, then the easing of the scale and of the alpha), SetDelayColor (an ARGB colour), SetDelayColoringEnable
// and SetDelayScalingEnable.
DNH_INTEROP_API void Stg_Shot_SetDelayMotionEnable(int32_t handle, int32_t enable);
DNH_INTEROP_API void Stg_Shot_SetDelayAngularVelocity(int32_t handle, double degreesPerFrame);
DNH_INTEROP_API void Stg_Shot_SetDelayGraphic(int32_t handle, int32_t shotDataId);
DNH_INTEROP_API void Stg_Shot_SetDelayBlend(int32_t handle, int32_t blendMode);
DNH_INTEROP_API void Stg_Shot_SetDelayScale(int32_t handle, float endValue, float startValue, float rate);
DNH_INTEROP_API void Stg_Shot_SetDelayAlpha(int32_t handle, float endValue, float startValue, float rate);
DNH_INTEROP_API void Stg_Shot_SetDelayMode(int32_t handle, int32_t mode, int32_t scaleEasing, int32_t alphaEasing);
DNH_INTEROP_API void Stg_Shot_SetDelayColor(int32_t handle, uint32_t argb);
DNH_INTEROP_API void Stg_Shot_SetDelayColoring(int32_t handle, int32_t enable);
DNH_INTEROP_API void Stg_Shot_SetDelayScaling(int32_t handle, int32_t enable);

// SetPlayerClip: the rectangle the player stays in; SetPlayerRebirthLossFrame: frames of the deathbomb window lost for every hit.
DNH_INTEROP_API void Stg_Player_SetClip(int32_t handle, int32_t left, int32_t top, int32_t right, int32_t bottom);
DNH_INTEROP_API void Stg_Player_SetRebirthLossFrame(int32_t handle, int32_t frame);

// ObjLaser_SetLength / SetRenderWidth / SetIntersectionWidth / SetInvalidLength(0, 0) and ObjStLaser_SetAngle for a laser shot.
DNH_INTEROP_API void Stg_Laser_Configure(int32_t handle, int32_t length, int32_t renderWidth, int32_t hitWidth, double angleDegrees);

// ObjCol_IsIntersected / GetIntersectedCount: whether (and how many times) the object was touched last frame. The object is a shot, an
// enemy, the player or a bomb.
DNH_INTEROP_API int32_t Stg_Col_IsIntersected(int32_t handle);
DNH_INTEROP_API int32_t Stg_Col_GetIntersectedCount(int32_t handle);
// ObjCol_GetListOfIntersectedEnemyID / GetListOfIntersectedShotID (the shots of `owner`: 0 the player's, 1 the enemy's): what touched the
// object last frame; each returns how many were written to out (at most max).
DNH_INTEROP_API int32_t Stg_Col_GetIntersectedEnemies(int32_t handle, int32_t *out, int32_t max);
DNH_INTEROP_API int32_t Stg_Col_GetIntersectedShots(int32_t handle, int32_t owner, int32_t *out, int32_t max);
// IsIntersected_Obj_Obj (touching anywhere) and IsIntersected_Obj_Obj_All (`all` is not 0: every hit area of both takes part): whether
// the hit areas of two objects overlap right now.
DNH_INTEROP_API int32_t Stg_Col_AreIntersecting(int32_t handleA, int32_t handleB, int32_t all);

// ObjCrLaser_*: the nodes of a curve laser, by their place from the head (0 = the newest). The nodes change every frame, so an index
// is good for the frame it was looked up in. A node is a point (x, y), the heading the laser had there (degrees), a width factor and
// an ARGB colour. GetNode fills out with x, y, heading, width factor and colour and returns 1, or 0 when there is no such node.
DNH_INTEROP_API int32_t Stg_CrLaser_GetNodeCount(int32_t handle);
DNH_INTEROP_API int32_t Stg_CrLaser_GetNode(int32_t handle, int32_t index, double *out);
DNH_INTEROP_API void Stg_CrLaser_SetNode(int32_t handle, int32_t index, float x, float y, double heading, uint32_t color, float widthFactor);
DNH_INTEROP_API void Stg_CrLaser_SetNodePosition(int32_t handle, int32_t index, float x, float y);
DNH_INTEROP_API void Stg_CrLaser_SetNodeAngle(int32_t handle, int32_t index, double heading);
DNH_INTEROP_API void Stg_CrLaser_SetNodeWidthFactor(int32_t handle, int32_t index, float widthFactor);
DNH_INTEROP_API void Stg_CrLaser_SetNodeColor(int32_t handle, int32_t index, uint32_t color);
// ObjCrLaser_AddNode: a new head node. SetTipDecrement (how much of the tail's width is shaved off) and SetTipCapping.
DNH_INTEROP_API void Stg_CrLaser_AddNode(int32_t handle, float x, float y, double heading, uint32_t color, float widthFactor);
DNH_INTEROP_API void Stg_CrLaser_SetTipDecrement(int32_t handle, float decrement);
DNH_INTEROP_API void Stg_CrLaser_SetTipCapping(int32_t handle, int32_t enable);

// SetPlayerSpeed: the walking speed and the speed while the slow key is held.
DNH_INTEROP_API void Stg_Player_SetSpeed(int32_t handle, double fast, double slow);

// SetForbidPlayerShot / SetForbidPlayerSpell, and whether the player may shoot or bomb right now (IsPermitPlayerShot / Spell: not
// forbidden and in play; for a bomb, the deathbomb window counts too), IsPlayerLastSpellWait (the player has been hit and a bomb may
// still save them) and IsPlayerSpellActive.
DNH_INTEROP_API void Stg_Player_SetForbidShot(int32_t handle, int32_t forbid);
DNH_INTEROP_API void Stg_Player_SetForbidSpell(int32_t handle, int32_t forbid);
DNH_INTEROP_API int32_t Stg_Player_IsPermitShot(int32_t handle);
DNH_INTEROP_API int32_t Stg_Player_IsPermitSpell(int32_t handle);
DNH_INTEROP_API int32_t Stg_Player_IsWaitLastSpell(int32_t handle);
DNH_INTEROP_API int32_t Stg_Player_IsSpellActive(int32_t handle);
// A bomb called by the script, as if the bomb key had been pressed: uses up one from the stock and starts the spell (the PlayerSpell
// event). 1 if it was called, 0 if not (no such player, bombing forbidden, not in play, a spell already active, or no bomb left).
DNH_INTEROP_API int32_t Stg_Player_CallSpell(int32_t handle);
// SetPlayerItemScope (the radius within which the player picks items up), SetPlayerInvincibleGraze (grazing while invincible),
// SetPlayerIntersectionEraseShot (a hit clears the shot that did it), SetPlayerStateEndEnable (the player may reach the End state)
// and SetPlayerShootdownEventEnable (a hit sends the shoot-down event).
DNH_INTEROP_API void Stg_Player_SetItemScope(int32_t handle, double radius);
DNH_INTEROP_API void Stg_Player_SetInvincibleGraze(int32_t handle, int32_t enable);
DNH_INTEROP_API void Stg_Player_SetEraseShotOnHit(int32_t handle, int32_t enable);
DNH_INTEROP_API void Stg_Player_SetStateEndEnable(int32_t handle, int32_t enable);
DNH_INTEROP_API void Stg_Player_SetShootdownEventEnable(int32_t handle, int32_t enable);
// SetPlayerRebirthPosition (where the player comes back), KillPlayer (a hit by nothing) and SetPlayerDownStateFrame (the frames the
// player stays down after a hit).
DNH_INTEROP_API void Stg_Player_SetRebirthPosition(int32_t handle, double x, double y);
DNH_INTEROP_API void Stg_Player_Kill(int32_t handle);
DNH_INTEROP_API void Stg_Player_SetDownStateFrame(int32_t handle, int32_t frames);
// GetPlayerAutoItemCollectLine, GetPlayerSpeed (slow = 0 the walking speed, 1 the slow one) and GetPlayerClip (side 0 left, 1 top, 2 right,
// 3 bottom).
DNH_INTEROP_API int32_t Stg_Player_GetItemCollectY(int32_t handle);
DNH_INTEROP_API double Stg_Player_GetSpeed(int32_t handle, int32_t slow);
DNH_INTEROP_API int32_t Stg_Player_GetClip(int32_t handle, int32_t side);

// CollectAllItems / CollectItemsInCircle / CancelCollectItems: send the items to the player, or stop the ones on their way.
DNH_INTEROP_API void Stg_CollectItemsAll();
DNH_INTEROP_API void Stg_CollectItemsInCircle(float x, float y, float radius);
DNH_INTEROP_API void Stg_CancelCollectItems();
// SetItemAutoDeleteClip / SetEnemyAutoDeleteClip: how many pixels outside each side of the playfield an item or an enemy may go before
// it is deleted (64 by default). Items have no limit at the top, where they come back down: their `top` is not used.
DNH_INTEROP_API void Stg_SetItemAutoDeleteClip(int32_t left, int32_t top, int32_t right, int32_t bottom);
DNH_INTEROP_API void Stg_SetEnemyAutoDeleteClip(int32_t left, int32_t top, int32_t right, int32_t bottom);
// GetAllEnemyID / GetAllShotID / GetAllItemID / GetItemIdInCircleA1+A2: the handles that are alive (a shot's owner as in
// Stg_GetShotIdInCircle; an item's type only when hasType is not 0); each returns how many were written to out (at most max).
DNH_INTEROP_API int32_t Stg_GetAllEnemyId(int32_t *out, int32_t max);
DNH_INTEROP_API int32_t Stg_GetAllShotId(int32_t owner, int32_t *out, int32_t max);
DNH_INTEROP_API int32_t Stg_GetAllItemId(int32_t *out, int32_t max);
DNH_INTEROP_API int32_t Stg_GetItemIdInCircle(float x, float y, float radius, int32_t itemType, int32_t hasType, int32_t *out, int32_t max);

// ObjEnemy_SetDeleteFrame (the enemy is deleted after this many frames), SetMaximumDamage (the most life a frame can take),
// AddLifeEx (AddLife that respects it), SetDamageRateByShotDataID (the damage rate of the shots drawn with one graphic) and
// SetEnableIntersectionPositionFetching (whether the enemy's hit areas are found by GetEnemyIntersectionPosition).
DNH_INTEROP_API void Stg_Enemy_SetDeleteFrame(int32_t handle, int32_t frames);
DNH_INTEROP_API void Stg_Enemy_SetMaximumDamage(int32_t handle, double damage);
DNH_INTEROP_API void Stg_Enemy_AddLifeEx(int32_t handle, double delta);
DNH_INTEROP_API void Stg_Enemy_SetDamageRateByShotData(int32_t handle, int32_t shotDataId, double rate);
DNH_INTEROP_API void Stg_Enemy_SetIntersectionPositionFetching(int32_t handle, int32_t enable);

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
// Transforms: `type` is stage::ShotPatternTransform::TRANSFORM_*, params up to 8 doubles.
DNH_INTEROP_API void Stg_PatternShot_AddTransform(int32_t handle, int32_t type, const double *params, int32_t count);
DNH_INTEROP_API void Stg_PatternShot_SetTransform(
  int32_t handle, int32_t slot, int32_t type, const double *params, int32_t count
);
// Fires the pattern; idsOut (capacity `capacity`) receives the created shots' handles. Returns how many were fired.
DNH_INTEROP_API int32_t Stg_PatternShot_Fire(int32_t handle, int32_t *idsOut, int32_t capacity);

//****************************************************************************
// More of the ph3sx API (lasers, shot data, enemy hit areas, frame timing)
//****************************************************************************
// ObjLaser_SetItemDistance: the spacing of the items a laser leaves when it turns into items (at least 0.1).
DNH_INTEROP_API void Stg_Laser_SetItemDistance(int32_t handle, float distance);
// ObjStLaser_SetEnd: whether a straight laser draws the cloud at its far end (off by default); SetEndGraphic: its shot-data id.
DNH_INTEROP_API void Stg_StLaser_SetEndEnable(int32_t handle, int32_t enable);
DNH_INTEROP_API void Stg_StLaser_SetEndGraphic(int32_t handle, int32_t shotDataId);
// ObjStLaser_SetDelayScale: the size of the start and end clouds (1, 1 by default).
DNH_INTEROP_API void Stg_StLaser_SetDelayScale(int32_t handle, float sourceScale, float endScale);
// ObjStLaser_SetPermitExpand / GetPermitExpand: whether the laser widens once its delay is over (on by default; off for warning lines).
DNH_INTEROP_API void Stg_StLaser_SetPermitExpand(int32_t handle, int32_t enable);
DNH_INTEROP_API int32_t Stg_StLaser_GetPermitExpand(int32_t handle);
// ObjStLaser_GetAngle, in degrees.
DNH_INTEROP_API double Stg_StLaser_GetAngle(int32_t handle);
// ObjLaser_GetLength / GetRenderWidth / GetIntersectionWidth: a laser's length and widths in pixels (0 for other objects).
DNH_INTEROP_API int32_t Stg_Laser_GetLength(int32_t handle);
DNH_INTEROP_API int32_t Stg_Laser_GetRenderWidth(int32_t handle);
DNH_INTEROP_API int32_t Stg_Laser_GetIntersectionWidth(int32_t handle);

// SetShotDeleteEventEnable: whether shots that disappear raise the stage event of that kind (`kind` is an Enums.ShotDeleteEffect:
// 0 immediate, 1 fade, 2 to item; all on by default).
DNH_INTEROP_API void Stg_SetShotDeleteEventEnable(int32_t kind, int32_t enable);
// SetShotTextureFilter / SetItemTextureFilter: how every shot or item picture is sampled (Enums.TextureFilter; linear by default).
DNH_INTEROP_API void Stg_SetShotTextureFilter(int32_t minFilter, int32_t magFilter);
DNH_INTEROP_API void Stg_SetItemTextureFilter(int32_t minFilter, int32_t magFilter);
// GetShotDataInfoA1: what the shot sheet says about one graphic (`player` 1 for the player sheet, 0 for the enemy one). Returns 0 if
// there is no such graphic, else 1 with out = { source left, top, right, bottom (first frame), render blend, delay blend, alpha,
// delay color (ARGB), default delay id, frame count, fixed angle (0/1), angular velocity min, max (degrees), hit circle count }.
DNH_INTEROP_API int32_t Stg_GetShotDataInfo(int32_t shotDataId, int32_t player, double *out);
// The hit circles of a shot graphic, as x, y, radius triples; returns how many.
DNH_INTEROP_API int32_t Stg_GetShotDataCircles(int32_t shotDataId, int32_t player, float *out, int32_t max);

// GetEnemyIntersectionPositionByIdA1/A2 and GetAllEnemyIntersectionPosition: the centres of the enemy hit areas of last frame, as
// x, y pairs (handle -1: every enemy that allows it, see Stg_Enemy_SetIntersectionPositionFetching). With sorted 1 they come nearest
// to (x, y) first; else in the order they were set. Returns how many.
DNH_INTEROP_API int32_t Stg_Enemy_GetHitPositions(int32_t handle, float x, float y, int32_t sorted, float *out, int32_t max);
// ObjEnemy_GetInfo: INFO_DAMAGE_RATE (shot, spell) and INFO_SHOT_HIT_COUNT (player shots that hit it this frame).
DNH_INTEROP_API double Stg_Enemy_GetDamageRateShot(int32_t handle);
DNH_INTEROP_API double Stg_Enemy_GetDamageRateSpell(int32_t handle);
DNH_INTEROP_API int32_t Stg_Enemy_GetShotHitCount(int32_t handle);

// --- Item objects (ObjItem_*) ---
// ObjItem_SetItemID: the picture of the item data sheet a User item shows. ObjItem_GetInfo(INFO_ITEM_TYPE): that picture for a User
// item, the Enums.stage::ItemType for a built-in one.
DNH_INTEROP_API void Stg_Item_SetImageId(int32_t handle, int32_t imageId);
DNH_INTEROP_API int32_t Stg_Item_GetImageId(int32_t handle);
// ObjItem_SetDefinedMovePatternA1 / GetInfo(INFO_ITEM_MOVE_TYPE): how the item moves, stage::ItemPattern::ItemMoveType (0 none,
// 1 to a point, 2 down, 3 to the player, 4 as score text).
DNH_INTEROP_API void Stg_Item_SetMoveType(int32_t handle, int32_t moveType);
DNH_INTEROP_API int32_t Stg_Item_GetMoveType(int32_t handle);
// ObjItem_SetAutoCollectEnableFlags: which kinds of collection send the item to the player (bits: 1 CollectAllItems, 2 the
// player's item scope, 4 the collection line, 8 CollectItemsInCircle; 15 all, the default; 0 none).
DNH_INTEROP_API void Stg_Item_SetAutoCollectFlags(int32_t handle, int32_t flags);
// ObjItem_SetIntersectionRadius: how close the player has to come to pick the item up (16 by default; the player's own item
// radius counts too).
DNH_INTEROP_API void Stg_Item_SetIntersectionRadius(int32_t handle, int32_t radius);
// ObjItem_SetIntersectionEnable / GetIntersectionEnable: whether the player can pick the item up by touching it.
DNH_INTEROP_API void Stg_Item_SetIntersectionEnable(int32_t handle, int32_t enable);
DNH_INTEROP_API int32_t Stg_Item_GetIntersectionEnable(int32_t handle);
// ObjItem_SetMoveToPlayer / IsMoveToPlayer: starts (raising the item-collect event) or stops (raising item-cancel) the item's
// flight to the player, as collection would.
DNH_INTEROP_API void Stg_Item_SetMoveToPlayer(int32_t handle, int32_t enable);
DNH_INTEROP_API int32_t Stg_Item_IsMoveToPlayer(int32_t handle);
// ObjItem_Collect: the player gets the item now, wherever it is (even with intersection off).
DNH_INTEROP_API void Stg_Item_Collect(int32_t handle);
// ObjItem_SetAutoDelete: whether the item is deleted when it leaves the item clip (on by default).
DNH_INTEROP_API void Stg_Item_SetAutoDelete(int32_t handle, int32_t enable);
// ObjItem_SetDefaultCollectMovement: whether an item being collected flies to the player by itself (on by default; off leaves the
// movement to the script, for the item-collect event).
DNH_INTEROP_API void Stg_Item_SetDefaultCollectMovement(int32_t handle, int32_t enable);
// ObjItem_SetPositionRounding: the item is drawn at whole pixels.
DNH_INTEROP_API void Stg_Item_SetPositionRounding(int32_t handle, int32_t enable);

// ObjRender_SetShaderO / ObjShader_ResetShader on a shot or an item: the shader it is drawn with (a GLSL file following the contract of
// Graphics/shaders/sprite2d.glsl, or "builtin:<name>"). Dnh_Object_SetShader cannot do this: stage objects have handles of their own.
// Returns 1 if the shader loaded and the object took it; 0 for a score number, which is drawn together with the
// others.
DNH_INTEROP_API int32_t Stg_Object_SetShader(int32_t handle, const char *pathUtf8);
DNH_INTEROP_API void Stg_Object_ResetShader(int32_t handle);
// Draws a shot, item, enemy or the player with a material (see Dnh_Material_Create); 1 if it took it (not a score number).
DNH_INTEROP_API int32_t Stg_Object_SetMaterial(int32_t handle, int32_t material);

// GetLastFrameUpdateSpeed / GetLastFrameRenderSpeed: how long the last frame's logic (scripts and stage) and its drawing took, in
// milliseconds. Wall-clock times: never let them steer anything a replay has to repeat.
DNH_INTEROP_API double Stg_GetLastFrameUpdateMs();
DNH_INTEROP_API double Stg_GetLastFrameRenderMs();

//****************************************************************************
// Stage events (Events.hpp)
//****************************************************************************
// Moves up to `capacity` pending events (oldest first) into `buffer`; returns how many. Call once per frame.
DNH_INTEROP_API int32_t Stg_DrainEvents(danmakufu::stage::Event *buffer, int32_t capacity);
