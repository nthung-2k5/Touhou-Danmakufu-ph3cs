# @std/core/types

<!-- Written by tools/gen_bindings.py from the typed stubs in data/game/types/std - do not edit by hand; edit the stubs. -->

[Luau API reference](README.md)

`require("@std/core/types")`

Plain value helpers: rectangles, colours and 3D vectors are tables with named fields.

```lua
sprite.position = Types.vec2(192, 224)
sprite.color = Types.rgb(255, 128, 64)
sprite.sourceRect = Types.rect(0, 0, 32, 32)   -- x, y, width, height
```

## Functions

- `Types.rect(x: number, y: number, width: number, height: number): Rect` - A rectangle {x, y, width, height}.
- `Types.rectFromLTRB(left: number, top: number, right: number, bottom: number): Rect` - The old script API's rectangle convention: left, top, right, bottom.
- `Types.rgb(r: number, g: number?, b: number?): Rgb` - A colour {r, g, b}, each 0-255. With one number, a grey: Types.rgb(128) is {128, 128, 128}.
- `Types.rgba(r: number, g: number?, b: number?, a: number?): Rgba` - A colour with alpha {r, g, b, a}, each 0-255 (a defaults to 255, opaque). With one number, every part that number, alpha included: Types.rgba(0) is transparent.
- `Types.vec2(x: number, y: number): Vec2` - A vector {x, y}: a 2D object's position or scale.
- `Types.vec3(x: number, y: number?, z: number?): Vec3` - A vector {x, y, z}; z defaults to 0.
- `Types.uv(u: number, v: number): Uv` - Texture coordinates {u, v}, as 0..1 fractions of the texture's width and height.
- `Types.roundEven(value: number): number` - Rounds half to even, as the host's Math.Round does (math.floor(x + 0.5) rounds halves up).
- `Types.truncate(value: number): number` - Cuts the fraction off (towards zero), as a cast to an integer does.
- `Types.clamp(value: number, low: number, high: number): number` - `value` kept within [low, high].

## Type `Rect`

## Type `Rgb`

## Type `Rgba`

A colour with alpha (0 invisible, 255 opaque).

## Type `Vec2`

Where a 2D object is, or its size factor across and down.

## Type `Vec3`

## Type `Uv`

Texture coordinates, as 0..1 fractions of the texture's width and height.

## Type `Task`

A running task (task.spawn, obj:spawn return one); the same as the engine's Task.

| field | type | |
| --- | --- | --- |
| `cancel` | `(self: Task) -> ()` |  |
| `isDone` | `(self: Task) -> boolean` |  |
| `requestStop` | `(self: Task) -> ()` |  |
| `stopRequested` | `(self: Task) -> boolean` |  |
| `whenStopRequested` | `(self: Task) -> { poll: () -> boolean }` |  |

## Type `Waitable`

Something Flow.await can wait for that is not a number, a task, a signal or a function: done once poll() returns true (the values
after it are what the wait returns). A race that drops it calls cancel() if there is one.
