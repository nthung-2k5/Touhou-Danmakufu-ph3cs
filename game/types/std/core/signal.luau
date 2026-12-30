--!strict
-- Something that happens, that code can react to or wait for (Flow.await(signal) returns the values of its next fire).
--
--   local hit = Signal.new()
--   hit:connect(function(by) ... end, boss)   -- until disconnected, or the boss is deleted
--   hit:fire(shot)
--
-- A listener that errors is reported and does not stop the others. Listeners connected while a fire runs are first called on the
-- next fire.
local Types = require("@std/core/types")

export type Connection = {
  --- Ends the connection (safe to call twice).
  disconnect: (self: Connection) -> (),
  --- True until disconnected (read-only).
  connected: boolean,
}

--- Every fire since it was made, kept until read: Flow.await(stream) returns the values of the oldest one not read yet, or waits.
export type Stream = {
  --- How many fires have not been read yet.
  count: (self: Stream) -> number,
  --- What Flow.await uses: takes the oldest fire: true and its values, or false.
  poll: (self: Stream) -> ...any,
  --- Stops listening and forgets what was not read.
  close: (self: Stream) -> (),
}

export type Signal = {
  --- Calls fn with the values of every fire from now on. With an `owner` (a stage or drawn object, a task such as task.current(), or any table with isDeleted) the
  --- connection ends by itself once the owner is deleted (a task: once it has ended).
  connect: (self: Signal, fn: (...any) -> (), owner: ({ isDeleted: boolean } | Types.Task)?) -> Connection,
  --- connect, for the next fire only.
  once: (self: Signal, fn: (...any) -> (), owner: ({ isDeleted: boolean } | Types.Task)?) -> Connection,
  --- Calls every listener with these values, in the order they connected.
  fire: (self: Signal, ...any) -> (),
  --- Every fire from now on, for a loop that must miss none: awaiting the signal itself again and again gives only the first of several
  --- fires in one frame. Ends with `owner` (the running task, unless given) or at close().
  stream: (self: Signal, owner: ({ isDeleted: boolean } | Types.Task)?) -> Stream,
  disconnectAll: (self: Signal) -> (),
  listenerCount: (self: Signal) -> number,
  --- What Flow.await uses: a poll that is done at the next fire after this call, returning true and the fire's values.
  waiter: (self: Signal, owner: ({ isDeleted: boolean } | Types.Task)?) -> { poll: () -> ...any, cancel: () -> () },
}

local Signal = {}
--- A signal of your own, with no listeners yet.
function Signal.new(): Signal return nil :: any end
return Signal
