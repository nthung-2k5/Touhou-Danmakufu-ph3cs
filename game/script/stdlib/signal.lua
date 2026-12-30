-- Something that happens, that code can react to or wait for: a typed replacement for the old event codes.
--
--   local hit = Signal.new()
--   local connection = hit:connect(function(by) ... end) -- called on every fire, until disconnected
--   hit:connect(fn, boss)                                -- ... or until `boss` is deleted (an object, or anything with isDeleted)
--   hit:fire(shot)                                       -- calls every listener, in the order they connected
--   local by = Flow.await(hit)                           -- a task waits for the next fire and gets its values
--   local hits = hit:stream()                            -- a loop that must see every fire reads them from a stream
--   while true do local by = Flow.await(hits) ... end
--
-- A listener that fails is reported and does not stop the others. Listeners connected while a fire runs are first called on the
-- next fire.
local Signal = {}
Signal.__index = Signal

local Connection = {}
Connection.__index = Connection

-- How many connections there may be before connect looks for ones whose owner is gone
local PRUNE_AT = 16

function Signal.new()
  return setmetatable({ _connections = {}, _fires = 0, _pruneAt = PRUNE_AT }, Signal)
end

local function ownerIsGone(connection)
  local owner = connection._owner
  if owner == nil then return false end
  if typeof(owner) == "task" then return owner:isDone() end
  return owner.isDeleted
end

-- Drops the connections whose owner is gone. A fire does that too, but a signal may never fire again.
local function prune(self)
  local kept = {}
  for _, connection in ipairs(self._connections) do
    if ownerIsGone(connection) then connection.connected = false else kept[#kept + 1] = connection end
  end
  self._connections = kept
end

-- Calls fn(...) with the values of every fire from now on. `owner` (optional: a stage or drawn object, a task such as task.current(),
-- or any table with isDeleted): the connection ends by itself once it is deleted (a task: once it has ended). Returns the connection;
-- connection:disconnect() ends it.
function Signal:connect(fn, owner)
  if #self._connections >= self._pruneAt then
    prune(self)
    self._pruneAt = math.max(PRUNE_AT, #self._connections * 2)
  end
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
      if ownerIsGone(connection) then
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
function Signal:listenerCount()
  prune(self)
  return #self._connections
end

-- Whether a fire may have someone to call; cheaper than listenerCount, for the framework's events.
function Signal:hasConnections() return #self._connections > 0 end

-- What Flow.await and Flow.race use: done once the signal fires after this call, with the values of that fire. They give the waiting
-- task as the `owner`, so that a task cancelled in its wait leaves no listener behind.
function Signal:waiter(owner)
  local result = nil
  local connection = self:connect(function(...)
    if result == nil then result = table.pack(...) end
  end, owner)
  return {
    poll = function()
      if result == nil then return false end
      connection:disconnect()
      return true, table.unpack(result, 1, result.n)
    end,
    cancel = function() connection:disconnect() end,
  }
end

local Stream = {}
Stream.__index = Stream

-- Every fire from now on, kept until it is read, for a loop: awaiting the signal itself again and again gives only the first of
-- several fires in one frame. Flow.await(stream) returns the values of the oldest fire not read yet - at once if there is one, so a
-- loop handles all of a frame's fires in that frame - or waits for the next.
--
--   local grazes = Events.graze:stream()
--   while true do
--     local shot, x, y = Flow.await(grazes)
--     ...
--   end
--
-- It listens until close(), or until `owner` is gone: the running task, unless another is given (see connect). (A loop that fires the
-- signal it reads never gets to the next frame.)
function Signal:stream(owner)
  if owner == nil then
    local inTask, running = pcall(task.current) -- (made in an initialize it belongs to nothing: it listens until close)
    if inTask then owner = running end
  end
  local stream = setmetatable({ _fires = {}, _first = 1, _last = 0 }, Stream)
  stream._connection = self:connect(function(...)
    stream._last = stream._last + 1
    stream._fires[stream._last] = table.pack(...)
  end, owner)
  return stream
end

-- How many fires have not been read yet.
function Stream:count() return self._last - self._first + 1 end

-- What Flow.await and Flow.race use: takes the oldest fire, if there is one. (A race that drops a stream leaves it listening.)
function Stream:poll()
  if self._first > self._last then return false end
  local values = self._fires[self._first]
  self._fires[self._first] = nil
  self._first = self._first + 1
  if self._first > self._last then self._first, self._last = 1, 0 end
  return true, table.unpack(values, 1, values.n)
end

-- Stops listening and forgets what was not read.
function Stream:close()
  self._connection:disconnect()
  self._fires, self._first, self._last = {}, 1, 0
end

return Signal
