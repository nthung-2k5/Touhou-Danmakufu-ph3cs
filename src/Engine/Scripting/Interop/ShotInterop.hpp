#pragma once

#include "Scripting/Interop/Interop.hpp"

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
// (script/stdlib/game/bossscene.lua).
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

// Total live shots across both owner types - lets a script self-limit spawn rate against
// stage::ShotManager::SHOT_MAX without needing its own bookkeeping.
DNH_INTEROP_API int32_t Stg_GetShotCountAll();

// Bomb/bullet-cancel effect - mirrors stage::ShotManager::DeleteInCircle (Stage/Shot/ShotManager.hpp)
// exactly. typeDelete: 0=All,1=Shot(-only, keeps lasers),2=Child. typeTo: 0=Immediate,
// 1=Fade,2=ConvertToItem. ownerType: 0=Player,1=Enemy,2=(both - stage::ShotObject::OWNER_NULL).
// hasRadius=0 clears the whole delete-clip region (radius/cx/cy ignored), matching the native
// Option<int> radius parameter's "not provided" case.
DNH_INTEROP_API void Stg_DeleteShotInCircle(
  int32_t typeDelete, int32_t typeTo, int32_t ownerType, float cx, float cy, float radius, int32_t hasRadius
);
// ObjShot_SetIntersectionEnable: whether a shot can hit anything (a shot that fades in is harmless until it is solid).
DNH_INTEROP_API void Stg_Shot_SetIntersectionEnable(int32_t handle, int32_t enable);
// ObjShot_SetDeleteFrame: the shot is deleted once this many frames have passed (after its delay).
DNH_INTEROP_API void Stg_Shot_SetDeleteFrame(int32_t handle, int32_t frame);
// ObjStLaser_SetSource: whether a straight laser draws the round bullet at its start (on by default).
DNH_INTEROP_API void Stg_Laser_SetSourceEnable(int32_t handle, int32_t enable);

// GetShotIdInCircleA1/A2: the handles of the shots of an owner (0 player, 1 enemy, 2 both - ShotOwner) inside a circle; returns how
// many were written to out (at most max).
DNH_INTEROP_API int32_t Stg_GetShotIdInCircle(int32_t owner, float x, float y, float radius, int32_t *out, int32_t max);

// The world-layer render priorities of new enemy/player shots and new items (defaults 50 and 40); the player has 30, enemies 40
// (SetShotRenderPriority / SetItemRenderPriority). Affects what is created afterwards.
DNH_INTEROP_API void Stg_SetShotRenderPriorities(int32_t shot, int32_t item);

// SetShotAutoDeleteClip: how far outside the playfield a shot may go before it is deleted (the default is 64 on every side).
DNH_INTEROP_API void Stg_SetShotAutoDeleteClip(int32_t left, int32_t top, int32_t right, int32_t bottom);
// How many player shots touched an enemy since the last call (the count of ObjCol_IsIntersected over the player's shots).
DNH_INTEROP_API int32_t Stg_TakePlayerShotHits();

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

// ObjLaser_SetLength / SetRenderWidth / SetIntersectionWidth / SetInvalidLength(0, 0) and ObjStLaser_SetAngle for a laser shot.
DNH_INTEROP_API void Stg_Laser_Configure(int32_t handle, int32_t length, int32_t renderWidth, int32_t hitWidth, double angleDegrees);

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
DNH_INTEROP_API int32_t Stg_GetAllShotId(int32_t owner, int32_t *out, int32_t max);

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
// GetShotDataInfoA1: what the shot sheet says about one graphic (`player` 1 for the player sheet, 0 for the enemy one). Returns 0 if
// there is no such graphic, else 1 with out = { source left, top, right, bottom (first frame), render blend, delay blend, alpha,
// delay color (ARGB), default delay id, frame count, fixed angle (0/1), angular velocity min, max (degrees), hit circle count }.
DNH_INTEROP_API int32_t Stg_GetShotDataInfo(int32_t shotDataId, int32_t player, double *out);
// The hit circles of a shot graphic, as x, y, radius triples; returns how many.
DNH_INTEROP_API int32_t Stg_GetShotDataCircles(int32_t shotDataId, int32_t player, float *out, int32_t max);
