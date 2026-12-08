-- Base of everything created inside the stage (shots, enemies, items, the player): a handle into the stage's own object space
-- plus the movement every such object shares - the old ObjMove_* functions.
local Class = require("@std/class")
local BulletSpec = require("@std/bulletspec")
local Types = require("@std/types")
local Enums = require("@std/enums")

local StgObject = Class.define()

-- The value that leaves a parameter of addPatternEx unchanged (StgMovePattern::NO_CHANGE)
StgObject.NO_CHANGE = -0x1000000

-- The cap that means no cap: a speed cap of 0 stops the object at once, so a movement that accelerates names this one.
StgObject.UNCAPPED = 0x1000000

local property = Class.property

-- Wraps a handle the engine made. Subclasses call this from their own constructors.
function StgObject.wrap(class, handle)
  return setmetatable({ handle = handle, _sourceWidth = 0, _sourceHeight = 0 }, class)
end

-- True once the object was deleted (by the script, by leaving the screen, by being shot down ...).
property(StgObject, "isDeleted", function(self) return native.Stg_Object_IsDeleted(self.handle) ~= 0 end)

function StgObject:delete() native.Stg_Object_Delete(self.handle) end

-- A task that belongs to the object: fn(...) runs like task.spawn's, and ends at the wait it is in once the object is deleted, as do
-- the tasks it spawns. Returns the task's handle. No more `while not obj.isDeleted` loops:
--   boss:spawn(function() while true do ... yield() end end)
function StgObject:spawn(fn, ...) return task.spawnFor(self.handle, fn, ...) end

-- The running task belongs to the object from here on (instead of the object it belonged to, if any): it ends at its next wait once
-- the object is deleted. If the object is already gone the task ends right here.
--   local ball = Shot.createA2(...)
--   task.wait(60)
--   ball:ownTask() -- the rest only runs while the ball exists
function StgObject:ownTask() task.setOwner(self.handle) end

-- An emitter: fires a bullet description from an object on its own, natively (see obj:emit).
local Emitter = {}
Emitter.__index = Emitter

-- Stops it; it fires no more.
function Emitter:stop() native.Stg_Emitter_Stop(self.id) end
-- True while it has fires left and its object exists.
function Emitter:isActive() return self.id ~= 0 and native.Stg_Emitter_IsActive(self.id) ~= 0 end
-- Something to wait for (Flow.await, Flow.race): done once it is no longer active. A race that drops it stops it.
function Emitter:poll() return not self:isActive() end
function Emitter:cancel() self:stop() end

-- Fires a bullet description (see Shot.fire) from the object's position every `every` frames (default 1), `times` times (default:
-- until stopped), for as long as the object exists - natively, with no script call per bullet. The first fire is in this frame,
-- after the scripts, from where the object is then. Each bullet draws its own Rng values.
--
--   ball:emit{ every = 1, times = 300, style = small, motion = Motion.linear{ speed = Rng.range(0.5, 1.5), angle = Rng.angle() } }
--
-- The emitter counts as work of the task that made it: a script (or boss step) is not over while one of its emitters still fires.
-- Returns the emitter (stop(), isActive(), and Flow.await waits for it).
function StgObject:emit(options)
  local spec = BulletSpec.encode(options, 2)
  local every = options.every or 1
  local times = options.times or 0
  assert(every >= 1 and every % 1 == 0, "every must be a whole number of frames, at least 1")
  local emitter = setmetatable({ id = native.Stg_Emitter_Create(spec, self.handle, every, times) }, Emitter)
  if emitter.id ~= 0 then
    task.spawn(function()
      while native.Stg_Emitter_IsActive(emitter.id) ~= 0 do yield() end
    end)
  end
  return emitter
end

-- Animates the object (an enemy, the player, a shot drawn as a sprite) with a sprite animation file: frames, clips, and the rules that
-- pick the clip from its movement and from the values in obj.anim. The stage then shows the right frame every frame, by itself.
-- Returns false if the file is missing or malformed (logged). See "Sprite animations" in docs/scripting/luau.md.
--   boss:animate(script.directory() .. "ExRumia.anim")
function StgObject:animate(path) return native.Stg_Animation_Attach(self.handle, path) ~= 0 end

-- Stops animating the object: it keeps the frame it shows.
function StgObject:stopAnimating() native.Stg_Animation_Detach(self.handle) end

-- The values the object's animation rules read, by name: boss.anim.concentrate = true (true and false count as 1 and 0; unset is 0).
-- anim:isPlaying(clip) tells whether that clip shows now.
local Anim = {}
function Anim.__index(self, key)
  if key == "isPlaying" then return Anim.isPlaying end
  return rawget(self, "_values")[key]
end
function Anim.__newindex(self, key, value)
  rawget(self, "_values")[key] = value
  local number = if value == true then 1 elseif value == false or value == nil then 0 else value
  native.Stg_Animation_Set(rawget(self, "_handle"), key, number)
end
function Anim.isPlaying(self, clip) return native.Stg_Animation_IsPlaying(rawget(self, "_handle"), clip) ~= 0 end

property(StgObject, "anim", function(self)
  local anim = rawget(self, "_anim")
  if not anim then
    anim = setmetatable({ _handle = self.handle, _values = {} }, Anim)
    rawset(self, "_anim", anim)
  end
  return anim
end)

-- Something to wait for (Flow.await, Flow.race): done once the object is deleted (read-only).
property(StgObject, "deleted", function(self)
  return { poll = function() return native.Stg_Object_IsDeleted(self.handle) ~= 0 end }
end)

-- ObjRender_SetShaderO / ObjShader_ResetShader: the shader a shot, item, enemy or the player is drawn with - a GLSL file following the
-- contract at the top of the engine's Graphics/shaders/sprite2d.glsl, or "builtin:<name>" (see @std/shader for setting its values).
-- True if it loaded and the object took it: a built-in item (power, point, ...) does not, an item of an item data sheet does. Shots and items with different shaders are drawn in separate batches, so give a shader to the few that need it.
function StgObject:setShader(path) return native.Stg_Object_SetShader(self.handle, path) ~= 0 end
function StgObject:resetShader() native.Stg_Object_ResetShader(self.handle) end
-- Draws the object with a material (@std/material). True if it took it (not a built-in item). resetShader takes it off.
function StgObject:setMaterial(material) return native.Stg_Object_SetMaterial(self.handle, material.handle) ~= 0 end

-- Obj_GetType: an Enums.ObjectType (read-only).
property(StgObject, "objectType", function(self) return native.Stg_Object_GetType(self.handle) end)

-- Obj_GetExistFrame: the frames the object has lived (read-only).
property(StgObject, "existFrame", function(self) return native.Stg_Object_GetExistFrame(self.handle) end)

property(StgObject, "x",
  function(self) return native.Stg_Object_GetX(self.handle) end,
  function(self, value) native.Stg_Object_SetX(self.handle, value) end)

property(StgObject, "y",
  function(self) return native.Stg_Object_GetY(self.handle) end,
  function(self, value) native.Stg_Object_SetY(self.handle, value) end)

-- Speed in px/frame; it combines with directionAngle through the object's own move pattern every frame.
property(StgObject, "speed",
  function(self) return native.Stg_Object_GetSpeed(self.handle) end,
  function(self, value) native.Stg_Object_SetSpeed(self.handle, value) end)

-- Degrees, 0 = +X, increasing clockwise (the original Danmakufu convention).
property(StgObject, "directionAngle",
  function(self) return native.Stg_Object_GetDirectionAngle(self.handle) end,
  function(self, value) native.Stg_Object_SetDirectionAngle(self.handle, value) end)

-- ObjMove_SetDestAtFrame: moves to (x, y) over `frames` frames, replacing the current movement. Returns `frames`, so the move can
-- be waited for: Flow.await(boss:moveTo(x, y, 60)).
function StgObject:moveTo(x, y, frames, lerp)
  native.Stg_Move_SetDestAtFrame(self.handle, x, y, frames, lerp or Enums.LerpType.Linear)
  return frames
end

-- ObjMove_AddPatternA1: after `frame` frames, restart movement with this speed and angle.
function StgObject:addPattern(frame, speed, angle)
  native.Stg_Move_AddPatternA1(self.handle, frame, speed, angle)
end

-- ObjMove_AddPatternA2..A5: after `frame` frames change what `options` names (speed, angle, acceleration, maxSpeed,
-- angularVelocity, angularAcceleration, angularMax, shotDataId, relativeTo - an object the angle is relative to, e.g. the
-- player for aimed shots). What is left out stays as it is.
function StgObject:addPatternEx(frame, options)
  local keep = StgObject.NO_CHANGE
  local relativeTo = options.relativeTo
  native.Stg_Move_AddPattern(
    self.handle, frame,
    options.speed or keep, options.angle or keep, options.acceleration or keep, options.maxSpeed or keep,
    options.angularVelocity or keep, options.angularAcceleration or keep, options.angularMax or keep,
    options.shotDataId or keep, relativeTo and relativeTo.handle or -1)
end

-- ObjMove_AddPatternB1..B3: after `frame` frames move by a velocity along each axis. `options`: speedX, speedY, accelerationX,
-- accelerationY, maxSpeedX, maxSpeedY, shotDataId; what is left out stays as it is. `reset` (B1) first zeroes the acceleration and the
-- caps. A cap of 0 caps at once: give StgObject.UNCAPPED for none.
function StgObject:addPatternXY(frame, options)
  local keep = StgObject.NO_CHANGE
  native.Stg_Move_AddPatternXY(
    self.handle, frame, options.reset and 1 or 0,
    options.speedX or keep, options.speedY or keep, options.accelerationX or keep, options.accelerationY or keep,
    options.maxSpeedX or keep, options.maxSpeedY or keep, options.shotDataId or keep)
end

-- ObjMove_AddPatternC1..C4: addPatternXY with the whole velocity turned by an angle offset (degrees) that can itself turn. `options`
-- adds angleOffset, angularVelocity, angularAcceleration and angularMax (degrees).
function StgObject:addPatternXYAngle(frame, options)
  local keep = StgObject.NO_CHANGE
  native.Stg_Move_AddPatternXYAngle(
    self.handle, frame, options.reset and 1 or 0,
    options.speedX or keep, options.speedY or keep, options.accelerationX or keep, options.accelerationY or keep,
    options.maxSpeedX or keep, options.maxSpeedY or keep,
    options.angleOffset or keep, options.angularVelocity or keep, options.angularAcceleration or keep, options.angularMax or keep,
    options.shotDataId or keep)
end

-- ObjMove_AddPatternD1..D3: after `frame` frames go to (x, y), at `options.speed` (D1), in `options.frames` frames with an
-- `options.lerp` easing, an Enums.LerpType, linear by default (D2), or by weight: `options.weight` and `options.maxSpeed` (D3).
function StgObject:addPatternMoveTo(frame, x, y, options)
  if options.speed then
    native.Stg_Move_AddPatternLineSpeed(self.handle, frame, x, y, options.speed)
  elseif options.frames then
    native.Stg_Move_AddPatternLineFrame(self.handle, frame, x, y, options.frames, options.lerp or Enums.LerpType.Linear)
  elseif options.weight then
    native.Stg_Move_AddPatternLineWeight(self.handle, frame, x, y, options.weight, options.maxSpeed or 0)
  else
    error("addPatternMoveTo needs speed, frames or weight in its options", 2)
  end
end

-- ObjMove_SetDestAtSpeed: replaces the movement with one towards (x, y) at this speed.
function StgObject:moveToAtSpeed(x, y, speed) native.Stg_Move_SetDestAtSpeed(self.handle, x, y, speed) end

-- ObjMove_SetDestAtWeight: replaces the movement with one towards (x, y) that slows down as it gets there: `weight` is how quickly,
-- `maxSpeed` the top speed.
function StgObject:moveToWeighted(x, y, weight, maxSpeed) native.Stg_Move_SetDestAtWeight(self.handle, x, y, weight, maxSpeed) end

-- ObjMove_SetAcceleration / SetMaxSpeed / SetAngularVelocity / SetAngularAcceleration / SetAngularMaxVelocity (write-only; the
-- angular ones in degrees). They change the movement the object has; a different kind of movement is turned into the kind that has
-- the value, keeping the motion it had.
property(StgObject, "acceleration", nil, function(self, value) native.Stg_Move_SetAcceleration(self.handle, value) end)
property(StgObject, "maxSpeed", nil, function(self, value) native.Stg_Move_SetMaxSpeed(self.handle, value) end)
property(StgObject, "angularVelocity", nil, function(self, value) native.Stg_Move_SetAngularVelocity(self.handle, value) end)
property(StgObject, "angularAcceleration", nil, function(self, value) native.Stg_Move_SetAngularAcceleration(self.handle, value) end)
property(StgObject, "angularMaxVelocity", nil, function(self, value) native.Stg_Move_SetAngularMaxVelocity(self.handle, value) end)

-- ObjMove_SetSpeedX / GetSpeedX, SetSpeedY / GetSpeedY, SetSpeedXY: the velocity along the axes.
property(StgObject, "speedX",
  function(self) return native.Stg_Move_GetSpeedX(self.handle) end,
  function(self, value) native.Stg_Move_SetSpeedX(self.handle, value) end)

property(StgObject, "speedY",
  function(self) return native.Stg_Move_GetSpeedY(self.handle) end,
  function(self, value) native.Stg_Move_SetSpeedY(self.handle, value) end)

function StgObject:setSpeedXY(x, y) native.Stg_Move_SetSpeedXY(self.handle, x, y) end

-- ObjMove_GetMoveFrame: the frames the object has moved (not counting the ones with processMovement off).
property(StgObject, "moveFrame", function(self) return native.Stg_Move_GetMoveFrame(self.handle) end)

-- ObjMove_GetMovementType: an Enums.MovePatternType.
property(StgObject, "movementType", function(self) return native.Stg_Move_GetMovementType(self.handle) end)

-- ObjMove_SetProcessMovement / GetProcessMovement: false stops the object moving by itself (its speed is kept).
property(StgObject, "processMovement",
  function(self) return native.Stg_Move_GetProcessMovement(self.handle) ~= 0 end,
  function(self, value) native.Stg_Move_SetProcessMovement(self.handle, value and 1 or 0) end)

-- ObjMove_CancelMovement: the object has no movement any more (it stands still until it is given one).
function StgObject:cancelMovement() native.Stg_Move_Cancel(self.handle) end

-- ---- what touches what (ObjCol_*) ----

-- ObjCol_IsIntersected / GetIntersectedCount: whether (and how many times) something touched the object last frame. Works for
-- shots, enemies, the player and bombs (read-only).
property(StgObject, "isIntersected", function(self) return native.Stg_Col_IsIntersected(self.handle) ~= 0 end)
property(StgObject, "intersectedCount", function(self) return native.Stg_Col_GetIntersectedCount(self.handle) end)

-- ObjCol_GetListOfIntersectedEnemyID: the enemies that touched the object last frame.
function StgObject:intersectedEnemies()
  local Enemy = require("@std/enemy")
  local handles = native.Stg_Col_GetIntersectedEnemies(self.handle, 10000)
  local enemies = {}
  for i = 1, #handles do enemies[i] = Enemy.fromHandle(handles[i]) end
  return enemies
end

-- ObjCol_GetListOfIntersectedShotID: the shots of `owner` (an Enums.ShotOwner: Player or Enemy) that touched the object last frame.
function StgObject:intersectedShots(owner)
  local Shot = require("@std/shot")
  local handles = native.Stg_Col_GetIntersectedShots(self.handle, owner, 10000)
  local shots = {}
  for i = 1, #handles do shots[i] = Shot.fromHandle(handles[i]) end
  return shots
end

-- IsIntersected_Obj_Obj: whether a hit area of this object overlaps one of `other` right now.
function StgObject:intersects(other) return native.Stg_Col_AreIntersecting(self.handle, other.handle, 0) ~= 0 end

-- IsIntersected_Obj_Obj_All: whether every hit area of both objects overlaps at least one of the other's.
function StgObject:intersectsAll(other) return native.Stg_Col_AreIntersecting(self.handle, other.handle, 1) ~= 0 end

function StgObject:setTexture(path) native.Stg_Object_SetTexture(self.handle, path) end

-- How the object is drawn. (The Objects.* setters of the script objects do not reach stage objects: use these.)
property(StgObject, "alpha", nil, function(self, value) native.Stg_Object_SetAlpha(self.handle, value) end)
property(StgObject, "visible", nil, function(self, value) native.Stg_Object_SetVisible(self.handle, value and 1 or 0) end)
property(StgObject, "blendMode", nil, function(self, value) native.Stg_Object_SetBlendMode(self.handle, value) end)
function StgObject:setAngleZ(degrees) native.Stg_Object_SetAngleZ(self.handle, degrees) end
function StgObject:setScale(x, y) native.Stg_Object_SetScale(self.handle, x, y or x) end
function StgObject:setColor(r, g, b) native.Stg_Object_SetColor(self.handle, r, g, b) end

-- The part of the texture the object shows: a rectangle {x, y, width, height}.
function StgObject:setSourceRect(rect)
  self._sourceWidth, self._sourceHeight = rect.width, rect.height
  native.Stg_Sprite_SetSourceRect(self.handle, rect.x, rect.y, rect.width, rect.height)
end

-- ObjSprite2D_SetDestCenter: draws the current source rectangle centred on the object (call after setSourceRect).
function StgObject:setDestCenter()
  self:setDestRect(Types.rect(-self._sourceWidth / 2, -self._sourceHeight / 2, self._sourceWidth, self._sourceHeight))
end

function StgObject:setDestRect(rect)
  native.Stg_Sprite_SetDestRect(self.handle, rect.x, rect.y, rect.width, rect.height)
end

return StgObject
