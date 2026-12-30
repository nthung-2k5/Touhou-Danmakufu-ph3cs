-- Waiting for things, inside a task: a number of frames, another task, a signal, a condition, or the first or all of several.
--
--   local Flow = require("@std/core/flow")
--   Flow.await(boss:moveTo(cx, 60, 60))         -- a move is a number of frames
--   Flow.await(Events.playerHit)                 -- the next fire of a signal; returns its values
--   Flow.await(function() return boss.life <= 0 end)
--   local which = Flow.race(task.spawn(attack, self), boss.defeated, 600)  -- the first to end; spawned losers are cancelled
--   Flow.all(task.spawn(left), task.spawn(right))
--
-- What can be waited for (a "waitable"):
--   a number                 that many frames (as task.wait)
--   a task handle            until the task has ended (task.spawn returns one)
--   a Signal                 its next fire (a loop that must see every fire awaits signal:stream() instead)
--   a function               until it returns a true value (checked now, then once a frame)
--   a table with poll()      until poll() returns true (and then the values it returns after it); an optional cancel() is called
--                            when a race drops it
-- Each check happens once a frame, when the waiting task runs. A task spawned from a task runs at once, up to its first wait, before
-- task.spawn returns: what it does or fires before that wait has happened before the next line, so a signal it fires at once is fired
-- before a Flow.await or Flow.race after the spawn listens.
local Flow = {}

local function isTaskHandle(value) return typeof(value) == "task" end

-- A poll function for the waitable: returns true (and the waitable's values) once it is done, plus a cancel function.
local function poller(waitable)
  local kind = type(waitable)
  if kind == "number" then
    local elapsed = -1
    local frames = waitable
    return function()
      elapsed = elapsed + 1
      return elapsed >= frames
    end, nil
  elseif isTaskHandle(waitable) then
    return function() return waitable:isDone() end, function() waitable:cancel() end
  elseif kind == "function" then
    return function()
      if waitable() then return true end
      return false
    end, nil
  elseif kind == "table" then
    if type(waitable.waiter) == "function" then
      local w = waitable:waiter(task.current()) -- it stops listening if this task is cancelled in its wait
      return w.poll, w.cancel
    elseif type(waitable.poll) == "function" then
      return function() return waitable:poll() end, waitable.cancel and function() waitable:cancel() end or nil
    end
  end
  error("not something to wait for: " .. typeof(waitable), 3)
end

-- Waits until `waitable` is done; returns its values (a signal's fire, a poll's extra results).
function Flow.await(waitable)
  if type(waitable) == "number" then
    task.wait(waitable)
    return
  end
  local poll = poller(waitable)
  while true do
    local results = table.pack(poll())
    if results[1] then return table.unpack(results, 2, results.n) end
    yield()
  end
end

-- Waits until a condition holds (checked now, then once a frame).
function Flow.waitUntil(condition)
  while not condition() do yield() end
end

-- Waits until the first of the waitables is done and returns its position (1 = the first), then its values. If two are done in the
-- same check the one listed first wins. The others are dropped: tasks among them are cancelled, signals disconnected.
function Flow.race(...)
  local count = select("#", ...)
  assert(count > 0, "Flow.race needs something to wait for")
  local polls, cancels = {}, {}
  for i = 1, count do
    polls[i], cancels[i] = poller((select(i, ...)))
  end

  while true do
    for i = 1, count do
      local results = table.pack(polls[i]())
      if results[1] then
        for j = 1, count do
          if j ~= i and cancels[j] then cancels[j]() end
        end
        return i, table.unpack(results, 2, results.n)
      end
    end
    yield()
  end
end

-- Waits until every waitable is done.
function Flow.all(...)
  local count = select("#", ...)
  local polls, done = {}, {}
  for i = 1, count do polls[i] = poller((select(i, ...))) end

  local left = count
  while true do
    for i = 1, count do
      if not done[i] and polls[i]() then
        done[i] = true
        left = left - 1
      end
    end
    if left == 0 then return end
    yield()
  end
end

-- Runs fn(...) as a task and waits for it to end (spawned from a task, it runs at once up to its first wait).
function Flow.run(fn, ...)
  Flow.await(task.spawn(fn, ...))
end

return Flow
