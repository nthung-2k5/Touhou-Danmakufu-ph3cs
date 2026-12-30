--@kind single
--@title SampleB03
--@text SampleB03: ObjPatternShot Transforms 2 : Transform Harder

-- SampleB03: harder transforms - a ring that decelerates in steps, changes graphic/blend and re-aims.
local Class = require("@std/core/class")
local SampleBoss = require("./SampleBoss")
local DS = require("@std/bullets/ds")
local Deg = require("@std/math/deg")
local Enums = require("@std/core/enums")
local Stage = require("@std/game/stage")
local Player = require("@std/game/player")
local StgObject = require("@std/game/stgobject")
local PatternShot = require("@std/bullets/patternshot")

local Pattern, Transform = PatternShot.Pattern, PatternShot.Transform

local SampleB03 = Class.define(SampleBoss)
SampleB03.restY = 120

function SampleB03.new() return setmetatable({}, SampleB03) end

function SampleB03:initialize()
  SampleBoss.initialize(self)
  Player.current():setInvincibilityFrame(600000)
  task.spawn(self.shots, self)
end

function SampleB03:shots()
  local boss = self.boss
  local pattern = PatternShot.create()

  pattern.parent = boss
  pattern.pattern = Pattern.Ring
  pattern.delay = 12
  pattern.graphic = DS.BALL_S_RED
  pattern:setSpeed(2, 1.2)
  pattern:setShotCount(16, 1)
  pattern.initialBlend = Enums.BlendMode.AddArgb

  pattern:addTransform(Transform.Wait, 20)
  pattern:addTransform(Transform.NDecelChange, 25, 5, 1, 2.7, 10.12) -- think of Aunn's first spell
  pattern:addTransform(Transform.AddPatternA1, 0, 0, StgObject.NO_CHANGE)
  pattern:addTransform(Transform.Wait, 60)
  pattern:addTransform(Transform.BlendChange, Enums.BlendMode.Alpha)
  pattern:addTransform(Transform.GraphicChange, DS.RICE_S_RED)
  pattern:addTransform(Transform.ToSpeedAngle, 60, 1.8, StgObject.NO_CHANGE)

  task.wait(60)

  local frame = 0
  while boss.life > 0 do
    pattern:setAngle(Stage.rand(0, 360), 0)

    pattern:setTransform(1, Transform.NDecelChange, 25, 5, 1, 2.7, 14 * Deg.sin(frame * 6))

    pattern:fire()

    frame = frame + 1
    task.wait(4)
  end
end

return SampleB03
