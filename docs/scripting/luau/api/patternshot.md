# @std/bullets/patternshot

<!-- Written by tools/gen_bindings.py from the typed stubs in data/game/types/std - do not edit by hand; edit the stubs. -->

[Luau API reference](README.md)

`require("@std/bullets/patternshot")`

A pattern shot generator (the old ObjPatternShot): configure the pattern once, then fire it as often as you like. All angles are
degrees. Delete it when the script no longer needs it.

```lua
local ring = PatternShot.create()
ring.parent = boss
ring.pattern = PatternShot.Pattern.Ring
ring.graphic = DS.BALL_S_RED
ring:setSpeed(2, 1)
ring:setShotCount(22, 1)
ring:fire()
```

## Functions

- `PatternShot.create(owner: number?): PatternShot` - A generator that fires enemy shots (or `owner`'s: an Enums.ShotOwner). (It is nil when no stage is running, which a script inside a stage never sees: typed as present.)

## Type `PatternShot`

| field | type | |
| --- | --- | --- |
| `handle` | `number` |  |
| `isDeleted` | `boolean` | Whether the generator no longer exists (read-only). |
| `parent` | `StgObject.StgObject` | The object whose position the base point follows (while the base point is BASE_POINT_RESET, the default) (write-only). |
| `pattern` | `number` | A PatternShot.Pattern (write-only). |
| `kind` | `number` | A PatternShot.Kind (write-only). |
| `initialBlend` | `number` | Blend mode (an Enums.BlendMode) of the shots while they are still in their delay (write-only). |
| `graphic` | `number` | The shot graphic: a DS.* id or one from your own shot sheet (write-only). |
| `delay` | `number` |  |
| `shootRadius` | `number` | Shots start this far from the base point along their own direction (write-only). |
| `clone` | `(self: PatternShot) -> PatternShot` | An independent copy with the same settings (and transforms). |
| `delete` | `(self: PatternShot) -> ()` |  |
| `setShotCount` | `(self: PatternShot, way: number, stack: number) -> ()` | How many shots per row ("way") and how many rows ("stack"). |
| `setSpeed` | `(self: PatternShot, baseSpeed: number, argument: number) -> ()` | Base speed and the pattern's speed argument (the stack's spread). |
| `setAngle` | `(self: PatternShot, baseAngle: number, argument: number) -> ()` | Base angle and the pattern's angle argument (spacing/spread). |
| `setBasePoint` | `(self: PatternShot, x: number, y: number) -> ()` |  |
| `setBasePointOffset` | `(self: PatternShot, x: number, y: number) -> ()` |  |
| `setBasePointOffsetCircle` | `(self: PatternShot, angle: number, radius: number) -> ()` | Offsets the base point by `radius` in direction `angle` (degrees). |
| `setLaserParameter` | `(self: PatternShot, width: number, length: number) -> ()` | Lasers only: width and length. |
| `addTransform` | `(self: PatternShot, transformType: number, ...number) -> ()` | Appends a transform (a PatternShot.Transform); the parameters depend on its type. |
| `setTransform` | `(self: PatternShot, slot: number, transformType: number, ...number) -> ()` | Replaces (or creates) the transform in slot `slot`. |
| `fire` | `(self: PatternShot) -> { Shot.Shot }` | Fires the pattern; returns the shots it created. |
