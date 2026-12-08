--!strict
-- The stage's events as signals (@std/signal): connect to them, or wait for them with Flow.await, from any script, the player or a
-- boss step. They carry the same values as the on<Event> handlers, which still work; the signals fire right after the handlers.
-- Every connection is dropped when a stage starts, so listeners never outlive their stage.
local Signal = require("@std/signal")

local Events = {}
--- (effect, shotDataId, x, y): an enemy shot was deleted; effect is an Enums.ShotDeleteEffect.
Events.shotDeleted = Signal.new()
--- (shot, shotDataId, hitObject, x, y)
Events.playerShotDeleted = Signal.new()
--- (shot, x, y)
Events.graze = Signal.new()
--- (hitObject): the player was hit (a bomb may still save them).
Events.playerHit = Signal.new()
--- (): the hit was not saved, a miss.
Events.playerShootdown = Signal.new()
--- (): back in play after a miss.
Events.playerRebirth = Signal.new()
--- (): a bomb was used.
Events.playerSpell = Signal.new()
--- (item, type, x, y)
Events.itemGet = Signal.new()
--- (item, type, collectType, parameter)
Events.itemCollect = Signal.new()
--- (item, type, cancelType)
Events.itemCancel = Signal.new()
--- Called by the stage framework when a stage starts: drops every connection.
function Events.reset(): () end
return Events
