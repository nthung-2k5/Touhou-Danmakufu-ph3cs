-- The stage's events as signals (@std/signal): connect to them, or wait for them with Flow.await, from any script, the player or a
-- boss step (the old language's @Event). Listeners are called in the order they connected; one that fails is reported and the others
-- still run. The stage drains the native event queue once a frame, before the scripts' tasks, so an object an event names may already
-- be deleted.
--
--   Events.playerHit:connect(function(by) ... end, boss)   -- until the boss is deleted
--   Flow.await(Events.playerSpell)
--
--   shotDeleted(effect, shotDataId, x, y)              an enemy shot was deleted; effect is an Enums.ShotDeleteEffect
--   playerShotDeleted(shot, shotDataId, hitObject, x, y)
--   graze(shot, x, y)
--   playerHit(hitObject)                               the player was hit (a bomb may still save them)
--   playerShootdown()                                  the hit was not saved: a miss
--   playerRebirth()                                    back in play after a miss
--   playerSpell()                                      a bomb was used
--   itemGet(item, type, x, y)
--   itemCollect(item, type, collectType, parameter)
--   itemCancel(item, type, cancelType)
--
-- Every connection is dropped when a stage starts, so listeners never outlive their stage: a player connects in create(), a stage
-- script in initialize().
local Signal = require("@std/signal")

local Events = {}

local NAMES = {
  "shotDeleted", "playerShotDeleted", "graze", "playerHit", "playerShootdown", "playerRebirth", "playerSpell", "itemGet",
  "itemCollect", "itemCancel",
}

for _, name in ipairs(NAMES) do Events[name] = Signal.new() end

-- Called by the stage framework when a stage starts.
function Events.reset()
  for _, name in ipairs(NAMES) do Events[name]:disconnectAll() end
end

return Events
