# @std/draw/effects

<!-- Written by tools/gen_bindings.py from the typed stubs in data/game/types/std - do not edit by hand; edit the stubs. -->

[Luau API reference](README.md)

`require("@std/draw/effects")`

The effects stage scripts commonly use (a port of script/default_system/Default_Effect.txt).

```lua
task.spawn(Effects.explosionA, boss.x, boss.y, 8, 0.1)
boss:delete()
```

## Functions

- `Effects.explosionA(x: number, y: number, dAlpha: number, dScale: number)` - A white flash that grows and fades at (x, y). `dAlpha` is how much brightness is lost per frame (of 255), `dScale` how much it grows per frame. Run it as a task:  task.spawn(Effects.explosionA, x, y, 10, 0.6)
