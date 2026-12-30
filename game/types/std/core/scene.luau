--!strict
-- Scenes: the parts a game is made of (a title screen, a stage, a boss fight), each a function run on tasks of its own, that ends with
-- a result. A scene is started by another one and waited for like anything else, so a game is one tree of scenes:
--
--     local Scene = require("@std/core/scene")
--     local choice = Scene.play(titleScreen)              -- runs it, waits for it, returns what it returned
--     local fight = Scene.start(bossFight, steps)         -- runs it alongside: a handle to wait for, ask, or close
--     local results = Flow.await(fight)
--
-- The scene's function runs as the first task of a task group of its own; every task it spawns belongs to the scene too, and the scene
-- is over once the function has returned AND all those tasks have ended. Closing a scene, or ending the task that started it, stops all
-- of them. A scene started this frame first runs next frame (a spawned task runs at once), as a started script did in the original.

export type Scene = {
  --- True once the function has returned and every task of the scene has ended (or it was closed).
  isDone: (self: Scene) -> boolean,
  --- What the function returned (nothing while it runs, or if the scene was closed before it returned).
  result: (self: Scene) -> ...any,
  --- Stops the scene and all its tasks now.
  close: (self: Scene) -> (),
  --- A scene is a waitable (Flow.await, Flow.race): done when it is, with its results.
  poll: (self: Scene) -> (boolean, ...any),
  --- What a race that drops it calls: closes it.
  cancel: (self: Scene) -> (),
}

local Scene = {}

--- Starts `fn(...)` as a scene and returns it.
function Scene.start<A...>(fn: (A...) -> ...any, ...: A...): Scene return nil :: any end

--- Runs `fn(...)` as a scene, waits for it, and returns its results.
function Scene.play<A...>(fn: (A...) -> ...any, ...: A...): ...any return nil :: any end

return Scene
