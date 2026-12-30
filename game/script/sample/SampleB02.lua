--@kind single
--@title SampleB02
--@text SampleB02: ObjPatternShot Transforms 1

-- SampleB02: pattern transforms - arrows that wait, accelerate and curve.
local Class = require("@std/core/class")
local SampleBoss = require("./SampleBoss")
local DS = require("@std/bullets/ds")
local Deg = require("@std/math/deg")
local Stage = require("@std/game/stage")
local PatternShot = require("@std/bullets/patternshot")

local Pattern, Transform = PatternShot.Pattern, PatternShot.Transform

local SampleB02 = Class.define(SampleBoss)
SampleB02.restY = 120

function SampleB02.new() return setmetatable({}, SampleB02) end

function SampleB02:initialize()
  SampleBoss.initialize(self)
  task.spawn(self.shots, self)
end

function SampleB02:shots()
  local boss = self.boss
  local pattern = PatternShot.create()

  pattern.parent = boss
  pattern.pattern = Pattern.Arrow
  pattern.delay = 12
  pattern.graphic = DS.SCALE_BLUE
  pattern:setSpeed(1.5, 1.2)
  pattern:setShotCount(3, 5)

  pattern:addTransform(Transform.Wait, 20)
  pattern:addTransform(Transform.AddSpeedAngle, 900, 0, 0.015, 0)
  pattern.shootRadius = 32

  task.wait(60)

  local frame = 0
  while boss.life > 0 do
    pattern:setAngle(Stage.rand(0, 360), 6)

    local angularVelocity = 6.4 * Deg.sin(frame * 8)
    pattern:setTransform(2, Transform.AngularMove, 30, angularVelocity, 2)

    pattern:fire()

    frame = frame + 1
    task.wait(10)
  end
end

return SampleB02
