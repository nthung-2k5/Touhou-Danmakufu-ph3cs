# @std/bullets/style

<!-- Written by tools/gen_bindings.py from the typed stubs in data/game/types/std - do not edit by hand; edit the stubs. -->

[Luau API reference](README.md)

`require("@std/bullets/style")`

How a bullet looks: a graphic of the loaded shot sheet (a DS id) and the frames of its spawn effect. A bare graphic id works
anywhere a style is asked for.

```lua
local Small = Style.new{ graphic = DS.BALL_S_BLUE, delay = 60 }
```

## Functions

- `Style.new(options: { graphic: number, delay: number? }): Style` - A style: the graphic (a DS id) and the frames of its spawn effect (`delay`, 0 by default).
- `Style.resolve(style: Style | number): (number, number)` - The graphic and delay of a style or a bare id.

## Type `Style`

| field | type | |
| --- | --- | --- |
| `graphic` | `number` |  |
| `delay` | `number` |  |
| `withDelay` | `(self: Style, delay: number) -> Style` | This style with another delay. |
