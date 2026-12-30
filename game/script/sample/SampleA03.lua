--@kind single
--@title SampleA03
--@text SampleA03：一定時間で自機方向へ角度を変える弾

-- SampleA03: a ring of shots that all turn towards the player 60 frames after firing.
local Class = require("@std/core/class")
local SampleBoss = require("./SampleBoss")
local DS = require("@std/bullets/ds")
local Shot = require("@std/bullets/shot")
local Motion = require("@std/bullets/motion")
local Shape = require("@std/bullets/shape")

local SampleA03 = Class.define(SampleBoss)
SampleA03.restY = 120

-- 24 shots, 15 degrees apart
local RING = Shape.ring{ n = 24 }
-- speed 5 slowing down by 0.10 per frame, never below 1; 60 frames after firing: speed 3 straight at the player
local TURN_TO_PLAYER = Motion.accel{ speed = 5, accel = -0.10, max = 1 }
  :after(60, Motion.change{ speed = 3, angle = 0, accel = 0, max = 3, spin = 0, aim = true })

function SampleA03.new() return setmetatable({ frame = 0 }, SampleA03) end

function SampleA03:attack(ex, ey)
  if self.frame == 180 then
    Shot.fire(ex, ey, { style = DS.RICE_S_BLUE, delay = 30, shape = RING, motion = TURN_TO_PLAYER })
    self.frame = 0
  end
  self.frame = self.frame + 1
end

return SampleA03
