--!strict
-- The stage's events as signals (@std/signal): connect to them, or wait for them with Flow.await, from any script, the player or a
-- boss step (the old language's @Event). Listeners are called in the order they connected; one that fails is reported.
-- Every connection is dropped when a stage starts, so listeners never outlive their stage.
local Signal = require("@std/signal")

local Events = {}
--- (effect, shotDataId, x, y): an enemy shot was deleted; effect is an Enums.ShotDeleteEffect.
Events.shotDeleted = Signal.new()
--- (shot: Shot, shotDataId, hitObject: Enemy | Shot | nil, x, y)
Events.playerShotDeleted = Signal.new()
--- (shot: Shot, x, y)
Events.graze = Signal.new()
--- (hitObject: Shot | Enemy | nil): the player was hit (a bomb may still save them).
Events.playerHit = Signal.new()
--- (): the hit was not saved, a miss.
Events.playerShootdown = Signal.new()
--- (): back in play after a miss.
Events.playerRebirth = Signal.new()
--- (): a bomb was used.
Events.playerSpell = Signal.new()
--- (item: Item, type, x, y)
Events.itemGet = Signal.new()
--- (item: Item, type, collectType, parameter)
Events.itemCollect = Signal.new()
--- (item: Item, type, cancelType)
Events.itemCancel = Signal.new()
--- Called by the stage framework when a stage starts: drops every connection.
function Events.reset(): () end
return Events
