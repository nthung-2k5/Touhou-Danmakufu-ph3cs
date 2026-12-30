-- What both steps share: Rumia's sprite follows her movement (ExRumia.anim picks the pose), and both end the same way. (A module,
-- not a script: ExRumia01 and ExRumiaSpell01 build on it.)
local Class = require("@std/core/class")
local BossStep = require("@std/game/bossscene").BossStep
local Enums = require("@std/core/enums")
local Shot = require("@std/bullets/shot")
local Effects = require("@std/draw/effects")
local Flow = require("@std/core/flow")
local Collider = require("@std/game/collider")

local ExRumiaStep = Class.define(BossStep)

-- Boss hit shapes: 32 for the player's shots, 24 for touching her
function ExRumiaStep:attachColliders()
  self.boss:collider { hurtbox = Collider.circle(32), body = Collider.circle(24) }
end

function ExRumiaStep:initialize()
  -- her pose follows how she moves: the animation file picks it every frame
  self.boss:animate(script.directory() .. "ExRumia.anim")

  -- work belongs to the boss: it ends with her
  self.boss:spawn(self.work, self)
  task.spawn(self.finish, self)

  -- clear every shot on arrival
  Shot.deleteInCircle(Enums.ShotDeleteType.All, Enums.ShotDeleteEffect.ConvertToItem, Enums.ShotOwner.Enemy, 0, 0)
end

-- @MainLoop { yield; } - everything happens in the tasks
function ExRumiaStep:mainLoop()
  while true do yield() end
end

-- TEnd: when her life runs out - explode, clear the shots, wait a moment, close the step
function ExRumiaStep:finish()
  local boss = self.boss
  Flow.await(boss.defeated)

  local ex, ey = boss.x, boss.y
  task.spawn(Effects.explosionA, ex, ey, 10, 0.6)
  Shot.deleteInCircle(Enums.ShotDeleteType.All, Enums.ShotDeleteEffect.ConvertToItem, Enums.ShotOwner.Enemy, 0, 0)
  boss:delete()

  task.wait(30)
  if self.circle then Flow.await(self.circle) end -- a spell card stays until its magic circle is gone

  script.close()
end

return ExRumiaStep
