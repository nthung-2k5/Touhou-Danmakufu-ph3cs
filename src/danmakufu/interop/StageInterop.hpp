#pragma once

#include "danmakufu/interop/Interop.hpp"
#include "danmakufu/stage/Events.hpp"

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

// GetEnemyIntersectionPosition(x, y, count): up to `count` enemy hit areas, nearest first, as x, y pairs in out (2 * count floats);
// returns how many were found.
DNH_INTEROP_API int32_t Stg_GetEnemyIntersectionPositions(float x, float y, int32_t count, float *out);

// Shifts everything drawn inside the stage frame by (x, y) pixels (the bomb screen shake); 0, 0 undoes it.
DNH_INTEROP_API void Stg_SetWorldShake(float x, float y);

// The hitbox display: draws every hit area the collision checks test, over the stage (--show-hitboxes starts a stage with it on).
DNH_INTEROP_API void Stg_SetHitboxDisplay(int32_t enable);
DNH_INTEROP_API int32_t Stg_GetHitboxDisplay();
DNH_INTEROP_API void Stg_SetPaused(int32_t paused);
DNH_INTEROP_API int32_t Stg_GetPaused();
DNH_INTEROP_API int32_t Stg_Player_GetState(int32_t handle); // stage::PlayerObject::STATE_NORMAL/HIT/DOWN/END
// A continue: the player gets `life` lives and, if it was out, comes back as after any lost life (with the PlayerRebirth event).
// 0 when there is no such player.
DNH_INTEROP_API int32_t Stg_Player_Continue(int32_t handle, double life);
DNH_INTEROP_API void Stg_Player_SetInvincibilityFrame(int32_t handle, int32_t frame);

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

// Replay-safe random from the stage's RandProvider: Stg_Rand = real in [min, max], Stg_RandInt = integer in [min, max].
DNH_INTEROP_API double Stg_Rand(double min, double max);
DNH_INTEROP_API int32_t Stg_RandInt(int32_t min, int32_t max);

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
// GetStageTimeF: the frames the stage has run (one per update, whatever the speed of the game).
DNH_INTEROP_API int32_t Stg_GetStageFrame();

// SetPlayerClip: the rectangle the player stays in; SetPlayerRebirthLossFrame: frames of the deathbomb window lost for every hit.
DNH_INTEROP_API void Stg_Player_SetClip(int32_t handle, int32_t left, int32_t top, int32_t right, int32_t bottom);
DNH_INTEROP_API void Stg_Player_SetRebirthLossFrame(int32_t handle, int32_t frame);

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
DNH_INTEROP_API void Stg_SetEnemyAutoDeleteClip(int32_t left, int32_t top, int32_t right, int32_t bottom);
// GetAllEnemyID / GetAllShotID / GetAllItemID / GetItemIdInCircleA1+A2: the handles that are alive (a shot's owner as in
// Stg_GetShotIdInCircle; an item's type only when hasType is not 0); each returns how many were written to out (at most max).
DNH_INTEROP_API int32_t Stg_GetAllEnemyId(int32_t *out, int32_t max);

// ObjEnemy_SetDeleteFrame (the enemy is deleted after this many frames), SetMaximumDamage (the most life a frame can take),
// AddLifeEx (AddLife that respects it), SetDamageRateByShotDataID (the damage rate of the shots drawn with one graphic) and
// SetEnableIntersectionPositionFetching (whether the enemy's hit areas are found by GetEnemyIntersectionPosition).
DNH_INTEROP_API void Stg_Enemy_SetDeleteFrame(int32_t handle, int32_t frames);
DNH_INTEROP_API void Stg_Enemy_SetMaximumDamage(int32_t handle, double damage);
DNH_INTEROP_API void Stg_Enemy_AddLifeEx(int32_t handle, double delta);
DNH_INTEROP_API void Stg_Enemy_SetDamageRateByShotData(int32_t handle, int32_t shotDataId, double rate);
DNH_INTEROP_API void Stg_Enemy_SetIntersectionPositionFetching(int32_t handle, int32_t enable);

// GetEnemyIntersectionPositionByIdA1/A2 and GetAllEnemyIntersectionPosition: the centres of the enemy hit areas of last frame, as
// x, y pairs (handle -1: every enemy that allows it, see Stg_Enemy_SetIntersectionPositionFetching). With sorted 1 they come nearest
// to (x, y) first; else in the order they were set. Returns how many.
DNH_INTEROP_API int32_t Stg_Enemy_GetHitPositions(int32_t handle, float x, float y, int32_t sorted, float *out, int32_t max);
// ObjEnemy_GetInfo: INFO_DAMAGE_RATE (shot, spell) and INFO_SHOT_HIT_COUNT (player shots that hit it this frame).
DNH_INTEROP_API double Stg_Enemy_GetDamageRateShot(int32_t handle);
DNH_INTEROP_API double Stg_Enemy_GetDamageRateSpell(int32_t handle);
DNH_INTEROP_API int32_t Stg_Enemy_GetShotHitCount(int32_t handle);

//****************************************************************************
// Stage events (Events.hpp)
//****************************************************************************
// Moves up to `capacity` pending events (oldest first) into `buffer`; returns how many. Call once per frame.
DNH_INTEROP_API int32_t Stg_DrainEvents(danmakufu::stage::Event *buffer, int32_t capacity);
