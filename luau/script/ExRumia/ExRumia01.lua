-- ExRumia01: Rumia's first, non-spell attack - two spinning rings every 8 frames. (A module: ExRumiaPlural plays it.)
local Class = require("@std/class")
local ExRumiaStep = require("./ExRumiaStep")
local DS = require("@std/ds")
local Stage = require("@std/stage")
local Shot = require("@std/shot")
local Player = require("@std/player")
local Flow = require("@std/flow")
local Motion = require("@std/motion")
local Shape = require("@std/shape")

local ExRumia01 = Class.define(ExRumiaStep)

-- 12 rice shots 30 degrees apart
local RING = Shape.ring{ n = 12 }

ExRumia01.life = 1500
ExRumia01.timerSeconds = 60

function ExRumia01.new() return setmetatable({}, ExRumia01) end

function ExRumia01:work()
  local boss = self.boss

  -- Fly to (cx, 60) over 60 frames; she can be hit once she is there
  local cx = Stage.frameWidth() / 2
  Flow.await(boss:moveTo(cx, 60, 60))
  self:attachColliders()

  local frame = 0
  while true do
    local ex, ey = boss.x, boss.y

    if frame % 8 == 0 then
      -- two rings turning opposite ways, slowing down
      Shot.fire(ex, ey, { style = DS.RICE_S_BLUE, shape = RING, motion = Motion.accel{ speed = 7, angle = frame, accel = -0.4, max = 4 } })
      Shot.fire(ex, ey, { style = DS.RICE_S_RED, shape = RING, motion = Motion.accel{ speed = 5, angle = -frame, accel = -0.4, max = 3 } })
    end

    if frame == 90 then
      local px = Player.current().x
      boss:moveTo(px + Stage.rand(-50, 50), Stage.rand(20, 50), 60)
    end

    if frame == 150 then frame = 29 end

    frame = frame + 1
    yield()
  end
end

return ExRumia01
