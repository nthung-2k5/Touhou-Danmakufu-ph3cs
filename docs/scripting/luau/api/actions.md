# @std/engine/actions

<!-- Written by tools/gen_bindings.py from the typed stubs in data/game/types/std - do not edit by hand; edit the stubs. -->

[Luau API reference](README.md)

`require("@std/engine/actions")`

Input actions: what the player does (shot, bomb, focus, move), by name instead of by key. A replay records the keys behind them,
so actions replay too.

```lua
local Actions = require("@std/engine/actions")
if Actions.down("shot") then ... end        -- pressed this frame or held
if Actions.pressed("bomb") then ... end     -- pressed this frame
```

The menu keys (ok, cancel, pause and the four directions) are actions too. Input.virtualKeyState reads a virtual key itself.

Errors: an action name that does not exist raises an error at the caller.

## Functions

- `Actions.state(action: string): number` - The state of the key behind `action` this frame, as an Enums.KeyState (Free, Push, Hold, Pull).
- `Actions.down(action: string): boolean` - Pressed this frame, or held.
- `Actions.pressed(action: string): boolean` - Pressed this frame (not held from before).
- `Actions.held(action: string): boolean` - Held from an earlier frame (not pressed just now).
- `Actions.released(action: string): boolean` - Let go this frame.
- `Actions.free(action: string): boolean` - Not pressed, and not let go just now either.
