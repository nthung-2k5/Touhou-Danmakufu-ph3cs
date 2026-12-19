-- Something that happens, that code can react to or wait for: a typed replacement for the old event codes.
--
--   local hit = Signal.new()
--   local connection = hit:connect(function(by) ... end) -- called on every fire, until disconnected
--   hit:connect(fn, boss)                                -- ... or until `boss` is deleted (an object, or anything with isDeleted)
--   hit:fire(shot)                                       -- calls every listener, in the order they connected
--   local by = Flow.await(hit)                           -- a task waits for the next fire and gets its values
--
-- A listener that fails is reported and does not stop the others. Listeners connected while a fire runs are first called on the
-- next fire.
local Signal = {}
Signal.__index = Signal

local Connection = {}
Connection.__index = Connection

function Signal.new()
  return setmetatable({ _connections = {}, _fires = 0 }, Signal)
end

-- Calls fn(...) with the values of every fire from now on. `owner` (optional: a stage or drawn object, a task such as task.current(),
-- or any table with isDeleted): the connection ends by itself once it is deleted (a task: once it has ended). Returns the connection;
-- connection:disconnect() ends it.
function Signal:connect(fn, owner)
  local connection = setmetatable({ _signal = self, _fn = fn, _owner = owner, connected = true }, Connection)
  local list = self._connections
  list[#list + 1] = connection
  return connection
end

-- Like connect, for the next fire only.
function Signal:once(fn, owner)
  local connection
  connection = self:connect(function(...)
    connection:disconnect()
    fn(...)
  end, owner)
  return connection
end

function Connection:disconnect()
  if not self.connected then return end
  self.connected = false
  local list = self._signal._connections
  for i, candidate in ipairs(list) do
    if candidate == self then
      table.remove(list, i)
      return
    end
  end
end

-- Calls every listener with `...`.
function Signal:fire(...)
  self._fires = self._fires + 1
  -- a copy: a listener may connect or disconnect while this runs
  local listeners = table.move(self._connections, 1, #self._connections, 1, {})
  for _, connection in ipairs(listeners) do
    if connection.connected then
      local owner = connection._owner
      if owner ~= nil and (if typeof(owner) == "task" then owner:isDone() else owner.isDeleted) then
        connection:disconnect()
      else
        local ok, err = pcall(connection._fn, ...)
        if not ok then warn("signal listener failed: " .. tostring(err)) end
      end
    end
  end
end

-- Ends every connection.
function Signal:disconnectAll()
  for _, connection in ipairs(self._connections) do connection.connected = false end
  self._connections = {}
end

-- How many listeners are connected.
function Signal:listenerCount() return #self._connections end

-- What Flow.await and Flow.race use: done once the signal fires after this call, with the values of that fire.
function Signal:waiter()
  local result = nil
  local connection = self:connect(function(...)
    if result == nil then result = table.pack(...) end
  end)
  return {
    poll = function()
      if result == nil then return false end
      connection:disconnect()
      return true, table.unpack(result, 1, result.n)
    end,
    cancel = function() connection:disconnect() end,
  }
end

return Signal
