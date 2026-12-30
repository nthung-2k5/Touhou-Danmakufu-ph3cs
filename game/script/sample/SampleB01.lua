--@kind single
--@title SampleB01
--@text SampleB01: ObjPatternShot Demonstrations[r]    Powered by Junko

-- SampleB01: ObjPatternShot demonstration - two ring patterns, one cloned from the other.
local Class = require("@std/core/class")
local SampleBoss = require("./SampleBoss")
local DS = require("@std/bullets/ds")
local Stage = require("@std/game/stage")
local Player = require("@std/game/player")
local PatternShot = require("@std/bullets/patternshot")

local SampleB01 = Class.define(SampleBoss)
SampleB01.restY = 120

function SampleB01.new() return setmetatable({}, SampleB01) end

function SampleB01:initialize()
  SampleBoss.initialize(self)
  Player.current():setInvincibilityFrame(600000)
  task.spawn(self.shots, self)
end

function SampleB01:shots()
  local boss = self.boss
  local pattern1 = PatternShot.create()

  pattern1.parent = boss
  pattern1.delay = 12
  pattern1.graphic = DS.BALL_S_RED
  pattern1:setSpeed(2, 1)
  pattern1:setAngle(90, 0)
  pattern1.pattern = PatternShot.Pattern.Ring
  pattern1:setShotCount(22, 1)
  pattern1.shootRadius = 48

  -- Clone the settings, then change what differs
  local pattern2 = pattern1:clone()
  pattern2.graphic = DS.BALL_S_PURPLE
  pattern2:setSpeed(1, 1)
  pattern2:setShotCount(10, 1)

  task.wait(60)

  local frame = 0
  while boss.life > 0 do
    if frame % 30 == 0 then
      pattern1:setBasePointOffsetCircle(Stage.rand(0, 360), 32)
      pattern1:fire()
    end

    if frame % 40 == 0 and frame > 75 then
      for _, x in ipairs({ 288, 96 }) do
        pattern2:setBasePoint(x, 144)
        pattern2:setBasePointOffsetCircle(Stage.rand(0, 360), 32)
        pattern2:setAngle(Stage.rand(0, 360), 0)
        pattern2:fire()
      end
    end

    frame = frame + 1
    yield()
  end

  pattern1:delete()
  pattern2:delete()
end

return SampleB01
