--@kind single
--@title SampleA01
--@text SampleA01：弾を真下に出す

-- SampleA01: one shot straight down every 60 frames.
local Class = require("@std/core/class")
local SampleBoss = require("./SampleBoss")
local DS = require("@std/bullets/ds")
local Shot = require("@std/bullets/shot")
local Motion = require("@std/bullets/motion")

local SampleA01 = Class.define(SampleBoss)
SampleA01.restY = 60

function SampleA01.new() return setmetatable({ frame = 0 }, SampleA01) end

function SampleA01:attack(ex, ey)
  if self.frame == 60 then
    -- speed 3, angle 90 (straight down), 30 frames of delay
    Shot.fire(ex, ey, { style = DS.BALL_S_RED, delay = 30, motion = Motion.linear{ speed = 3, angle = 90 } })
    self.frame = 0
  end
  self.frame = self.frame + 1
end

return SampleA01
