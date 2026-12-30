# @std/core/flow

<!-- Written by tools/gen_bindings.py from the typed stubs in data/game/types/std - do not edit by hand; edit the stubs. -->

[Luau API reference](README.md)

`require("@std/core/flow")`

Waiting for things, inside a task: a number of frames, another task, a signal, a condition, or the first or all of several.

```lua
Flow.await(boss:moveTo(cx, 60, 60))         -- a move is a number of frames
Flow.await(Events.playerHit)                 -- the next fire of a signal; returns its values
local which = Flow.race(task.spawn(attack), boss.defeated, 600)  -- the first to end; spawned losers are cancelled
```

What can be waited for: a number (frames), a Task (until it has ended), a Signal (its next fire), a signal's stream (each fire in turn), a function (until it returns a
true value) or a table with poll() (Types.Waitable). Each check happens once a frame, when the waiting task runs.

Errors: await raises an error for something that cannot be waited for, race for no branches at all.

## Functions

- `Flow.await(waitable: any): ...any` - Waits until `waitable` is done; returns its values (a signal's fire, a poll's extra results).
- `Flow.waitUntil(condition: () -> boolean)` - Waits until a condition holds (checked now, then once a frame).
- `Flow.race(...: any): (number, ...any)` - Waits until the first of the waitables is done and returns its position (1 = the first), then its values. If two are done in the same check the one listed first wins. The others are dropped: tasks among them are cancelled, signals disconnected.
- `Flow.all(...: any)` - Waits until every waitable is done.
