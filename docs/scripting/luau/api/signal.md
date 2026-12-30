# @std/core/signal

<!-- Written by tools/gen_bindings.py from the typed stubs in data/game/types/std - do not edit by hand; edit the stubs. -->

[Luau API reference](README.md)

`require("@std/core/signal")`

Something that happens, that code can react to or wait for (Flow.await(signal) returns the values of its next fire).

```lua
local hit = Signal.new()
hit:connect(function(by) ... end, boss)   -- until disconnected, or the boss is deleted
hit:fire(shot)
```

A listener that errors is reported and does not stop the others. Listeners connected while a fire runs are first called on the
next fire.

## Functions

- `Signal.new(): Signal` - A signal of your own, with no listeners yet.

## Type `Connection`

| field | type | |
| --- | --- | --- |
| `disconnect` | `(self: Connection) -> ()` | Ends the connection (safe to call twice). |
| `connected` | `boolean` | True until disconnected (read-only). |

## Type `Stream`

Every fire since it was made, kept until read: Flow.await(stream) returns the values of the oldest one not read yet, or waits.

| field | type | |
| --- | --- | --- |
| `count` | `(self: Stream) -> number` | How many fires have not been read yet. |
| `poll` | `(self: Stream) -> ...any` | What Flow.await uses: takes the oldest fire: true and its values, or false. |
| `close` | `(self: Stream) -> ()` | Stops listening and forgets what was not read. |

## Type `Signal`

| field | type | |
| --- | --- | --- |
| `connect` | `(self: Signal, fn: (...any) -> (), owner: ({ isDeleted: boolean } \| Types.Task)?) -> Connection` | Calls fn with the values of every fire from now on. With an `owner` (a stage or drawn object, a task such as task.current(), or any table with isDeleted) the connection ends by itself once the owner is deleted (a task: once it has ended). |
| `once` | `(self: Signal, fn: (...any) -> (), owner: ({ isDeleted: boolean } \| Types.Task)?) -> Connection` | connect, for the next fire only. |
| `fire` | `(self: Signal, ...any) -> ()` | Calls every listener with these values, in the order they connected. |
| `stream` | `(self: Signal, owner: ({ isDeleted: boolean } \| Types.Task)?) -> Stream` | Every fire from now on, for a loop that must miss none: awaiting the signal itself again and again gives only the first of several fires in one frame. Ends with `owner` (the running task, unless given) or at close(). |
| `disconnectAll` | `(self: Signal) -> ()` |  |
| `listenerCount` | `(self: Signal) -> number` |  |
| `waiter` | `(self: Signal, owner: ({ isDeleted: boolean } \| Types.Task)?) -> { poll: () -> ...any, cancel: () -> () }` | What Flow.await uses: a poll that is done at the next fire after this call, returning true and the fire's values. |
