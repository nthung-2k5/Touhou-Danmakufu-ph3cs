--@kind single
--@title MyAttack
--@text A ring of shots every 40 frames

-- A boss attack: the boss flies to the top centre and fires a ring of shots at the player every 40 frames.
local Class = require("@std/core/class")
local BossStep = require("@std/game/bossscene").BossStep
local DS = require("@std/bullets/ds")
local Shot = require("@std/bullets/shot")
local Stage = require("@std/game/stage")
local Motion = require("@std/bullets/motion")
local Shape = require("@std/bullets/shape")
local Collider = require("@std/game/collider")

local MyAttack = Class.define(BossStep)

-- The boss's life; the boss scene reads these fields before the step starts
MyAttack.life = 300

function MyAttack.new() return setmetatable({}, MyAttack) end

function MyAttack:initialize()
  self.boss:moveTo(Stage.frameWidth() / 2, 90, 60)
end

function MyAttack:mainLoop()
  local boss = self.boss
  -- The boss can be hurt by the player's shots and hurts the player on contact
  boss:collider { hurtbox = Collider.circle(32), body = Collider.circle(24) }
  task.wait(60) -- wait until the boss has arrived

  while boss.life > 0 do
    -- Twelve shots in a ring, the first one aimed at the player
    Shot.fire(boss.x, boss.y, {
      style = DS.BALL_M_RED, delay = 15, shape = Shape.ring{ n = 12 }, motion = Motion.linear{ speed = 2.5, aim = true },
    })

    for _ = 1, 40 do
      if boss.life <= 0 then break end
      yield()
    end
  end

  boss:delete()
  script.close()
end

return MyAttack
