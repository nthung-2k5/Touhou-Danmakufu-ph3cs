--!strict
-- Waiting for things, inside a task: a number of frames, another task, a signal, a condition, or the first or all of several.
--
--   Flow.await(boss:moveTo(cx, 60, 60))         -- a move is a number of frames
--   Flow.await(Events.playerHit)                 -- the next fire of a signal; returns its values
--   local which = Flow.race(task.spawn(attack), boss.defeated, 600)  -- the first to end; spawned losers are cancelled
--
-- What can be waited for: a number (frames), a Task (until it has ended), a Signal (its next fire), a signal's stream (each fire in turn), a function (until it returns a
-- true value) or a table with poll() (Types.Waitable). Each check happens once a frame, when the waiting task runs.
--
-- Errors: await raises an error for something that cannot be waited for, race for no branches at all.

local Flow = {}
--- Waits until `waitable` is done; returns its values (a signal's fire, a poll's extra results).
function Flow.await(waitable: any): ...any return nil :: any end
--- Waits until a condition holds (checked now, then once a frame).
function Flow.waitUntil(condition: () -> boolean): () end
--- Waits until the first of the waitables is done and returns its position (1 = the first), then its values. If two are done in the
--- same check the one listed first wins. The others are dropped: tasks among them are cancelled, signals disconnected.
function Flow.race(...: any): (number, ...any) return 0 end
--- Waits until every waitable is done.
function Flow.all(...: any): () end
--- Runs fn(...) as a task and waits for it to end (spawned from a task, it runs at once up to its first wait).
function Flow.run<T...>(fn: (T...) -> (), ...: T...): () end
return Flow
