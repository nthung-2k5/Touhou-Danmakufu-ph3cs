--!strict
-- Running scripts from scripts.
--
--     local child = Script.start {
--       mainLoop = function()
--         while true do yield() end
--       end,
--     }
--     task.wait(600)
--     if not child:isClosed() then child:close() end

--- A script started with Script.start.
export type ChildScript = {
  group: number,
  --- True once the child has finished (or was closed).
  isClosed: (self: ChildScript) -> boolean,
  --- Stops the child (the old CloseScript(id)).
  close: (self: ChildScript) -> (),
}

--- What a script file returns, or a class that has these.
export type ScriptTable = {
  initialize: ((self: any) -> ())?,
  mainLoop: ((self: any) -> ())?,
  [string]: any,
}

local Script = {}

--- The old LoadScript + StartScript: runs `child` (a table like the one a script file returns: initialize and mainLoop) as a script of
--- its own - its own tasks, its own folder - alongside the caller.
---
---     local boss = Script.start(require("./boss"))
---     while not boss:isClosed() do yield() end
function Script.start(child: ScriptTable): ChildScript return nil :: any end

return Script
