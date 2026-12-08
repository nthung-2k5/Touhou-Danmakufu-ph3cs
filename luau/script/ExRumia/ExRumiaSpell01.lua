--@kind single
--@title 星符「ミッドナイトレヴァリエ」
--@text Exルーミア最初のスペルカード：[r]星符「ミッドナイトレヴァリエ」
--@image ./ExRumia(星符「ミッドナイトレヴァリエ」).jpg
--@background script/default_system/Default_Background_IceMountain.txt

-- ExRumiaSpell01: "Star Sign - Midnight Reverie", Rumia's first spell card. Played on its own it is a boss step of the stage (the
-- engine runs it in a boss scene); ExRumiaPlural plays it after ExRumia01.
local Class = require("@std/class")
local Types = require("@std/types")
local ExRumiaStep = require("./ExRumiaStep")
local DS = require("@std/ds")
local Stage = require("@std/stage")
local Shot = require("@std/shot")
local Flow = require("@std/flow")
local Motion = require("@std/motion")
local Rng = require("@std/rng")
local Style = require("@std/style")

local ExRumiaSpell01 = Class.define(ExRumiaStep)

ExRumiaSpell01.life = 300
ExRumiaSpell01.timerSeconds = 60
ExRumiaSpell01.spellScore = 30000

function ExRumiaSpell01.new() return setmetatable({}, ExRumiaSpell01) end

function ExRumiaSpell01:initialize()
  self.boss:setDamageRate(0.1, 0.1) -- takes only 10% damage
  ExRumiaStep.initialize(self)
  self:attachColliders() -- (the original registered the hit circles in @MainLoop, from the first frame)
end

function ExRumiaSpell01:standingPose()
  if self.concentrationMotion then return Types.rectFromLTRB(64, 1, 127, 64) end
  return Types.rectFromLTRB(1, 1, 64, 64)
end

function ExRumiaSpell01:work()
  local boss = self.boss
  local cx = Stage.frameWidth() / 2
  Flow.await(boss:moveTo(cx, 60, 60))

  self:startSpell()

  -- (this task belongs to the boss: the loop ends with her, and so do the shot tasks it spawns)
  while true do
    task.wait(90)
    task.spawn(self.shotBlue, self, 0, 135)
    task.spawn(self.shotBlue, self, 180, 45)

    task.wait(160)
    task.spawn(self.shotRed, self, 0, 90)
    task.spawn(self.shotRed, self, 180, 90)

    task.wait(50)
    self.concentrationMotion = true

    task.wait(100)
    self.concentrationMotion = false
  end
end

function ExRumiaSpell01:shotBlue(angle1, angle2)
  self:bigBall(angle1, angle2, DS.BALL_L_BLUE, DS.BALL_S_BLUE)
end

function ExRumiaSpell01:shotRed(angle1, angle2)
  self:bigBall(angle1, angle2, DS.BALL_L_RED, DS.BALL_S_RED)
end

-- The small shots a ball throws: a random speed and direction each
local THROWN = Motion.linear{ speed = Rng.range(0.5, 1.5), angle = Rng.angle() }

-- A big ball that slows, turns after 60 frames, and keeps throwing small shots in random directions
function ExRumiaSpell01:bigBall(angle1, angle2, bigGraphic, smallGraphic)
  local boss = self.boss
  local motion = Motion.accel{ speed = 5, angle = angle1, accel = -0.08, max = 0 }:after(60, Motion.linear{ speed = 5, angle = angle2 })
  local ball = Shot.fireOne(boss.x, boss.y, { style = bigGraphic, motion = motion })

  task.wait(60)

  -- One shot a frame for 300 frames, for as long as the ball exists (nothing, if the shot cap stopped the ball being made)
  ball:emit{ times = 300, style = Style.new{ graphic = smallGraphic, delay = 60 }, motion = THROWN }
end

return ExRumiaSpell01
