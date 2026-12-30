-- A pattern shot generator (the old ObjPatternShot): configure the pattern once, then fire it as often as you like. All angles are
-- degrees. Delete it when the script no longer needs it.
--
--   local ring = PatternShot.create()
--   ring.parent = boss
--   ring.pattern = PatternShot.Pattern.Ring
--   ring.graphic = DS.BALL_S_RED
--   ring:setSpeed(2, 1)
--   ring:setShotCount(22, 1)
--   ring:fire()
local Class = require("@std/core/class")
local Shot = require("@std/bullets/shot")
local Enums = require("@std/core/enums")

local PatternShot = Class.define()

-- Mirrors StgShotPatternGeneratorObject::PATTERN_TYPE_* - the old PATTERN_* constants.
PatternShot.Pattern = {
  Fan = 0, FanAimed = 1, Ring = 2, RingAimed = 3, Arrow = 4, ArrowAimed = 5, Polygon = 6, PolygonAimed = 7, Ellipse = 8,
  EllipseAimed = 9, ScatterAngle = 10, ScatterSpeed = 11, Scatter = 12, Line = 13, LineAimed = 14, Rose = 15, RoseAimed = 16,
}

-- What a pattern fires: a plain shot or one of the three laser kinds.
PatternShot.Kind = { Shot = 0, LooseLaser = 1, StraightLaser = 2, CurveLaser = 3 }

-- Mirrors StgShotPatternTransform::TRANSFORM_* - the changes a fired shot goes through after it is created.
--   Wait(frames)  AddSpeedAngle(frames, delay, acceleration, angular velocity)  AngularMove(frames, angular velocity, speed ...)
--   NDecelChange(frames, ...)  GraphicChange(shot graphic)  BlendChange(blend mode)  ToSpeedAngle(frames, speed, angle)  AddPattern*
PatternShot.Transform = {
  Wait = 0, AddSpeedAngle = 1, AngularMove = 2, NDecelChange = 3, GraphicChange = 4, BlendChange = 5, ToSpeedAngle = 6,
  AddPatternA1 = 7, AddPatternA2 = 8, AddPatternB1 = 9, AddPatternB2 = 10, AddPatternC1 = 11, AddPatternC2 = 12,
}

-- Base-point value meaning "use the parent object's position" (BASEPOINT_RESET).
PatternShot.BASE_POINT_RESET = -256 * 256

local property = Class.property

local function wrap(handle)
  if handle < 0 then return nil end
  return setmetatable({ handle = handle }, PatternShot)
end

-- A generator that fires enemy shots (or `owner`'s: an Enums.ShotOwner), or nil when no stage is running.
function PatternShot.create(owner) return wrap(native.Stg_PatternShot_Create(owner or Enums.ShotOwner.Enemy)) end

-- Obj_Clone: an independent copy with the same settings (and transforms).
function PatternShot:clone() return wrap(native.Stg_PatternShot_Clone(self.handle)) end

function PatternShot:delete() native.Stg_Object_Delete(self.handle) end

-- Whether the generator no longer exists.
property(PatternShot, "isDeleted", function(self) return native.Stg_Object_IsDeleted(self.handle) ~= 0 end)

-- The object whose position the base point follows (while the base point is BASE_POINT_RESET, the default).
property(PatternShot, "parent", nil, function(self, object)
  if object then native.Stg_PatternShot_SetParent(self.handle, object.handle) end
end)

-- A PatternShot.Pattern
property(PatternShot, "pattern", nil, function(self, value) native.Stg_PatternShot_SetPatternType(self.handle, value) end)
-- A PatternShot.Kind
property(PatternShot, "kind", nil, function(self, value) native.Stg_PatternShot_SetShotType(self.handle, value) end)
-- Blend mode (an Enums.BlendMode) of the shots while they are still in their delay.
property(PatternShot, "initialBlend", nil, function(self, value) native.Stg_PatternShot_SetInitialBlend(self.handle, value) end)
-- The shot graphic (a DS.* id or one from your own shot sheet).
property(PatternShot, "graphic", nil, function(self, value) native.Stg_PatternShot_SetGraphic(self.handle, value) end)
property(PatternShot, "delay", nil, function(self, value) native.Stg_PatternShot_SetDelay(self.handle, value) end)
-- Fire radius: shots start this far from the base point along their own direction.
property(PatternShot, "shootRadius", nil, function(self, value) native.Stg_PatternShot_SetShootRadius(self.handle, value) end)

-- How many shots per row ("way") and how many rows ("stack").
function PatternShot:setShotCount(way, stack) native.Stg_PatternShot_SetShotCount(self.handle, way, stack) end
-- Base speed and the pattern's speed argument (the stack's spread).
function PatternShot:setSpeed(baseSpeed, argument) native.Stg_PatternShot_SetSpeed(self.handle, baseSpeed, argument) end
-- Base angle and the pattern's angle argument (spacing/spread).
function PatternShot:setAngle(baseAngle, argument) native.Stg_PatternShot_SetAngle(self.handle, baseAngle, argument) end
function PatternShot:setBasePoint(x, y) native.Stg_PatternShot_SetBasePoint(self.handle, x, y) end
function PatternShot:setBasePointOffset(x, y) native.Stg_PatternShot_SetBasePointOffset(self.handle, x, y) end
-- Offsets the base point by `radius` in direction `angle` (degrees).
function PatternShot:setBasePointOffsetCircle(angle, radius)
  native.Stg_PatternShot_SetBasePointOffsetCircle(self.handle, angle, radius)
end
-- Lasers only: width and length.
function PatternShot:setLaserParameter(width, length) native.Stg_PatternShot_SetLaserParameter(self.handle, width, length) end

-- Appends a transform (a PatternShot.Transform); the parameters depend on its type.
function PatternShot:addTransform(transformType, ...)
  native.Stg_PatternShot_AddTransform(self.handle, transformType, { ... })
end

-- Replaces (or creates) the transform in slot `slot`.
function PatternShot:setTransform(slot, transformType, ...)
  native.Stg_PatternShot_SetTransform(self.handle, slot, transformType, { ... })
end

-- Fires the pattern; returns the shots it created.
function PatternShot:fire()
  local handles = native.Stg_PatternShot_Fire(self.handle, 4096)
  local shots = {}
  for i = 1, #handles do shots[i] = Shot.fromHandle(handles[i]) end
  return shots
end

return PatternShot
