-- The stage's events as signals (@std/signal): connect to them, or wait for them with Flow.await, from any script, the player or a
-- boss step. They carry the same values as the on<Event> handlers, which still work; the signals fire right after the handlers.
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
-- Every connection is dropped when a stage starts, so listeners never outlive their stage.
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
