-- The shared start of SampleA01-A03 (and the other samples): a boss that flies in to (centre, restY) over 60 frames, with a 500-life
-- request (the old @Event EV_REQUEST_LIFE) and its hit circles. Each sample supplies its attack. (A module, not a script.)
local Class = require("@std/core/class")
local BossStep = require("@std/game/bossscene").BossStep
local Types = require("@std/core/types")
local Stage = require("@std/game/stage")
local Collider = require("@std/game/collider")

local SampleBoss = Class.define(BossStep)

-- The boss's life (the old @Event EV_REQUEST_LIFE answer)
SampleBoss.life = 500

-- Where the boss settles (y); x is the centre of the playfield.
SampleBoss.restY = 60

-- Frames the script goes on for after the boss is down (for an effect that fades away)
SampleBoss.closeDelay = 0

-- Called once per frame with the boss position.
function SampleBoss:attack(ex, ey) end

function SampleBoss:initialize()
  -- The boss object (with its life) is made by the boss scene wrapping this script. Boss image: the 64x64 cell at (64,1), drawn centred
  self.boss:setTexture(script.directory() .. "ExRumia.png")
  self.boss:setSourceRect(Types.rectFromLTRB(64, 1, 127, 64))
  self.boss:setDestCenter()

  -- Hit circles: 32 for player shots, 24 for touching the boss - attached once, they follow her
  self.boss:collider { hurtbox = Collider.circle(32), body = Collider.circle(24) }

  -- Move to (cx, restY) over 60 frames
  self.boss:moveTo(Stage.frameWidth() / 2, self.restY, 60)
end

function SampleBoss:mainLoop()
  local boss = self.boss
  while true do
    local ex, ey = boss.x, boss.y

    self:attack(ex, ey)

    if boss.life <= 0 then
      -- Life 0: finish at once (a real script would play an explosion task first)
      boss:delete()
      if self.closeDelay > 0 then task.wait(self.closeDelay) end
      script.close()
      return
    end

    yield()
  end
end

return SampleBoss
