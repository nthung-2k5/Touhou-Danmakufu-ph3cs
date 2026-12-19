--!strict
-- Something that happens, that code can react to or wait for (Flow.await(signal) returns the values of its next fire).
--
--   local hit = Signal.new()
--   hit:connect(function(by) ... end, boss)   -- until disconnected, or the boss is deleted
--   hit:fire(shot)
--
-- A listener that errors is reported and does not stop the others. Listeners connected while a fire runs are first called on the
-- next fire.
local Types = require("@std/types")

export type Connection = {
  --- Ends the connection (safe to call twice).
  disconnect: (self: Connection) -> (),
  --- True until disconnected (read-only).
  connected: boolean,
}

export type Signal = {
  --- Calls fn with the values of every fire from now on. With an `owner` (a stage or drawn object, a task such as task.current(), or any table with isDeleted) the
  --- connection ends by itself once the owner is deleted (a task: once it has ended).
  connect: (self: Signal, fn: (...any) -> (), owner: ({ isDeleted: boolean } | Types.Task)?) -> Connection,
  --- connect, for the next fire only.
  once: (self: Signal, fn: (...any) -> (), owner: ({ isDeleted: boolean } | Types.Task)?) -> Connection,
  --- Calls every listener with these values, in the order they connected.
  fire: (self: Signal, ...any) -> (),
  disconnectAll: (self: Signal) -> (),
  listenerCount: (self: Signal) -> number,
  --- What Flow.await uses: a poll that is done at the next fire after this call, returning true and the fire's values.
  waiter: (self: Signal) -> { poll: () -> ...any, cancel: () -> () },
}

local Signal = {}
--- A signal of your own, with no listeners yet.
function Signal.new(): Signal return nil :: any end
return Signal
