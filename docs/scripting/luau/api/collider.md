# @std/game/collider

<!-- Written by tools/gen_bindings.py from the typed stubs in data/game/types/std - do not edit by hand; edit the stubs. -->

[Luau API reference](README.md)

`require("@std/game/collider")`

Hit shapes to attach to an enemy or the player (enemy:collider{...}, player:collider{...}). Attached once, they follow the object
as it moves (they do not turn with it): nothing has to be registered again every frame. Offsets are from the object's position.

```lua
boss:collider { hurtbox = Collider.circle(32), body = Collider.circle(24) }
player:collider { hitbox = Collider.circle(1), graze = 20 }
```

Errors: a shape of an unknown kind raises an error; so does a player hitbox that is not a circle.

## Functions

- `Collider.circle(radius: number, offsetX: number?, offsetY: number?): Shape` - A circle of `radius` at (offsetX, offsetY) from the object (0, 0 by default).
- `Collider.rect(width: number, height: number, offsetX: number?, offsetY: number?, angle: number?, cornerRadius: number?): Shape` - A rectangle centred at (offsetX, offsetY); `width` runs along `angle` (degrees); `cornerRadius` rounds its corners.
- `Collider.capsule(x1: number, y1: number, x2: number, y2: number, radius: number): Shape` - Everything within `radius` of the segment (x1, y1)-(x2, y2), in offsets from the object.
- `Collider.applyToEnemy(handle: number, spec: EnemySpec)` - Replaces the shapes attached to an enemy (scripts use enemy:collider).

## Type `Shape`

| field | type | |
| --- | --- | --- |
| `kind` | `string` |  |
| `x` | `number?` |  |
| `y` | `number?` |  |
| `radius` | `number?` |  |
| `width` | `number?` |  |
| `height` | `number?` |  |
| `angle` | `number?` |  |
| `cornerRadius` | `number?` |  |
| `x1` | `number?` |  |
| `y1` | `number?` |  |
| `x2` | `number?` |  |
| `y2` | `number?` |  |

## Type `EnemySpec`

An enemy's shapes: `hurtbox` meets the player's shots and spells, `body` the player, `both` either. Each is a shape or a list.

| field | type | |
| --- | --- | --- |
| `hurtbox` | `(Shape \| { Shape })?` |  |
| `body` | `(Shape \| { Shape })?` |  |
| `both` | `(Shape \| { Shape })?` |  |

## Type `PlayerSpec`

The player's hit circle (or circles) and how far beyond it a bullet grazes.

| field | type | |
| --- | --- | --- |
| `hitbox` | `Shape \| { Shape }` |  |
| `graze` | `number?` |  |
