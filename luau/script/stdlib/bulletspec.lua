-- (internal) Turns a bullet description { style, delay?, shape?, motion, owner? } into the flat array the engine reads
-- (Stg/StgFire.hpp). Used by Shot.fire and obj:emit.
local Motion = require("@std/motion")
local Shape = require("@std/shape")
local Style = require("@std/style")
local Enums = require("@std/enums")

local BulletSpec = {}

local VERSION = 1
local ENEMY = Enums.ShotOwner.Enemy

-- The array, and how many bullets one fire makes.
function BulletSpec.encode(spec, level)
  level = (level or 1) + 1
  if type(spec) ~= "table" then error("a bullet description is a table { style, shape, motion }", level) end
  local motion = spec.motion
  if not Motion.isMotion(motion) then error("a bullet description needs a motion (Motion.linear{...} ...)", level) end
  local shape = spec.shape or Shape.SINGLE
  if getmetatable(shape) ~= Shape then error("shape must be a Shape (Shape.ring{...} ...)", level) end
  local graphic, delay = Style.resolve(spec.style)
  if spec.delay ~= nil then delay = spec.delay end

  local out = { VERSION, graphic, delay, spec.owner or ENEMY }
  shape:_encode(out)
  motion:_encode(out)
  return out, shape:count()
end

return BulletSpec
