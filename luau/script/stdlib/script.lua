-- Running scripts from scripts.
local Script = {}

-- The old LoadScript + StartScript: runs `child` (a table like the one a script file returns: initialize and mainLoop) as a script
-- of its own - its own tasks, its own folder - alongside the caller. Returns a handle:
--
--   local boss = Script.start(require("./boss"))
--   while not boss:isClosed() do yield() end
local Child = {}
Child.__index = Child

-- True once the child has finished (or was closed).
function Child:isClosed() return task.groupCount(self.group) == 0 end

-- Stops the child (the old CloseScript(id)).
function Child:close() task.groupStop(self.group) end

function Script.start(child)
  local group = task.newGroup()

  task.groupRun(group, function()
    if child.initialize then child:initialize() end
  end)
  if child.mainLoop then task.groupSpawn(group, child.mainLoop, child) end

  -- the child's tasks advance as a task of the caller's, after the caller's earlier tasks of the frame, from the next frame (as a
  -- started script did in the original; a spawned task itself runs at once)
  task.spawn(function()
    yield()
    while task.groupCount(group) > 0 do
      task.groupTick(group)
      yield()
    end
    task.groupDestroy(group)
  end)

  return setmetatable({ group = group }, Child)
end

return Script
