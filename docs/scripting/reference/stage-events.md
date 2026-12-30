---
id: DOC-028
title: "Stage events"
type: reference
track: none
audience: gameplay-programmer
build_scope: runtime
version: "develop (engine 1.4.0.1, scripting API 1.0.0)"
prerequisites: [../concepts/frame-lifecycle.md]
related: [../guides/events.md, ../guides/boss-fights.md]
---

<!-- page: DOC-028 -->
# Stage events

The signals of `Events` (C#) and `@std/game/events` (Luau). Recipes are in [React to stage events](../guides/events.md).

## Every stage event

| C# | Luau | Value (C#) | Arguments (Luau) | Old event | When |
| --- | --- | --- | --- | --- | --- |
| `ShotDeleted` | `shotDeleted` | `(Shot, Effect, ShotDataId, X, Y)` | `effect, shotDataId, x, y` | `EV_DELETE_SHOT_IMMEDIATE`, `_FADE`, `_TO_ITEM` | the game removes an enemy shot; a laser reports several, one for each item spot along it |
| `PlayerShotDeleted` | `playerShotDeleted` | `(Shot, ShotDataId, Hit, X, Y)` | `shot, shotDataId, hitObject, x, y` | `EV_DELETE_SHOT_PLAYER` | a player shot ends; the hit is the enemy or enemy shot it met, or null / nil |
| `Graze` | `graze` | `(Shot, X, Y)` | `shot, x, y` | `EV_GRAZE` | the player grazes a shot |
| `PlayerHit` | `playerHit` | `StgObject?` | `hitObject` | `EV_HIT` | the player is hit and the deathbomb window opens; null / nil if what hit is unknown |
| `PlayerShootdown` | `playerShootdown` | none | none | `EV_PLAYER_SHOOTDOWN` | the window ran out: a life is lost |
| `PlayerRebirth` | `playerRebirth` | none | none | `EV_PLAYER_REBIRTH` | the player is back in play |
| `PlayerSpell` | `playerSpell` | none | none | `EV_PLAYER_SPELL` | the player bombs |
| `ItemGet` | `itemGet` | `(Item, Type, X, Y)` | `item, type, x, y` | `EV_GET_ITEM` | the player touches an item |
| `ItemCollect` | `itemCollect` | `(Item, Type, CollectType, Parameter)` | `item, type, collectType, parameter` | `EV_COLLECT_ITEM` | an item starts flying to the player |
| `ItemCancel` | `itemCancel` | `(Item, Type, CancelType)` | `item, type, cancelType` | `EV_CANCEL_ITEM` | an item stops flying to the player |

Deleting an object yourself raises no event.

## Asked before it happens

These three do not report something: the engine asks first, and the listener may stop it or change its cost. How to use them:
[Stop a hit, or make it free](../guides/players.md#stop-a-hit-or-make-it-free).

| C# | Luau | Value | When | If cancelled |
| --- | --- | --- | --- | --- |
| `PlayerHitting` | `playerHitting` | `HitAttempt`: `By` / `by` | something touches the player, who is in play and not invincible | the player is not hit |
| `PlayerMissing` | `playerMissing` | `MissAttempt`: `LifeCost` / `cost` | the deathbomb window ran out | the player plays on where it is |
| `PlayerBombing` | `playerBombing` | `BombAttempt`: `Cost` / `cost` | a bomb is called, by the key or a script, **even with none in stock**; not while bombing is forbidden or a bomb is active | no bomb; after a hit, the window runs on |

- `Cancel()` / `attempt:cancel()` stops it: it costs nothing and sends no event. Otherwise `PlayerHit`, `PlayerShootdown` or `PlayerSpell` follows as usual.
- The cost is 1 unless a listener changes it, and 0 or more. With several listeners, one that cancels is enough, and the last cost set counts.
- They are called **at once, in the middle of the frame**. The listener cannot wait first, and waiting for the signal itself is too late to change anything.
- After a cancelled hit the shot is still erased, as after any touch (`SetEraseShotOnHit` / `eraseShotsOnHit`). A laser or an enemy stays, and asks again every frame.
- A listener that causes the same thing again (`Kill()` in `PlayerHitting`) is not asked about it: that one does nothing.
- A package cannot end its stage from one of these listeners. Do it in a task, after a wait.

## Boss step callbacks

These belong to a [boss step](../guides/boss-fights.md), not to the stage.

| C# method of `BossStep` | Luau, `self.scene:connect(name, f)` | Old event | When |
| --- | --- | --- | --- |
| `OnSpellStarted()` | `"spellStarted"` | `EV_START_BOSS_SPELL` | the step becomes a spell card: right after `Initialize`, or inside `StartSpell()` |
| `OnTimeout()` | `"timeout"` | `EV_TIMEOUT` | the timer ran out; the bosses' life has just been set to 0 |
| `OnSpellGained(bonus)` | `"spellGained"` | `EV_GAIN_SPELL` | the spell card is captured; the bonus is already in the score |
| `OnStepEnded()` | `"stepEnded"` | `EV_END_BOSS_STEP` | the bosses are deleted; not called if the stage is stopped mid-step |

In C#, code outside the step uses the events of `BossScene`: `SpellStarted`, `SpellGained` and `StepEnded`.

## Pause events (C# only)

| C# | Old event | When |
| --- | --- | --- |
| `Events.PauseEnter` | `EV_PAUSE_ENTER` | the engine's pause menu comes up |
| `Events.PauseLeave` | `EV_PAUSE_LEAVE` | the player carries on; not when stopping or restarting from the menu |

- They fire at once, outside the stage's frames. A replay never pauses: **nothing in them may change the game**.
- A package that pauses its stage itself gets neither. Luau has none.

## Delivery rules

- Events (but not [those asked before](#asked-before-it-happens)) are queued as things happen and fired **at the start of the next frame**, before any script task runs.
- Listeners are called in the order they connected. One that throws or raises an error is logged, and the others still run.
- A task a listener starts runs at once, up to its first wait.
- **An object in an event may already be deleted.** Test `IsDeleted` / `isDeleted`. A deleted object ignores every call.
- Objects in events compare equal (`==`) to your own variables for the same object. As a Luau table key use `object.handle`.
- Waiting for the signal itself gives only the first fire of a frame. A stream (`Events.Graze.Stream()`, `Events.graze:stream()`) keeps each one.
- **Every connection is dropped when a stage starts.** Connect in `Initialize` / `initialize`, a player in `Create` / `create()`.
