# @std/ui/pause

<!-- Written by tools/gen_bindings.py from the typed stubs in data/game/types/std - do not edit by hand; edit the stubs. -->

[Luau API reference](README.md)

`require("@std/ui/pause")`

The engine's pause screen: the stage area dims and a menu offers to carry on, stop the stage, or start again. Call it from a task of
the package, with the stage held:

```lua
run:setPaused(true)
local choice = Pause.run()
run:setPaused(false)
```

## Functions

- `Pause.run(): "resume" | "end" | "retry"` - Returns when the player has chosen: "resume", "end" or "retry".
