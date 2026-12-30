--@kind single
--@title MySpell
--@text A spell card with a magic circle

-- A spell card: a boss attack with a timer and a bonus, paid when the player gets through without being hit or bombing. The boss flies
-- to the top centre and fires a fan of shots that sweeps from side to side.
local BossStep = require("@std/game/bossscene").BossStep
local DS = require("@std/bullets/ds")
local Shot = require("@std/bullets/shot")
local Stage = require("@std/game/stage")
local Motion = require("@std/bullets/motion")
local Shape = require("@std/bullets/shape")
local Collider = require("@std/game/collider")
local Flow = require("@std/core/flow")
local MagicCircle = require("./MagicCircle") -- yours to change, or to leave out

local MySpell = BossStep.define({
  spell = true,
  life = 300,
  timer = 40,     -- seconds
  bonus = 100000,
})

function MySpell:initialize()
  self.circle = task.spawn(MagicCircle.run, self.scene)
  self.boss:moveTo(Stage.frameWidth() / 2, 90, 60)
end

function MySpell:mainLoop()
  local boss = self.boss
  -- The boss can be hurt by the player's shots and hurts the player on contact
  boss:collider { hurtbox = Collider.circle(32), body = Collider.circle(24) }
  task.wait(60) -- wait until the boss has arrived

  local turn = 0
  while boss.life > 0 do
    local sweep = 90 + math.sin(turn * 0.15) * 50
    Shot.fire(boss.x, boss.y, {
      style = DS.RICE_S_BLUE, delay = 10, shape = Shape.spread{ n = 7, arc = 72 }, motion = Motion.linear{ speed = 2, angle = sweep },
    })
    turn += 1

    for _ = 1, 8 do
      if boss.life <= 0 then break end
      yield()
    end
  end

  boss:delete()
  Flow.await(self.circle) -- closing the script would cut its animation off
  script.close()
end

return MySpell
