-- The stage's events as signals (@std/core/signal): connect to them, or wait for them with Flow.await, from any script, the player or a
-- boss step (the old language's @Event). Listeners are called in the order they connected; one that fails is reported and the others
-- still run. The stage drains the native event queue once a frame, before the scripts' tasks, so an object an event names may already
-- be deleted: check isDeleted. The objects are the usual Shot, Enemy and Item objects, and == tells whether one is yours.
--
--   Events.playerHit:connect(function(by) ... end, boss)   -- until the boss is deleted
--   Flow.await(Events.playerSpell)
--   local grazes = Events.graze:stream()                   -- for a loop that must see every one, several a frame included
--
--   shotDeleted(effect, shotDataId, x, y)              an enemy shot was deleted; effect is an Enums.ShotDeleteEffect
--   playerShotDeleted(shot, shotDataId, hitObject, x, y)   hitObject is the Enemy or Shot it hit, or nil
--   graze(shot, x, y)
--   playerHit(hitObject)                               the player was hit (a bomb may still save them) by this Shot or Enemy, or nil
--   playerShootdown()                                  the hit was not saved: a miss
--   playerRebirth()                                    back in play after a miss
--   playerSpell()                                      a bomb was used
--   itemGet(item, type, x, y)
--   itemCollect(item, type, collectType, parameter)
--   itemCancel(item, type, cancelType)
--
-- Three more are asked before the thing happens, not told afterwards. The listener gets an attempt: attempt:cancel() stops it, and
-- where it costs something `cost` says how much. They are called on the spot, so the listener cannot wait, and awaiting one is too late
-- to change it.
--
--   playerHitting(attempt)    something touches the player: attempt.by (a Shot, an Enemy or nil)
--   playerMissing(attempt)    the deathbomb window ran out: attempt.cost lives (1)
--   playerBombing(attempt)    a bomb is called, even with none in stock: attempt.cost bombs (1)
--
--   Events.playerMissing:connect(function(miss) miss.cost = 0 end, boss)   -- goes down, but keeps the life
--
-- Every connection is dropped when a stage starts, so listeners never outlive their stage: a player connects in create(), a stage
-- script in initialize().
local Signal = require("@std/core/signal")

local Events = {}

local NAMES = {
  "shotDeleted", "playerShotDeleted", "graze", "playerHit", "playerShootdown", "playerRebirth", "playerSpell", "itemGet",
  "itemCollect", "itemCancel", "playerHitting", "playerMissing", "playerBombing",
}

for _, name in ipairs(NAMES) do Events[name] = Signal.new() end

-- Called by the stage framework when a stage starts.
function Events.reset()
  for _, name in ipairs(NAMES) do Events[name]:disconnectAll() end
end

return Events
