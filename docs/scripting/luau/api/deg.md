# @std/math/deg

<!-- Written by tools/gen_bindings.py from the typed stubs in data/game/types/std - do not edit by hand; edit the stubs. -->

[Luau API reference](README.md)

`require("@std/math/deg")`

The old script language works in degrees; these mirror its sin/cos/tan/atan2 so ported scripts keep their maths.

```lua
local x = 192 + Deg.cos(30) * 100
local y = 224 + Deg.sin(30) * 100   -- y goes down
```

## Functions

- `Deg.sin(degrees: number): number` - sin of an angle in degrees.
- `Deg.cos(degrees: number): number` - cos of an angle in degrees.
- `Deg.tan(degrees: number): number` - tan of an angle in degrees.
- `Deg.atan2(y: number, x: number): number` - atan2: the heading of (x, y) from the origin, in degrees (y runs down, so 90 is straight down the screen).
- `Deg.asin(value: number): number` - asin, in degrees.
- `Deg.acos(value: number): number` - acos, in degrees.
- `Deg.toRadians(degrees: number): number` - ToRadians: degrees to radians (math.deg goes the other way).
