--!strict
-- An enemy, created and driven by the stage. It has no behaviour of its own beyond life, damage and collision: movement, attacks and
-- what happens when it dies are up to the script. An enemy has no hitbox at all until addIntersectionCircle is called, and its life
-- starts at 0 - set it after create().
local StgObject = require("@std/stgobject")
local Collider = require("@std/collider")
local Types = require("@std/types")

export type Enemy = StgObject.StgObject & {
  life: number,
  --- ObjEnemy_GetInfo(INFO_DAMAGE_PREVIOUS_FRAME): the life the enemy lost in the previous frame (positive after damage, negative after healing; read-only).
  lifeDelta: number,
  --- A circular hitbox at (offsetX, offsetY) from the enemy itself, following it as it moves.
  addIntersectionCircle: (self: Enemy, offsetX: number, offsetY: number, radius: number) -> (),
  --- A hit rectangle that follows the enemy (it does not turn); width runs along angle (degrees).
  addIntersectionRect: (self: Enemy, offsetX: number, offsetY: number, width: number, height: number, angle: number?, cornerRadius: number?) -> (),
  --- A hit capsule that follows the enemy: everything within radius of a segment, in offsets from the enemy.
  addIntersectionCapsule: (self: Enemy, x1: number, y1: number, x2: number, y2: number, radius: number) -> (),
  addLife: (self: Enemy, delta: number) -> (),
  --- Where player shots can hit this enemy, in stage coordinates. Valid for the current frame only: call it every frame.
  setIntersectionCircleToShot: (self: Enemy, x: number, y: number, radius: number) -> (),
  --- The body-contact area that hurts the player. Call it every frame.
  setIntersectionCircleToPlayer: (self: Enemy, x: number, y: number, radius: number) -> (),
  --- A rectangle that player shots can hit, in stage coordinates, for this frame.
  setIntersectionRectToShot: (self: Enemy, x: number, y: number, width: number, height: number, angle: number?, cornerRadius: number?) -> (),
  --- A rectangle that hurts the player on contact, in stage coordinates, for this frame.
  setIntersectionRectToPlayer: (self: Enemy, x: number, y: number, width: number, height: number, angle: number?, cornerRadius: number?) -> (),
  --- A capsule that player shots can hit, in stage coordinates, for this frame.
  setIntersectionCapsuleToShot: (self: Enemy, x1: number, y1: number, x2: number, y2: number, radius: number) -> (),
  --- A capsule that hurts the player on contact, in stage coordinates, for this frame.
  setIntersectionCapsuleToPlayer: (self: Enemy, x1: number, y1: number, x2: number, y2: number, radius: number) -> (),
  --- Multipliers for the damage of player shots and of spells.
  setDamageRate: (self: Enemy, shot: number, spell: number) -> (),
  setAutoDelete: (self: Enemy, enabled: boolean) -> (),
  --- ObjEnemy_SetDeleteFrame: the enemy is deleted after this many frames (write-only).
  deleteFrame: number,
  --- ObjEnemy_SetMaximumDamage: the most life a frame can take from the enemy, whatever hits it (write-only).
  maximumDamage: number,
  --- ObjEnemy_AddLifeEx: addLife, but a loss is held to maximumDamage for the frame.
  addLifeEx: (self: Enemy, delta: number) -> (),
  --- ObjEnemy_SetDamageRateByShotDataID: the damage rate for the shots drawn with this shot-data id.
  setDamageRateByShot: (self: Enemy, shotDataId: number, rate: number) -> (),
  --- ObjEnemy_SetEnableIntersectionPositionFetching: whether the enemy's hit areas are found by Stage.nearestEnemyPosition (write-only).
  positionFetching: boolean,
  --- ObjEnemy_GetInfo(INFO_DAMAGE_RATE): the damage rates set with setDamageRate - the rate for shots, then for spells.
  getDamageRate: (self: Enemy) -> (number, number),
  --- ObjEnemy_GetInfo(INFO_SHOT_HIT_COUNT): how many player shots hit the enemy this frame (read-only).
  shotHitCount: number,
  --- ObjEnemy_GetIntersectionCircleListToShot: the circles set this frame with setIntersectionCircleToShot (rectangles and capsules are not listed).
  circlesToShot: (self: Enemy) -> { { x: number, y: number, radius: number } },
  --- ObjEnemy_GetIntersectionCircleListToPlayer: the circles set this frame with setIntersectionCircleToPlayer.
  circlesToPlayer: (self: Enemy) -> { { x: number, y: number, radius: number } },
  --- GetEnemyIntersectionPositionByIdA1 / A2: the centres of this enemy's hit areas. Given a point, nearest to it first; without one, in the order they were set. Empty when positionFetching is false.
  hitPositions: (self: Enemy, x: number?, y: number?) -> { { x: number, y: number } },
  --- The enemy's hit shapes, attached once: they follow the enemy and replace every shape added before. `hurtbox`: where the
  --- player's shots hurt it; `body`: where touching it hurts the player; `both`: both. Each is a shape or a list of shapes.
  --- boss:collider{ hurtbox = Collider.circle(32), body = Collider.circle(24) }
  collider: (self: Enemy, spec: Collider.EnemySpec) -> (),
  --- Something to wait for (Flow.await, Flow.race): done once the life is down to 0, or the enemy is deleted (read-only).
  defeated: Types.Waitable,
}

local Enemy = {}
function Enemy.fromHandle(handle: number): Enemy return nil :: any end
--- GetAllEnemyID: every enemy on the stage.
function Enemy.all(): { Enemy } return {} end
--- SetEnemyAutoDeleteClip: how many pixels outside each side of the playfield an enemy may go before it is deleted.
function Enemy.setDeleteClip(left: number, top: number, right: number, bottom: number): () end
--- `isBoss` only affects the object's type bookkeeping (ObjEnemyBoss vs ObjEnemy): it moves, collides and draws the same.
function Enemy.create(isBoss: boolean?): Enemy return nil :: any end
--- GetAllEnemyIntersectionPosition: the centres of every enemy's hit areas (see hitPositions).
function Enemy.allHitPositions(x: number?, y: number?): { { x: number, y: number } } return {} end
return Enemy
