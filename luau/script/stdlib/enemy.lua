-- An enemy, created and driven by the stage. It has no behaviour of its own beyond life, damage and collision: movement, attacks
-- and what happens when it dies are up to the script (set speed and directionAngle, or make shots, like an ObjEnemy script).
-- An enemy has no hitbox at all until addIntersectionCircle is called, and its life starts at 0 - set it after create().
local Class = require("@std/class")
local StgObject = require("@std/stgobject")
local Collider = require("@std/collider")

local Enemy = Class.define(StgObject)

local property = Class.property

function Enemy.fromHandle(handle) return StgObject.wrap(Enemy, handle) end

-- GetAllEnemyID: every enemy on the stage.
function Enemy.all()
  local handles = native.Stg_GetAllEnemyId(10000)
  local enemies = {}
  for i = 1, #handles do enemies[i] = Enemy.fromHandle(handles[i]) end
  return enemies
end

-- SetEnemyAutoDeleteClip: how many pixels outside each side of the playfield an enemy may go before it is deleted.
function Enemy.setDeleteClip(left, top, right, bottom) native.Stg_SetEnemyAutoDeleteClip(left, top, right, bottom) end

-- `isBoss` only affects the object's type bookkeeping (ObjEnemyBoss vs ObjEnemy): it moves, collides and draws the same.
function Enemy.create(isBoss)
  return StgObject.wrap(Enemy, native.Stg_CreateEnemy(isBoss and 1 or 0))
end

-- A circular hitbox at (offsetX, offsetY) from the enemy's own position, following it as it moves.
function Enemy:addIntersectionCircle(offsetX, offsetY, radius)
  native.Stg_Enemy_AddIntersectionCircle(self.handle, offsetX, offsetY, radius)
end

-- A rectangle or capsule hitbox that follows the enemy the same way (it moves with it but does not turn). A rectangle's width
-- runs along `angle` (degrees); cornerRadius rounds its corners within its size. A capsule is everything within `radius` of a
-- segment.
function Enemy:addIntersectionRect(offsetX, offsetY, width, height, angle, cornerRadius)
  native.Stg_Enemy_AddIntersectionRect(self.handle, offsetX, offsetY, width, height, angle or 0, cornerRadius or 0)
end

function Enemy:addIntersectionCapsule(x1, y1, x2, y2, radius)
  native.Stg_Enemy_AddIntersectionCapsule(self.handle, x1, y1, x2, y2, radius)
end

-- The enemy's hit shapes, attached once (they replace every shape added before; see @std/collider):
--   hurtbox  where the player's shots and spells hit it
--   body     where touching it hurts the player
--   both     shapes that do both (what addIntersectionCircle adds)
-- Each is a shape or a list of shapes. They follow the enemy and sit where it is drawn in the frame.
--   boss:collider{ hurtbox = Collider.circle(32), body = Collider.circle(24) }
function Enemy:collider(spec) Collider.applyToEnemy(self.handle, spec) end

-- Something to wait for (Flow.await, Flow.race): done once the enemy's life is down to 0, or it is deleted (read-only).
property(Enemy, "defeated", function(self)
  return {
    poll = function()
      return native.Stg_Object_IsDeleted(self.handle) ~= 0 or native.Stg_Enemy_GetLife(self.handle) <= 0
    end,
  }
end)

property(Enemy, "life",
  function(self) return native.Stg_Enemy_GetLife(self.handle) end,
  function(self, value) native.Stg_Enemy_SetLife(self.handle, value) end)

function Enemy:addLife(delta) native.Stg_Enemy_AddLife(self.handle, delta) end

-- How much life changed last frame: negative means the enemy took damage since the frame before.
property(Enemy, "lifeDelta", function(self) return native.Stg_Enemy_GetLifeDelta(self.handle) end)

-- ObjEnemy_SetIntersectionCircleToShot: where player shots can hit this enemy, in stage coordinates. Valid for the current
-- frame only: call it every frame, like the original.
function Enemy:setIntersectionCircleToShot(x, y, radius)
  native.Stg_Enemy_SetIntersectionCircleToShot(self.handle, x, y, radius)
end

-- ObjEnemy_SetIntersectionCircleToPlayer: the body-contact area that hurts the player. Call it every frame.
function Enemy:setIntersectionCircleToPlayer(x, y, radius)
  native.Stg_Enemy_SetIntersectionCircleToPlayer(self.handle, x, y, radius)
end

-- The same two with rectangles and capsules: stage coordinates, this frame only.
function Enemy:setIntersectionRectToShot(x, y, width, height, angle, cornerRadius)
  native.Stg_Enemy_SetIntersectionRectToShot(self.handle, x, y, width, height, angle or 0, cornerRadius or 0)
end

function Enemy:setIntersectionRectToPlayer(x, y, width, height, angle, cornerRadius)
  native.Stg_Enemy_SetIntersectionRectToPlayer(self.handle, x, y, width, height, angle or 0, cornerRadius or 0)
end

function Enemy:setIntersectionCapsuleToShot(x1, y1, x2, y2, radius)
  native.Stg_Enemy_SetIntersectionCapsuleToShot(self.handle, x1, y1, x2, y2, radius)
end

function Enemy:setIntersectionCapsuleToPlayer(x1, y1, x2, y2, radius)
  native.Stg_Enemy_SetIntersectionCapsuleToPlayer(self.handle, x1, y1, x2, y2, radius)
end

-- ObjEnemy_SetDamageRate: multipliers for the damage of player shots and of spells.
function Enemy:setDamageRate(shot, spell) native.Stg_Enemy_SetDamageRate(self.handle, shot, spell) end

-- ObjEnemy_SetDeleteFrame: the enemy is deleted after this many frames (write-only).
property(Enemy, "deleteFrame", nil, function(self, value) native.Stg_Enemy_SetDeleteFrame(self.handle, value) end)

-- ObjEnemy_SetMaximumDamage: the most life a frame can take from the enemy, whatever hits it (write-only).
property(Enemy, "maximumDamage", nil, function(self, value) native.Stg_Enemy_SetMaximumDamage(self.handle, value) end)

-- ObjEnemy_AddLifeEx: addLife, but a loss is held to maximumDamage for the frame.
function Enemy:addLifeEx(delta) native.Stg_Enemy_AddLifeEx(self.handle, delta) end

-- ObjEnemy_SetDamageRateByShotDataID: the damage rate for the shots drawn with this shot-data id.
function Enemy:setDamageRateByShot(shotDataId, rate) native.Stg_Enemy_SetDamageRateByShotData(self.handle, shotDataId, rate) end

-- ObjEnemy_SetEnableIntersectionPositionFetching: whether the enemy's hit areas are found by Stage.nearestEnemyPosition (write-only).
property(Enemy, "positionFetching", nil, function(self, value) native.Stg_Enemy_SetIntersectionPositionFetching(self.handle, value and 1 or 0) end)

function Enemy:setAutoDelete(enabled) native.Stg_Enemy_SetAutoDelete(self.handle, enabled and 1 or 0) end

-- ObjEnemy_GetInfo(INFO_DAMAGE_RATE): the damage rates set with setDamageRate - returns the rate for shots, then for spells.
function Enemy:getDamageRate()
  return native.Stg_Enemy_GetDamageRateShot(self.handle), native.Stg_Enemy_GetDamageRateSpell(self.handle)
end

-- ObjEnemy_GetInfo(INFO_SHOT_HIT_COUNT): how many player shots hit the enemy this frame (read-only).
property(Enemy, "shotHitCount", function(self) return native.Stg_Enemy_GetShotHitCount(self.handle) end, nil)

local function circles(flat)
  local list = {}
  for i = 1, #flat, 3 do list[#list + 1] = { x = flat[i], y = flat[i + 1], radius = flat[i + 2] } end
  return list
end

-- ObjEnemy_GetIntersectionCircleListToShot / ToPlayer: the circles set this frame with setIntersectionCircleToShot / ToPlayer, as a
-- list of {x, y, radius}. Rectangles and capsules are not listed. Like the circles themselves, ask in the frame they were set.
function Enemy:circlesToShot() return circles(native.Stg_Enemy_GetCirclesToShot(self.handle, 256)) end
function Enemy:circlesToPlayer() return circles(native.Stg_Enemy_GetCirclesToPlayer(self.handle, 256)) end

local function positions(flat)
  local list = {}
  for i = 1, #flat, 2 do list[#list + 1] = { x = flat[i], y = flat[i + 1] } end
  return list
end

-- GetEnemyIntersectionPositionByIdA1 / A2: the centres of this enemy's hit areas, as a list of {x, y}. Given a point, nearest to
-- it first; without one, in the order they were set. Leaves the enemy out when positionFetching is false.
function Enemy:hitPositions(x, y)
  return positions(native.Stg_Enemy_GetHitPositions(self.handle, x or 0, y or 0, x ~= nil and 1 or 0, 4096))
end

-- GetAllEnemyIntersectionPosition: the centres of every enemy's hit areas, as a list of {x, y} (see hitPositions).
function Enemy.allHitPositions(x, y)
  return positions(native.Stg_Enemy_GetHitPositions(-1, x or 0, y or 0, x ~= nil and 1 or 0, 4096))
end

return Enemy
