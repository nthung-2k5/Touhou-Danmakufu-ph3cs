# @std/game/player

<!-- Written by tools/gen_bindings.py from the typed stubs in data/game/types/std - do not edit by hand; edit the stubs. -->

[Luau API reference](README.md)

`require("@std/game/player")`

The stage's one player object, created and driven by the stage: it moves with the arrow keys and slow-move key by itself. Firing and
bombing are left to the script: poll @std/engine/actions for shot and bomb and make shots yourself.

```lua
local me = Player.current()
me:setInvincibilityFrame(180)
me.spell += 1
```

## Functions

- `Player.create(): Player` - Creates the stage's player object. There is only one meaningful player per stage.
- `Player.current(): Player` - The stage's player object. (It is nil while none has been made, which a script running inside a stage never sees: typed as present so that `Player.current().x` checks.)

## Type `Player` (also everything in `StgSpriteObject.StgSpriteObject`)

| field | type | |
| --- | --- | --- |
| `life` | `number` |  |
| `spell` | `number` |  |
| `power` | `number` |  |
| `state` | `number` | An Enums.PlayerState (read-only). |
| `deathbombLoss` | `number` | Frames of the deathbomb window lost for every hit (write-only). |
| `deathbombFrames` | `number` | The length of the deathbomb window after a hit, in frames (write-only). |
| `itemCollectLine` | `number` | Items fly to the player while it is at this height or above; -10000 turns it off. |
| `invincibilityFrame` | `number` | Frames of invincibility left (read-only). |
| `setClip` | `(self: Player, left: number, top: number, right: number, bottom: number) -> ()` | The rectangle (frame coordinates) the player stays inside. |
| `setSpeed` | `(self: Player, fast: number, slow: number) -> ()` | How fast the player walks, and how fast while the slow key is held. |
| `setInvincibilityFrame` | `(self: Player, frames: number) -> ()` |  |
| `getSpeed` | `(self: Player) -> (number, number)` | GetPlayerSpeed: how fast the player walks, and how fast with the slow key held. |
| `getClip` | `(self: Player) -> (number, number, number, number)` | GetPlayerClip: the rectangle the player stays inside. Returns left, top, right, bottom. |
| `forbidShot` | `boolean` | SetForbidPlayerShot / SetForbidPlayerSpell: the player cannot shoot / bomb while true (write-only). |
| `forbidSpell` | `boolean` |  |
| `canShoot` | `boolean` | IsPermitPlayerShot: whether the player may shoot right now: not forbidden, and in play (read-only). |
| `canBomb` | `boolean` | IsPermitPlayerSpell: whether the player may bomb right now: not forbidden, and in play or within the deathbomb window. It does not look at the stock or at a bomb that is going on (read-only). |
| `isWaitingLastSpell` | `boolean` | IsPlayerLastSpellWait: the player has been hit and a bomb may still save them (read-only). |
| `callBomb` | `(self: Player) -> boolean` | Calls a bomb as if the bomb key had been pressed: uses up one from the stock and starts the spell (the PlayerSpell event). False when it cannot be called now: bombing is forbidden, the player is not in play, a bomb is already active, or there is none left. |
| `isSpellActive` | `boolean` | IsPlayerSpellActive: a bomb is going on (read-only). |
| `itemScope` | `number` | SetPlayerItemScope: the radius within which the player picks items up (write-only). |
| `grazeWhileInvincible` | `boolean` | SetPlayerInvincibleGraze: whether the player still grazes while invincible (write-only). |
| `eraseShotsOnHit` | `boolean` | SetPlayerIntersectionEraseShot: whether a hit clears the shot that did it (write-only). |
| `stateEndEnabled` | `boolean` | SetPlayerStateEndEnable: whether the player may reach the End state when out of lives (write-only). |
| `shootdownEvent` | `boolean` | SetPlayerShootdownEventEnable: whether a hit sends the shoot-down event (write-only). |
| `downStateFrame` | `number` | SetPlayerDownStateFrame: the frames the player stays down after a hit (write-only). |
| `setRebirthPosition` | `(self: Player, x: number, y: number) -> ()` | SetPlayerRebirthPosition: where the player comes back after a hit. |
| `kill` | `(self: Player) -> ()` | KillPlayer: the player is hit (by nothing in particular). |
| `endSpell` | `(self: Player) -> ()` | The bomb is over; the next one may start. |
| `collider` | `(self: Player, spec: Collider.PlayerSpec) -> ()` | The hit circle (or circles) and the graze ring around it, attached once; they replace the ones there were. player:collider{ hitbox = Collider.circle(1), graze = 20 } |
