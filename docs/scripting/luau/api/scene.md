# @std/core/scene

<!-- Written by tools/gen_bindings.py from the typed stubs in data/game/types/std - do not edit by hand; edit the stubs. -->

[Luau API reference](README.md)

`require("@std/core/scene")`

Scenes: the parts a game is made of (a title screen, a stage, a boss fight), each a function run on tasks of its own, that ends with
a result. A scene is started by another one and waited for like anything else, so a game is one tree of scenes:

```lua
local Scene = require("@std/core/scene")
local choice = Scene.play(titleScreen)              -- runs it, waits for it, returns what it returned
local fight = Scene.start(bossFight, steps)         -- runs it alongside: a handle to wait for, ask, or close
local results = Flow.await(fight)
```

The scene's function runs as the first task of a task group of its own; every task it spawns belongs to the scene too, and the scene
is over once the function has returned AND all those tasks have ended. Closing a scene, or ending the task that started it, stops all
of them. A scene started this frame first runs next frame (a spawned task runs at once), as a started script did in the original.

## Type `Scene`

| field | type | |
| --- | --- | --- |
| `isDone` | `(self: Scene) -> boolean` | True once the function has returned and every task of the scene has ended (or it was closed). |
| `result` | `(self: Scene) -> ...any` | What the function returned (nothing while it runs, or if the scene was closed before it returned). |
| `close` | `(self: Scene) -> ()` | Stops the scene and all its tasks now. |
| `poll` | `(self: Scene) -> (boolean, ...any)` | A scene is a waitable (Flow.await, Flow.race): done when it is, with its results. |
| `cancel` | `(self: Scene) -> ()` | What a race that drops it calls: closes it. |
