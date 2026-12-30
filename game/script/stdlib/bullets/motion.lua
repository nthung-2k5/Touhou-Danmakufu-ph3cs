-- How a bullet moves, as a value: built once, fired as often as you like (Shot.fire, obj:emit). It starts as `linear` or `accel`
-- and may change later, with `:after(frames, ...)`, counting from when the bullet is fired. Any number may be an Rng.range, drawn
-- per bullet.
--
--   Motion.accel{ speed = 5, angle = 90, accel = -0.08, max = 0 }:after(60, Motion.linear{ speed = 5, angle = 135 })
--   Motion.linear{ speed = 3, aim = true }   -- angle 0 is the line to the player
--
-- A bullet made this way moves as the old CreateShotA1 / A2 and ObjMove_AddPatternA1..A5 did with the same numbers.
local Rng = require("@std/math/rng")

local Motion = {}
Motion.__index = Motion

-- Kinds, as the engine numbers them (Stage/Fire.hpp)
local LINEAR, ACCEL, RESET, CHANGE = 0, 1, 2, 3
-- The cap that means none (StgObject.UNCAPPED)
local UNCAPPED = 0x1000000

local function number(value, name)
  if value == nil or type(value) == "number" or Rng.isRange(value) then return value end
  error(("Motion: %s must be a number or an Rng.range, not %s"):format(name, typeof(value)), 3)
end

local function make(kind, options)
  options = options or {}
  local motion = setmetatable({
    kind = kind,
    aim = options.aim == true,
    speed = number(options.speed, "speed"),
    angle = number(options.angle, "angle"),
    accel = number(options.accel, "accel"),
    max = number(options.max, "max"),
    spin = number(options.spin, "spin"),
    changes = {},
  }, Motion)
  return motion
end

-- Straight on at `speed` toward `angle` (degrees, 0 = right, clockwise). With `aim`, the angle is from the line to the player.
function Motion.linear(options)
  local motion = make(LINEAR, options)
  motion.speed = motion.speed or 0
  motion.angle = motion.angle or 0
  return motion
end

-- Speeding up by `accel` each frame (slowing down if negative) until `max`, turning by `spin` degrees each frame. Without a `max`
-- a bullet that slows down stops at 0 and one that speeds up has no cap.
function Motion.accel(options)
  local motion = make(ACCEL, options)
  motion.speed = motion.speed or 0
  motion.angle = motion.angle or 0
  motion.accel = rawget(motion, "accel") or 0
  motion.spin = motion.spin or 0
  if rawget(motion, "max") == nil then
    local accel = rawget(motion, "accel")
    motion.max = (type(accel) == "number" and accel > 0) and UNCAPPED or 0
  end
  return motion
end

-- For :after only: changes just what is given (speed, angle, accel, max, spin), leaving the rest as it is (ObjMove_AddPatternA2..A5). With
-- `aim`, the angle is from the line to the player at that moment.
function Motion.change(options) return make(CHANGE, options) end

-- A copy that changes to `motion` `frames` frames after the bullet is fired. A `linear` motion there zeroes everything it does
-- not set (ObjMove_AddPatternA1); `accel` sets all five numbers; `change` only what it gives.
function Motion:after(frames, motion)
  assert(type(frames) == "number" and frames >= 0, "Motion:after needs a number of frames")
  assert(getmetatable(motion) == Motion, "Motion:after needs a motion")
  assert(#motion.changes == 0, "a motion given to :after cannot have changes of its own")

  local copy = setmetatable(table.clone(self), Motion)
  copy.changes = table.clone(self.changes)
  local change = table.clone(motion)
  if change.kind == LINEAR then
    change.kind = RESET
  elseif change.kind == ACCEL then
    change.kind = CHANGE
  end
  change.frame = frames
  copy.changes[#copy.changes + 1] = change
  return copy
end

local function pushValue(out, value)
  local n = #out
  if value == nil then
    out[n + 1], out[n + 2], out[n + 3] = 2, 0, 0
  elseif type(value) == "number" then
    out[n + 1], out[n + 2], out[n + 3] = 0, value, 0
  else
    out[n + 1], out[n + 2], out[n + 3] = 1, value.min, value.max
  end
end

local function pushOne(out, motion, frame)
  local n = #out
  out[n + 1], out[n + 2], out[n + 3] = motion.kind, frame, motion.aim and 1 or 0
  -- (rawget: an unset number must read as nil, not as the Motion function of the same name)
  pushValue(out, rawget(motion, "speed"))
  pushValue(out, rawget(motion, "angle"))
  pushValue(out, rawget(motion, "accel"))
  pushValue(out, rawget(motion, "max"))
  pushValue(out, rawget(motion, "spin"))
end

-- (internal) Appends the motion to a bullet description (Stage/Fire.hpp's layout).
function Motion:_encode(out)
  pushOne(out, self, 0)
  for _, change in ipairs(self.changes) do pushOne(out, change, change.frame) end
end

function Motion.isMotion(value) return getmetatable(value) == Motion end

return Motion
