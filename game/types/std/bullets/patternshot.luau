--!strict
-- A pattern shot generator (the old ObjPatternShot): configure the pattern once, then fire it as often as you like. All angles are
-- degrees. Delete it when the script no longer needs it.
--
--     local ring = PatternShot.create()
--     ring.parent = boss
--     ring.pattern = PatternShot.Pattern.Ring
--     ring.graphic = DS.BALL_S_RED
--     ring:setSpeed(2, 1)
--     ring:setShotCount(22, 1)
--     ring:fire()
local StgObject = require("@std/game/stgobject")
local Shot = require("@std/bullets/shot")

export type PatternShot = {
  handle: number,
  --- Whether the generator no longer exists (read-only).
  isDeleted: boolean,
  --- The object whose position the base point follows (while the base point is BASE_POINT_RESET, the default) (write-only).
  parent: StgObject.StgObject,
  --- A PatternShot.Pattern (write-only).
  pattern: number,
  --- A PatternShot.Kind (write-only).
  kind: number,
  --- Blend mode (an Enums.BlendMode) of the shots while they are still in their delay (write-only).
  initialBlend: number,
  --- The shot graphic: a DS.* id or one from your own shot sheet (write-only).
  graphic: number,
  delay: number,
  --- Shots start this far from the base point along their own direction (write-only).
  shootRadius: number,
  --- An independent copy with the same settings (and transforms).
  clone: (self: PatternShot) -> PatternShot,
  delete: (self: PatternShot) -> (),
  --- How many shots per row ("way") and how many rows ("stack").
  setShotCount: (self: PatternShot, way: number, stack: number) -> (),
  --- Base speed and the pattern's speed argument (the stack's spread).
  setSpeed: (self: PatternShot, baseSpeed: number, argument: number) -> (),
  --- Base angle and the pattern's angle argument (spacing/spread).
  setAngle: (self: PatternShot, baseAngle: number, argument: number) -> (),
  setBasePoint: (self: PatternShot, x: number, y: number) -> (),
  setBasePointOffset: (self: PatternShot, x: number, y: number) -> (),
  --- Offsets the base point by `radius` in direction `angle` (degrees).
  setBasePointOffsetCircle: (self: PatternShot, angle: number, radius: number) -> (),
  --- Lasers only: width and length.
  setLaserParameter: (self: PatternShot, width: number, length: number) -> (),
  --- Appends a transform (a PatternShot.Transform); the parameters depend on its type.
  addTransform: (self: PatternShot, transformType: number, ...number) -> (),
  --- Replaces (or creates) the transform in slot `slot`.
  setTransform: (self: PatternShot, slot: number, transformType: number, ...number) -> (),
  --- Fires the pattern; returns the shots it created.
  fire: (self: PatternShot) -> { Shot.Shot },
}

local PatternShot = {
  Pattern = {
    Fan = 0, FanAimed = 1, Ring = 2, RingAimed = 3, Arrow = 4, ArrowAimed = 5, Polygon = 6, PolygonAimed = 7, Ellipse = 8,
    EllipseAimed = 9, ScatterAngle = 10, ScatterSpeed = 11, Scatter = 12, Line = 13, LineAimed = 14, Rose = 15, RoseAimed = 16,
  },
  Kind = { Shot = 0, LooseLaser = 1, StraightLaser = 2, CurveLaser = 3 },
  --- Wait(frames) AddSpeedAngle(frames, delay, acceleration, angular velocity) AngularMove(frames, angular velocity, speed ...)
  --- NDecelChange(frames, ...) GraphicChange(shot graphic) BlendChange(blend mode) ToSpeedAngle(frames, speed, angle) AddPattern*
  Transform = {
    Wait = 0, AddSpeedAngle = 1, AngularMove = 2, NDecelChange = 3, GraphicChange = 4, BlendChange = 5, ToSpeedAngle = 6,
    AddPatternA1 = 7, AddPatternA2 = 8, AddPatternB1 = 9, AddPatternB2 = 10, AddPatternC1 = 11, AddPatternC2 = 12,
  },
  --- Base-point value meaning "use the parent object's position".
  BASE_POINT_RESET = -256 * 256,
}

--- A generator that fires enemy shots (or `owner`'s: an Enums.ShotOwner). (It is nil when no stage is running, which a script inside a
--- stage never sees: typed as present.)
function PatternShot.create(owner: number?): PatternShot return nil :: any end

return PatternShot
