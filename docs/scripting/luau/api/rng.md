# @std/math/rng

<!-- Written by tools/gen_bindings.py from the typed stubs in data/game/types/std - do not edit by hand; edit the stubs. -->

[Luau API reference](README.md)

`require("@std/math/rng")`

Random numbers inside a bullet description: each bullet draws its own from the stage's random generator when it is fired.

```lua
Motion.linear{ speed = Rng.range(0.5, 1.5), angle = Rng.angle() }
```

## Functions

- `Rng.range(min: number, max: number): Range` - A number in [min, max], drawn per bullet.
- `Rng.angle(): Range` - An angle in [0, 360], drawn per bullet.
- `Rng.isRange(value: any): boolean` - True for what Rng.range made.

## Type `Range`
