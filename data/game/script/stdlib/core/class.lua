-- Classes with properties, for the standard library and for scripts that want the same style.
--
--   local Class = require("@std/core/class")
--   local Animal = Class.define()
--   function Animal.new(name) return setmetatable({ _name = name }, Animal) end
--   Class.property(Animal, "name", function(self) return self._name end, function(self, v) self._name = v end)
--   function Animal:speak() print(self.name) end
--
-- A property is read and written like a field (obj.name, obj.name = "x") but runs a function. A subclass is made with
-- Class.define(Parent): it starts with everything the parent has, and what it adds or replaces is its own.
local Class = {}

local function copy(into, from)
  for key, value in pairs(from) do into[key] = value end
end

function Class.define(parent)
  local class = {}
  local getters, setters = {}, {}

  if parent then
    copy(class, parent)
    copy(getters, parent.__getters)
    copy(setters, parent.__setters)
    class.super = parent
  end

  class.__getters = getters
  class.__setters = setters

  class.__index = function(self, key)
    local getter = getters[key]
    if getter then return getter(self) end
    if type(key) == "number" then
      local getItem = class.__getItem
      if getItem then return getItem(self, key) end
    end
    return class[key]
  end

  class.__newindex = function(self, key, value)
    local setter = setters[key]
    if setter then
      setter(self, value)
    elseif type(key) == "number" and class.__setItem then
      class.__setItem(self, key, value)
    else
      rawset(self, key, value)
    end
  end

  return class
end

-- What obj[n] reads and writes for a number n, on `class` and its subclasses: `get(self, n)`, `set(self, n, value)`.
function Class.indexer(class, get, set)
  class.__getItem = get
  class.__setItem = set
end

-- A property of `class`: `get` is called for a read, `set` (if any) for a write.
function Class.property(class, name, get, set)
  class.__getters[name] = get
  if set then class.__setters[name] = set end
end

return Class
