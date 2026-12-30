# @std/engine/assetload

<!-- Written by tools/gen_bindings.py from the typed stubs in data/game/types/std - do not edit by hand; edit the stubs. -->

[Luau API reference](README.md)

`require("@std/engine/assetload")`

A file being loaded in the background: what Texture.loadAsync, Sound.preloadAsync and Objects.Mesh.preloadAsync return. It is a waitable (Flow.await gives
whether the file loaded), not a task: a race that drops it does not stop the load.

```lua
local boss = Texture.loadAsync(script.directory() .. "boss.png")
if not Flow.await(boss) then print("no picture: " .. boss.path) end
Flow.all(boss, bullets, music)
```

## Functions

- `AssetLoad.new(path: string, state: (path: string) -> number): AssetLoad` - For the libraries: a load of `path`, whose state `state(path)` asks the engine for.

## Type `AssetLoad`

| field | type | |
| --- | --- | --- |
| `path` | `string` | The path that was asked for. |
| `isDone` | `(self: AssetLoad) -> boolean` | True once the file is ready, or could not be loaded. |
| `succeeded` | `(self: AssetLoad) -> boolean` | True once the file is ready. False while it loads, if it does not exist or cannot be decoded, and if it was let go of (unload) before anything saw it ready. |
| `poll` | `(self: AssetLoad) -> (boolean, boolean?)` | What Flow.await and the others ask: done, then whether it loaded. |
