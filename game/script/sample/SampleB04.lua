--@kind single
--@title SampleB04
--@text SampleB04: ObjPatternShot Transforms 3 : 14 Werewolves[r]Transformation

-- SampleB04: "14 Werewolves" - rings of curve lasers that bend through six angle changes.
local Class = require("@std/core/class")
local SampleBoss = require("./SampleBoss")
local DS = require("@std/bullets/ds")
local Stage = require("@std/game/stage")
local Player = require("@std/game/player")
local PatternShot = require("@std/bullets/patternshot")

local Pattern, Transform = PatternShot.Pattern, PatternShot.Transform

local SampleB04 = Class.define(SampleBoss)
SampleB04.restY = 224
SampleB04.life = 2500

function SampleB04.new() return setmetatable({}, SampleB04) end

function SampleB04:initialize()
  SampleBoss.initialize(self)
  Player.current():setInvincibilityFrame(6000000)
  task.spawn(self.shots, self)
end

function SampleB04:shots()
  task.wait(90)
  while self.boss.life > 0 do
    task.spawn(self.werewolves, self, 1, DS.RICE_M_PURPLE)
    task.wait(330)
    task.spawn(self.werewolves, self, -1, DS.RICE_M_RED)
    task.wait(330)
  end
end

function SampleB04:werewolves(dir, graphic)
  if self.boss.life <= 0 then return end

  local pattern = PatternShot.create()

  pattern.parent = self.boss
  pattern.pattern = Pattern.Ring
  pattern.kind = PatternShot.Kind.CurveLaser

  pattern.delay = 0
  pattern.graphic = graphic

  pattern:setAngle(Stage.rand(0, 360), 0)
  pattern:setSpeed(6, 6)

  pattern:setShotCount(28, 1)
  pattern:setLaserParameter(8, 128)

  pattern:addTransform(Transform.AddSpeedAngle, 30, 0, 0, -8 * dir)
  pattern:addTransform(Transform.AddSpeedAngle, 30, 30, 0, 8 * dir)
  pattern:addTransform(Transform.AddSpeedAngle, 30, 60, -0.12, -4 * dir)
  pattern:addTransform(Transform.AddSpeedAngle, 30, 90, 0, 4 * dir)
  pattern:addTransform(Transform.AddSpeedAngle, 30, 120, 0, -8 * dir)
  pattern:addTransform(Transform.AddSpeedAngle, 45, 150, 0, 7 * dir)

  pattern:fire()

  pattern:delete()
end

return SampleB04
