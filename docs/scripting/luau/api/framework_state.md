# @std/framework_state

<!-- Written by tools/gen_bindings.py from the typed stubs in luau/types/std - do not edit by hand; edit the stubs. -->

[Luau API reference](README.md)

`require("@std/framework_state")`

What the stage framework keeps for the length of a stage: how often the player was shot down or bombed (the boss scene's capture rules),
and the running player script. The framework counts both itself, so scripts only read them. A spell card counts as captured only if
neither went up while it ran.

```lua
local State = require("@std/framework_state")
if State.playerBombs == 0 then print("no bomb used so far") end
```
