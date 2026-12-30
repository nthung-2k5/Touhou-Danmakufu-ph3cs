-- (internal) Turns a bullet description { style, delay?, shape?, motion, owner?, program?, uniforms?, group? } into the flat array
-- the engine reads
-- (stage/Fire.hpp). Used by Shot.fire and obj:emit.
local Motion = require("@std/bullets/motion")
local Shape = require("@std/bullets/shape")
local Style = require("@std/bullets/style")
local Enums = require("@std/core/enums")
local Program = require("@std/bullets/program")

local BulletSpec = {}

local VERSION = 1
local VERSION_PROGRAM = 2
local ENEMY = Enums.ShotOwner.Enemy

-- The array, and how many bullets one fire makes.
function BulletSpec.encode(spec, level)
  level = (level or 1) + 1
  if type(spec) ~= "table" then error("a bullet description is a table { style, shape, motion }", level) end
  local program = spec.program
  if program ~= nil and not Program.isProgram(program) then error("program must be a Program (Program.load(...))", level) end
  local motion = spec.motion
  -- A programmed bullet may start at rest and take its speed from spawn()
  if motion == nil and program then motion = Motion.linear{ speed = 0 } end
  if not Motion.isMotion(motion) then error("a bullet description needs a motion (Motion.linear{...} ...)", level) end
  if program == nil and (spec.uniforms ~= nil or spec.group ~= nil) then
    error("uniforms and group are for a bullet with a program", level)
  end
  local shape = spec.shape or Shape.SINGLE
  if getmetatable(shape) ~= Shape then error("shape must be a Shape (Shape.ring{...} ...)", level) end
  local graphic, delay = Style.resolve(spec.style)
  if spec.delay ~= nil then delay = spec.delay end

  local out = { if program then VERSION_PROGRAM else VERSION, graphic, delay, spec.owner or ENEMY }
  shape:_encode(out)
  if program then program:_encode(out, spec.group, spec.uniforms, level) end
  motion:_encode(out)
  return out, shape:count()
end

return BulletSpec
