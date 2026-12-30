-- Scenes: the parts a game is made of (a title screen, a stage, a boss fight), each a function run on tasks of its own, that ends
-- with a result. A scene is started by another one and waited for like anything else, so a game is one tree of scenes:
--
--   local Scene = require("@std/core/scene")
--   local choice = Scene.play(titleScreen)              -- runs it, waits for it, returns what it returned
--   local fight = Scene.start(bossFight, steps)         -- runs it alongside: a handle to wait for, ask, or close
--   local results = Flow.await(fight)
--
-- The scene's function runs as the first task of a task group of its own; every task it spawns belongs to the scene too, and the
-- scene is over once the function has returned AND all those tasks have ended (as a script's tasks). Closing a scene, or ending the
-- task that started it, stops all of them. The group is ticked by a task of the scene that started it, after that scene's earlier
-- tasks of the frame, from the next one - so a scene started this frame first runs next frame (a spawned task runs at once), as a
-- started script did in the original.
local Scene = {}
Scene.__index = Scene

-- Starts `fn(...)` as a scene and returns it (see the top of this file).
function Scene.start(fn, ...)
  local group = task.newGroup()
  local scene = setmetatable({ _group = group, _done = false, _results = nil }, Scene)

  local args = table.pack(...)
  task.groupSpawn(group, function()
    scene._results = table.pack(fn(table.unpack(args, 1, args.n)))
  end)

  -- the scene's tasks advance as a task of the caller's, from the next frame (a spawned task runs at once, but a started scene,
  -- like a started script in the original, first runs the frame after)
  task.spawn(function()
    yield()
    while task.groupCount(group) > 0 do
      task.groupTick(group)
      yield()
    end
    task.groupDestroy(group)
    scene._done = true
  end)

  return scene
end

-- Runs `fn(...)` as a scene, waits for it, and returns its results.
function Scene.play(fn, ...)
  local scene = Scene.start(fn, ...)
  while not scene:isDone() do yield() end
  return scene:result()
end

-- True once the function has returned and every task of the scene has ended (or it was closed). Seen in the frame the last of them
-- ends, by the tasks that run after the scene's.
function Scene:isDone()
  return self._done or task.groupCount(self._group) == 0
end

-- What the function returned (nothing while it runs, or if the scene was closed before it returned).
function Scene:result()
  local results = self._results
  if not results then return end
  return table.unpack(results, 1, results.n)
end

-- Stops the scene and all its tasks now.
function Scene:close()
  if not self._done then task.groupStop(self._group) end
end

-- A scene is a waitable (Flow.await, Flow.race): done when it is, with its results; a race that drops it closes it.
function Scene:poll()
  if not self:isDone() then return false end
  return true, self:result()
end

function Scene:cancel() self:close() end

return Scene
