-- What both steps share: Rumia's sprite follows her movement, and both end the same way. (A module, not a script: ExRumia01 and
-- ExRumiaSpell01 build on it.)
local Class = require("@std/class")
local BossStep = require("@std/bossscene").BossStep
local Types = require("@std/types")
local Enums = require("@std/enums")
local Deg = require("@std/deg")
local Shot = require("@std/shot")
local Effects = require("@std/effects")

local ExRumiaStep = Class.define(BossStep)

-- The spell card poses "concentrating" while this is set.
ExRumiaStep.concentrationMotion = false

function ExRumiaStep:initialize()
  task.spawn(self.work, self)
  task.spawn(self.render, self)
  task.spawn(self.finish, self)

  -- clear every shot on arrival
  Shot.deleteInCircle(Enums.ShotDeleteType.All, Enums.ShotDeleteEffect.ConvertToItem, Enums.ShotOwner.Enemy, 0, 0)
end

-- @MainLoop { yield; } - everything happens in the tasks
function ExRumiaStep:mainLoop()
  while true do yield() end
end

-- The pose to show while standing still.
function ExRumiaStep:standingPose() return Types.rectFromLTRB(64, 1, 127, 64) end

-- TRender: pose from the movement direction
function ExRumiaStep:render()
  local boss = self.boss
  boss:setTexture(script.directory() .. "ExRumia.png")

  while not boss.isDeleted do
    local angle = boss.directionAngle
    local speed = boss.speed
    if speed == 0 then
      boss:setSourceRect(self:standingPose())
    elseif Deg.cos(angle) > 0 then
      boss:setSourceRect(Types.rectFromLTRB(192, 1, 255, 64))
    elseif Deg.cos(angle) < 0 then
      boss:setSourceRect(Types.rectFromLTRB(128, 1, 191, 64))
    end
    boss:setDestCenter()

    yield()
  end
end

-- TEnd: when her life runs out - explode, clear the shots, wait a moment, close the step
function ExRumiaStep:finish()
  local boss = self.boss
  while boss.life > 0 do yield() end

  local ex, ey = boss.x, boss.y
  task.spawn(Effects.explosionA, ex, ey, 10, 0.6)
  Shot.deleteInCircle(Enums.ShotDeleteType.All, Enums.ShotDeleteEffect.ConvertToItem, Enums.ShotOwner.Enemy, 0, 0)
  boss:delete()

  task.wait(30)

  script.close()
end

return ExRumiaStep
