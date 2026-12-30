# @std/ui/replayscenes

<!-- Written by tools/gen_bindings.py from the typed stubs in data/game/types/std - do not edit by hand; edit the stubs. -->

[Luau API reference](README.md)

`require("@std/ui/replayscenes")`

The replay screens: picking a saved replay to watch and saving the run that just ended (choosing a slot, then entering a name).
Each is one function that waits as it goes: call it from a task and it returns when the screen is done.

```lua
local file = ReplayScenes.select("MyGame", script.directory() .. "menu.png")
if file then Flow.await(Stages.start("script/MyGame/stage1.lua", { replay = file:stage(1) })) end
```

## Functions

- `ReplayScenes.select(storeName: string, background: string?): Replay.ReplayFile?` - Lists the replays saved under `storeName` and returns the one the player picks, or nil when they cancel. The others are released.
- `ReplayScenes.save(storeName: string, background: string?, file: Replay.ReplayFile?): boolean` - Asks for a slot and a name and files `file` (by default the run that just ended) there under `storeName`. Cancel on the slot list saves nothing. Returns true if a replay was saved.
