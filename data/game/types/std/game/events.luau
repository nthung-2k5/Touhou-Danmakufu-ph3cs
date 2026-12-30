--!strict
-- The stage's events as signals (@std/core/signal): connect to them, or wait for them with Flow.await, from any script, the player or a
-- boss step (the old language's @Event). Listeners are called in the order they connected; one that fails is reported.
-- Every connection is dropped when a stage starts, so listeners never outlive their stage.
--
--     Events.playerShootdown:connect(function() Sound.playSe(script.directory() .. "down.wav") end)
--     Flow.await(Events.playerSpell)   -- a task waits for the next bomb
local Signal = require("@std/core/signal")

--- What a listener of playerHitting, playerMissing and playerBombing gets. It is asked on the spot: it cannot wait first.
export type PlayerAttempt = {
  --- playerHitting: the Shot or Enemy that touches the player, or nil if it is unknown.
  by: any,
  --- playerMissing: the lives it costs; playerBombing: the bombs (1 unless a listener changes it, 0 or more).
  cost: number,
  --- Whether a listener cancelled it (read-only; use cancel).
  cancelled: boolean,
  --- It does not happen, costs nothing and sends no event.
  cancel: (self: PlayerAttempt) -> (),
}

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
--- (attempt: PlayerAttempt): something is about to hit the player. Cancelled, the player is not hit; the shot is still erased as
--- after any touch, unless eraseShotsOnHit is false. Called every frame while something that stays (a laser, an enemy) touches it.
Events.playerHitting = Signal.new()
--- (attempt: PlayerAttempt): the deathbomb window ran out, the player is about to go down. With cost 0 it goes down and keeps the
--- life; cancelled, it plays on where it is.
Events.playerMissing = Signal.new()
--- (attempt: PlayerAttempt): a bomb is called, by the key or callBomb, even with none in stock: with cost 0 it goes off all the same.
--- Not called while bombing is forbidden or a bomb is active.
Events.playerBombing = Signal.new()
--- Called by the stage framework when a stage starts: drops every connection.
function Events.reset(): () end
return Events
