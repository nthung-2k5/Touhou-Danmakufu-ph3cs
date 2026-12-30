-- What the engine adds to a script's world, for the editor (luau-lsp definition file). Keep in step with LuauTasks.cpp,
-- LuauFiles.cpp and LuauRuntime.cpp in src/danmakufu/luau. (The engine-internal tables `stage` and `replay`, used by the library in
-- script/stdlib, are left out on purpose: scripts use the library.)

--
-- docs/scripting/luau/api/globals.md is written from this file (tools/gen_bindings.py): the comment above a declaration is its text, and
-- lines indented by three spaces or more in it are an example.

-- A group of tasks that run and end together (see task.newGroup)
type TaskGroup = number

-- A running task (task.spawn, task.spawnFor, task.groupSpawn return one): it can be stopped, and waited for with Flow.await.
type Task = {
  -- Stops the task at the wait it is in (a task that cancels itself ends at its next wait).
  cancel: (self: Task) -> (),
  -- True once the task has ended, by finishing, being cancelled or its owner being deleted.
  isDone: (self: Task) -> boolean,
  -- Asks the task to stop (like C++'s jthread request_stop): nothing is cut off; the task reads stopRequested() and ends in its own
  -- way. cancel() is the stop that does not ask.
  requestStop: (self: Task) -> (),
  -- True once requestStop() was called. Inside the task: task.current():stopRequested().
  stopRequested: (self: Task) -> boolean,
  -- Something to wait for (Flow.await, Flow.race): done once the task is asked to stop, or has ended.
  whenStopRequested: (self: Task) -> { poll: () -> boolean },
}

-- Tasks: functions that run next to each other, one step a frame, each going on where it waited.
--
--     local aim = task.spawn(function()
--       while true do
--         Shot.fireOne(boss.x, boss.y, { style = DS.BALL_S_RED, motion = Motion.linear { speed = 3, aim = true } })
--         task.wait(30)
--       end
--     end)
--     task.wait(300)
--     aim:cancel()
--
-- Errors: wait, setOwner and current raise an error outside a task. An error inside a task ends that task alone; it goes
-- to the log with the line it came from.
--
-- Safety: tasks take turns on the engine's thread and only give way at a wait, so what they share needs no lock. A task that makes
-- too many calls and loop turns in one frame (scripting.instructionBudget) is stopped with an error.
declare task: {
  -- A new task running f(...) next to the others; it runs at once up to its first wait (before the handle is returned: use
  -- task.current() inside), then the caller carries on. A task spawned by a task that belongs to an object or a task belongs to
  -- that one too.
  spawn: <T...>(f: (T...) -> (), T...) -> Task,
  -- task.spawn for a task that belongs to `owner`: it ends at the wait it is in once that is gone, and so do the tasks it spawns. The
  -- owner is a task (task.current(): the new task ends once this one does) or an object: a stage object's handle, or 2^32 + a drawn
  -- object's (scripts use obj:spawn(f, ...) for those). nil is nothing: the task belongs to nothing even when the running task belongs
  -- to something (task.spawn passes that on), for one that should outlive whoever started it.
  spawnFor: <T...>(owner: number | Task | nil, f: (T...) -> (), T...) -> Task,
  -- The running task belongs to `owner` (as for spawnFor; nil: to nothing) from here on. If that is already gone the task ends here.
  -- Scripts use obj:ownTask() for objects.
  setOwner: (owner: (number | Task)?) -> (),
  -- The running task: give it as the owner of the tasks it starts, task.spawnFor(task.current(), f), and they end once it does.
  current: () -> Task,
  -- Wait n frames (default 1) before the task goes on. Works from any depth of calls inside a task.
  wait: (frames: number?) -> (),
  -- A group of tasks of its own, for a boss-fight step or a child script. script.directory() inside it is `directory` (default: the
  -- folder of the script that made it).
  newGroup: (directory: string?) -> TaskGroup,
  -- A task of the group; it first runs the next time the group ticks.
  groupSpawn: <T...>(group: TaskGroup, f: (T...) -> (), T...) -> Task,
  -- Calls f(...) now with the group as the one task.spawn adds to; returns what f returns.
  groupRun: <T..., R...>(group: TaskGroup, f: (T...) -> R..., T...) -> R...,
  -- Advances every task of the group by one frame.
  groupTick: (group: TaskGroup) -> (),
  -- How many tasks of the group are left.
  groupCount: (group: TaskGroup) -> number,
  -- Ends every task of the group now, so none of them runs again (from one of its own tasks: at the end of the tick).
  groupStop: (group: TaskGroup) -> (),
  -- Forgets the group (its tasks end).
  groupDestroy: (group: TaskGroup) -> (),
}

-- Wait one frame; the same as task.wait(1).
--
--     while true do
--       sprite.angleZ += 2
--       yield()
--     end
--
-- It takes no number: yield(60) still waits one frame. Use task.wait(60).
declare function yield(): ()

-- The running script: its file, and the way to end it.
--
--     sprite:setTexture(script.directory() .. "star.png")
--     Flow.await(boss.defeated)
--     script.close()
declare script: {
  -- Ends this script (every task it started stops at the end of the frame).
  close: () -> (),
  -- The folder of this script's file, relative to the game folder, ending in "/" ("" for the game folder itself).
  directory: () -> string,
  -- The path of this script's file, relative to the game folder.
  name: () -> string,
}

type FileStat = { isDirectory: boolean, size: number, modified: number }
type DirectoryEntry = { name: string, isDirectory: boolean, size: number }

-- Files, as far as th_dnh.def's scripting.fileAccess ("sandbox", "game" or "full") allows. A refused or failed call returns nil and a
-- message instead of raising an error.
--
--     local text, why = fs.read(script.directory() .. "lines.txt")
--     if not text then warn("no lines: " .. tostring(why)) end
--
-- Safety: every path is resolved first, `..` and symbolic links included, and what counts is where it leads. While a replay plays, every
-- write is refused.
declare fs: {
  -- What the script was granted: "sandbox", "game" or "full".
  level: string,
  -- The whole file as a string (any bytes).
  read: (path: string) -> (string?, string?),
  -- Replaces the file (creating its folder).
  write: (path: string, data: string) -> (boolean?, string?),
  -- Adds to the end of the file, creating it if need be.
  append: (path: string, data: string) -> (boolean?, string?),
  exists: (path: string) -> (boolean?, string?),
  stat: (path: string) -> (FileStat?, string?),
  -- The folder's entries sorted by name.
  list: (path: string) -> ({DirectoryEntry}?, string?),
  -- Creates the folder and any missing parents.
  mkdir: (path: string) -> (boolean?, string?),
  -- Removes a file or an empty folder.
  remove: (path: string) -> (boolean?, string?),
  rename: (from: string, to: string) -> (boolean?, string?),
}

-- A file opened with io.open. Writes are collected and stored when the file is flushed or closed.
type ScriptFile = {
  -- "l" (default): a line without its ending; "L": with it; "a": the rest; a number: that many bytes. nil at the end.
  read: (self: ScriptFile, format: (string | number)?) -> (string | number)?,
  write: (self: ScriptFile, ...(string | number)) -> ScriptFile,
  -- An iterator over the remaining lines.
  lines: (self: ScriptFile) -> () -> string?,
  seek: (self: ScriptFile, whence: string?, offset: number?) -> number?,
  flush: (self: ScriptFile) -> boolean?,
  close: (self: ScriptFile) -> boolean?,
}

-- Reading and writing a file piece by piece, with the same access as `fs`.
--
--     local file = io.open("data/notes.txt", "r")
--     if file then
--       for line in file:lines() do print(line) end
--       file:close()
--     end
--
-- Errors: open returns nil and a message; io.lines, and any use of a closed file, raises an error.
declare io: {
  -- mode: "r" (default), "w" or "a", optionally followed by "b" or "t".
  open: (path: string, mode: string?) -> (ScriptFile?, string?),
  -- The lines of a file, one per loop turn.
  lines: (path: string) -> () -> string?,
}

-- Prints to the engine's log.
declare function print(...: any): ()
-- Prints to the engine's log as a warning.
declare function warn(...: any): ()

-- Luau's own math library, with one function more and one less. math.fround(x) is x rounded to the nearest 32-bit float: a port of float
-- code needs it where it must give the same answers. math.random is not there, since a replay could not repeat it: use Stage.rand.
--
--     local step = math.fround(0.1)   -- 0.10000000149011612
declare math: typeof(math) & { fround: (x: number) -> number }
