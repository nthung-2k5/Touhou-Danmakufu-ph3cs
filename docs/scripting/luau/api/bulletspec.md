# @std/bulletspec

<!-- Written by tools/gen_bindings.py from the typed stubs in game/types/std - do not edit by hand; edit the stubs. -->

[Luau API reference](README.md)

`require("@std/bulletspec")`

(internal) Turns a bullet description into the flat array the engine reads. Used by Shot.fire and obj:emit.

```lua
local values, count = BulletSpec.encode({ style = DS.BALL_S_RED, motion = Motion.linear { speed = 3 } })
```

Errors: an unknown program, a motion or shape that is not one, and uniforms or a group without a program raise an error at the
caller.

## Functions

- `BulletSpec.encode(spec: Spec, level: number?): ({ number }, number)` - The array, and how many bullets one fire makes.

## Type `Spec`

What Shot.fire and obj:emit take.

| field | type | |
| --- | --- | --- |
| `style` | `Style.Style \| number` | A Style or a graphic id. |
| `delay` | `number?` | Replaces the style's delay. |
| `shape` | `Shape.Shape?` | One bullet by default. |
| `motion` | `Motion.Motion?` |  |
| `owner` | `number?` | An Enums.ShotOwner (enemy by default). |
| `program` | `Program.Program?` | A bullet program that drives the bullets (in place of the motion's later changes). With one, `motion` may be left out: the bullets start at rest. |
| `uniforms` | `{ [string]: any }?` | The program's batch uniforms, by name: a number, a boolean, a Style or { x, y [, z] }. |
| `group` | `Program.Group?` | A group whose group uniforms the bullets read (a new one of their own by default). |
