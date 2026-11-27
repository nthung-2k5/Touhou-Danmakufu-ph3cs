--@kind single
--@title SampleA03
--@text SampleA03：一定時間で自機方向へ角度を変える弾

-- SampleA03: a ring of shots that all turn towards the player 60 frames after firing.
local Class = require("@std/class")
local SampleBoss = require("./SampleBoss")
local DS = require("@std/ds")
local Shot = require("@std/shot")
local Player = require("@std/player")

local SampleA03 = Class.define(SampleBoss)
SampleA03.restY = 120

function SampleA03.new() return setmetatable({ frame = 0 }, SampleA03) end

function SampleA03:initialize()
  self.player = Player.current()
  SampleBoss.initialize(self)
end

function SampleA03:attack(ex, ey)
  if self.frame == 180 then
    -- 24 shots, 15 degrees apart
    for angle = 0, 359, 15 do
      -- speed 5 slowing down by 0.10 per frame, never below 1
      local shot = Shot.createA2(ex, ey, 5, angle, -0.10, 1, DS.RICE_S_BLUE, 30)

      -- At frame 60 after firing: speed 3, angle 0 measured from the line to the player
      if shot then
        shot:addPatternEx(60, { speed = 3, angle = 0, acceleration = 0, maxSpeed = 3, angularVelocity = 0, relativeTo = self.player })
      end
    end
    self.frame = 0
  end
  self.frame = self.frame + 1
end

return SampleA03
