# @std/bullets/shape

<!-- Written by tools/gen_bindings.py from the typed stubs in data/game/types/std - do not edit by hand; edit the stubs. -->

[Luau API reference](README.md)

`require("@std/bullets/shape")`

Where the bullets of one fire go: their count and angles (added to the motion's angle), how far from the fire point they start,
and `stack` copies of each, each `stackSpeed` faster.

```lua
Shape.ring{ n = 24 }   Shape.spread{ n = 5, arc = 60 }   Shape.ring{ n = 12, stack = 3, stackSpeed = 0.5, radius = 16 }
```

Errors: an `n` or `stack` that is not a whole number of at least 1 raises an error.

## Functions

- `Shape.single(options: Options?): Shape` - One bullet (the default), turned by `angle`.
- `Shape.ring(options: Options): Shape` - `n` bullets evenly around a circle, the first at `angle`.
- `Shape.spread(options: Options): Shape` - `n` bullets fanned over `arc` degrees, centred on `angle`.

## Type `Options`

| field | type | |
| --- | --- | --- |
| `n` | `number?` |  |
| `arc` | `number?` |  |
| `angle` | `number?` |  |
| `radius` | `number?` |  |
| `stack` | `number?` |  |
| `stackSpeed` | `number?` |  |

## Type `Shape`

| field | type | |
| --- | --- | --- |
| `count` | `(self: Shape) -> number` | How many bullets one fire makes. |
