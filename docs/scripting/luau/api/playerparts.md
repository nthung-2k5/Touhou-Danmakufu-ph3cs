# @std/game/playerparts

<!-- Written by tools/gen_bindings.py from the typed stubs in data/game/types/std - do not edit by hand; edit the stubs. -->

[Luau API reference](README.md)

`require("@std/game/playerparts")`

The parts a player script is configured from, instead of hand-written state machines: the burst shot controller and the movement
speeds; bombs are scenes (@std/core/scene). RumiaPlayer uses all of them.

```lua
local Parts = require("@std/game/playerparts")
local shot = Parts.burst {
  period = 5, length = 30, offsetY = -16,
  unfocused = { { speed = 15, angle = 270, damage = 1.7, penetration = 3, graphic = 1 }, ... },
  focused = { ... },
}
task.spawn(shot.run, shot, player)            -- fires for as long as the task runs
```

## Functions

- `Parts.burst(options: BurstOptions): Burst` - A burst shot controller. Pressing shot starts a burst of `length` frames firing a volley every `period` frames; a tap still fires a whole burst, and holding shot through a burst starts the next one right after it.
- `Parts.movement(player: Player.Player, options: { speed: number, focused: number? })` - Sets the player's speeds in px/frame: normal and focused (the normal one if left out).

## Type `VolleyShot`

One player shot of a volley: speed in px/frame, angle in degrees.

## Type `BurstOptions`

| field | type | |
| --- | --- | --- |
| `period` | `number` | Frames between volleys (a volley on the burst's first frame, then every `period`). |
| `length` | `number` | Frames a burst lasts. |
| `offsetX` | `number?` | Where the shots start, relative to the player. |
| `offsetY` | `number?` |  |
| `unfocused` | `{ VolleyShot }?` | The volley fired while focus is not held, and the one while it is (the unfocused one if left out). |
| `focused` | `{ VolleyShot }?` |  |
| `onFocusedBurst` | `(() -> ())?` | Called every frame of a burst while focused. |
| `onUnfocused` | `(() -> ())?` | Called every frame the controller works while not focused. |

## Type `Burst`

| field | type | |
| --- | --- | --- |
| `period` | `number` |  |
| `length` | `number` |  |
| `frame` | `number` | Frames into the burst (-1: not firing). |
| `queued` | `boolean` | Another burst starts when this one ends (shot held through it). |
| `step` | `(self: Burst, player: Player.Player) -> ()` | One frame of the controller: nothing while the player is not in its normal state. |
| `isFiring` | `(self: Burst) -> boolean` | True while a burst is on. |
| `run` | `(self: Burst, player: Player.Player) -> ()` | Works every frame, forever: run it as a task. |
