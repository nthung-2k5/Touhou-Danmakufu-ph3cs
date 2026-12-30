# @std/game/events

<!-- Written by tools/gen_bindings.py from the typed stubs in data/game/types/std - do not edit by hand; edit the stubs. -->

[Luau API reference](README.md)

`require("@std/game/events")`

The stage's events as signals (@std/core/signal): connect to them, or wait for them with Flow.await, from any script, the player or a
boss step (the old language's @Event). Listeners are called in the order they connected; one that fails is reported.
Every connection is dropped when a stage starts, so listeners never outlive their stage.

```lua
Events.playerShootdown:connect(function() Sound.playSe(script.directory() .. "down.wav") end)
Flow.await(Events.playerSpell)   -- a task waits for the next bomb
```

## Functions

- `Events.reset()` - Called by the stage framework when a stage starts: drops every connection.

## Type `PlayerAttempt`

What a listener of playerHitting, playerMissing and playerBombing gets. It is asked on the spot: it cannot wait first.

| field | type | |
| --- | --- | --- |
| `by` | `any` | playerHitting: the Shot or Enemy that touches the player, or nil if it is unknown. |
| `cost` | `number` | playerMissing: the lives it costs; playerBombing: the bombs (1 unless a listener changes it, 0 or more). |
| `cancelled` | `boolean` | Whether a listener cancelled it (read-only; use cancel). |
| `cancel` | `(self: PlayerAttempt) -> ()` | It does not happen, costs nothing and sends no event. |
