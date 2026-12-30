# @std/bullets/motion

<!-- Written by tools/gen_bindings.py from the typed stubs in data/game/types/std - do not edit by hand; edit the stubs. -->

[Luau API reference](README.md)

`require("@std/bullets/motion")`

How a bullet moves, as a value: built once, fired as often as you like (Shot.fire, obj:emit). It starts as `linear` or `accel` and
may change later with `:after(frames, ...)`, counting from when the bullet is fired. Any number may be an Rng.range.

```lua
Motion.accel{ speed = 5, angle = 90, accel = -0.08, max = 0 }:after(60, Motion.linear{ speed = 5, angle = 135 })
```

Errors: a speed or angle that is neither a number nor a range raises an error; so does a motion with changes given to :after.

## Functions

- `Motion.linear(options: Options): Motion` - Straight on at `speed` toward `angle` (degrees, 0 = right, clockwise).
- `Motion.accel(options: Options): Motion` - Speeding up by `accel` a frame until `max`, turning by `spin` degrees a frame. Without a `max`, a bullet that slows down stops at 0 and one that speeds up has no cap.
- `Motion.change(options: Options): Motion` - For :after only: changes just what is given, leaving the rest as it is.
- `Motion.isMotion(value: any): boolean` - Whether `value` is a motion (made by this module).

## Type `Num`

## Type `Options`

| field | type | |
| --- | --- | --- |
| `speed` | `Num?` |  |
| `angle` | `Num?` |  |
| `accel` | `Num?` |  |
| `max` | `Num?` |  |
| `spin` | `Num?` |  |
| `aim` | `boolean?` | A start: the angle is from the line to the player. A change: relative to the player as it starts. |

## Type `Motion`

| field | type | |
| --- | --- | --- |
| `after` | `(self: Motion, frames: number, motion: Motion) -> Motion` | A copy that changes to `motion` `frames` frames after the bullet is fired. A `linear` there zeroes what it does not set (the old ObjMove_AddPatternA1); `accel` sets all five numbers; `change` only what it gives (ObjMove_AddPatternA2..A5). |
