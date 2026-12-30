# @std/game/spellarea

<!-- Written by tools/gen_bindings.py from the typed stubs in data/game/types/std - do not edit by hand; edit the stubs. -->

[Luau API reference](README.md)

`require("@std/game/spellarea")`

A player bomb's damage area (the old ObjSpell): invisible; hurts the enemies it overlaps and, unless told otherwise, erases the enemy
shots there. The circle has to be set again every frame. Draw the bomb's looks with ordinary objects.

```lua
local blast = SpellArea.create()
if blast then
  blast.damage = 8
  for frame = 0, 59 do
    blast:setCircle(player.x, player.y, frame * 4)   -- the shape holds for one frame
    yield()
  end
  blast:delete()
end
```

## Functions

- `SpellArea.create(): SpellArea?` - nil if the stage cannot make another.

## Type `SpellArea` (also everything in `StgObject.StgObject`)

| field | type | |
| --- | --- | --- |
| `damage` | `number` | Damage per frame to an enemy inside the area. |
| `eraseShot` | `boolean` | Whether enemy shots in the area are erased (on by default). |
| `setCircle` | `(self: SpellArea, x: number, y: number, radius: number) -> ()` | The circle, in playfield coordinates; valid for this frame only. |
| `setRect` | `(self: SpellArea, x: number, y: number, width: number, height: number, angle: number?, cornerRadius: number?) -> ()` | A rectangle, in playfield coordinates; width runs along angle (degrees). Valid for this frame only. |
| `setCapsule` | `(self: SpellArea, x1: number, y1: number, x2: number, y2: number, radius: number) -> ()` | A capsule (everything within radius of a segment), in playfield coordinates. Valid for this frame only. |
