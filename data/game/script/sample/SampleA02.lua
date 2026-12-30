--@kind single
--@title SampleA02
--@text SampleA02：自機方向へ5WAY

-- SampleA02: a 5-way fan aimed at the player every 60 frames.
local Class = require("@std/core/class")
local SampleBoss = require("./SampleBoss")
local DS = require("@std/bullets/ds")
local Shot = require("@std/bullets/shot")
local Motion = require("@std/bullets/motion")
local Shape = require("@std/bullets/shape")

local SampleA02 = Class.define(SampleBoss)
SampleA02.restY = 60

local FAN = Shape.spread{ n = 5, arc = 60 }

function SampleA02.new() return setmetatable({ frame = 0 }, SampleA02) end

function SampleA02:attack(ex, ey)
  if self.frame == 60 then
    -- 5 shots over 60 degrees (-30, -15, 0, 15, 30) around the line to the player
    Shot.fire(ex, ey, { style = DS.RICE_S_BLUE, delay = 30, shape = FAN, motion = Motion.linear{ speed = 3, aim = true } })

    self.frame = 0
  end
  self.frame = self.frame + 1
end

return SampleA02
