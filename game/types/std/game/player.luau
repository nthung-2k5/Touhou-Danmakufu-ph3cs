--!strict
-- The stage's one player object, created and driven by the stage: it moves with the arrow keys and slow-move key by itself. Firing and
-- bombing are left to the script: poll @std/engine/actions for shot and bomb and make shots yourself.
--
--     local me = Player.current()
--     me:setInvincibilityFrame(180)
--     me.spell += 1
local StgSpriteObject = require("@std/game/stgsprite")
local Collider = require("@std/game/collider")

export type Player = StgSpriteObject.StgSpriteObject & {
  life: number,
  spell: number,
  power: number,
  --- An Enums.PlayerState (read-only).
  state: number,
  --- Frames of the deathbomb window lost for every hit (write-only).
  deathbombLoss: number,
  --- The length of the deathbomb window after a hit, in frames (write-only).
  deathbombFrames: number,
  --- Items fly to the player while it is at this height or above; -10000 turns it off.
  itemCollectLine: number,
  --- Frames of invincibility left (read-only).
  invincibilityFrame: number,
  --- The rectangle (frame coordinates) the player stays inside.
  setClip: (self: Player, left: number, top: number, right: number, bottom: number) -> (),
  --- How fast the player walks, and how fast while the slow key is held.
  setSpeed: (self: Player, fast: number, slow: number) -> (),
  setInvincibilityFrame: (self: Player, frames: number) -> (),
  --- GetPlayerSpeed: how fast the player walks, and how fast with the slow key held.
  getSpeed: (self: Player) -> (number, number),
  --- GetPlayerClip: the rectangle the player stays inside. Returns left, top, right, bottom.
  getClip: (self: Player) -> (number, number, number, number),
  --- SetForbidPlayerShot / SetForbidPlayerSpell: the player cannot shoot / bomb while true (write-only).
  forbidShot: boolean,
  forbidSpell: boolean,
  --- IsPermitPlayerShot: whether the player may shoot right now: not forbidden, and in play (read-only).
  canShoot: boolean,
  --- IsPermitPlayerSpell: whether the player may bomb right now: not forbidden, and in play or within the deathbomb window. It does not look at the stock or at a bomb that is going on (read-only).
  canBomb: boolean,
  --- IsPlayerLastSpellWait: the player has been hit and a bomb may still save them (read-only).
  isWaitingLastSpell: boolean,
  --- Calls a bomb as if the bomb key had been pressed: uses up one from the stock and starts the spell (the PlayerSpell event). False
  --- when it cannot be called now: bombing is forbidden, the player is not in play, a bomb is already active, or there is none left.
  callBomb: (self: Player) -> boolean,
  --- IsPlayerSpellActive: a bomb is going on (read-only).
  isSpellActive: boolean,
  --- SetPlayerItemScope: the radius within which the player picks items up (write-only).
  itemScope: number,
  --- SetPlayerInvincibleGraze: whether the player still grazes while invincible (write-only).
  grazeWhileInvincible: boolean,
  --- SetPlayerIntersectionEraseShot: whether a hit clears the shot that did it (write-only).
  eraseShotsOnHit: boolean,
  --- SetPlayerStateEndEnable: whether the player may reach the End state when out of lives (write-only).
  stateEndEnabled: boolean,
  --- SetPlayerShootdownEventEnable: whether a hit sends the shoot-down event (write-only).
  shootdownEvent: boolean,
  --- SetPlayerDownStateFrame: the frames the player stays down after a hit (write-only).
  downStateFrame: number,
  --- SetPlayerRebirthPosition: where the player comes back after a hit.
  setRebirthPosition: (self: Player, x: number, y: number) -> (),
  --- KillPlayer: the player is hit (by nothing in particular).
  kill: (self: Player) -> (),
  --- The bomb is over; the next one may start.
  endSpell: (self: Player) -> (),
  --- The hit circle (or circles) and the graze ring around it, attached once; they replace the ones there were.
  --- player:collider{ hitbox = Collider.circle(1), graze = 20 }
  collider: (self: Player, spec: Collider.PlayerSpec) -> (),
}

local Player = {}
--- Creates the stage's player object. There is only one meaningful player per stage.
function Player.create(): Player return nil :: any end
--- The stage's player object. (It is nil while none has been made, which a script running inside a stage never sees: typed as present so
--- that `Player.current().x` checks.)
function Player.current(): Player return nil :: any end
return Player
