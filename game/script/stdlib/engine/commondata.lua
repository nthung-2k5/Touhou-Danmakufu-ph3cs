-- Common data: named values that outlive a script and are seen by every script of the run - a package hands the difficulty and the
-- score to its stages, a stage tells the next one what the player did (the old SetCommonData / GetAreaCommonData family).
--
--   local CommonData = require("@std/engine/commondata")
--   CommonData.set("difficulty", 3)                           -- the default area
--   local score = CommonData.area("score")                    -- a named area
--   score:set("stage1", { 1200, 800 })
--   print(CommonData.get("difficulty"), score:get("stage1")[1], score:get("missing", 0))
--
--   score:save()                                              -- areas go to a file and back: data/<game>/score.dat
--   score:load()
--
-- A value is a number, a boolean, a string or a list of values (a table with the keys 1..n). What is stored is a copy: changing a table
-- you got does not change the data. The data lives as long as a script of the run does (it starts empty with every run).
local CommonData = {}

local DEFAULT = "default"
local MAGIC = "DNCD"
local VERSION = 1
local MAX_DEPTH = 64

-- The areas of the run: name -> { key -> value }. (An area object points at a store, so that a replay file's user data, which is not
-- part of the run's data, can be an area of its own.)
local shared = {}

-- ---- values ----

local function isList(value)
  local count = 0
  for key in pairs(value) do
    if type(key) ~= "number" or key < 1 or key ~= math.floor(key) then return false end
    count = count + 1
  end
  return count == #value
end

-- A copy of `value`, or an error if it is not one that common data holds.
local function copyValue(value, depth)
  local kind = type(value)
  if kind == "number" or kind == "boolean" or kind == "string" then return value end
  if kind ~= "table" then
    error("common data holds numbers, booleans, strings and lists of those, not a " .. kind, 4)
  end
  if depth > MAX_DEPTH then error("a common data value is nested too deep", 4) end
  if not isList(value) then error("a table in common data has to be a list (the keys 1, 2, 3 ...)", 4) end
  local result = {}
  for i = 1, #value do result[i] = copyValue(value[i], depth + 1) end
  return result
end

local function checkKey(key)
  if type(key) ~= "string" then error("a common data key is a string", 3) end
end

-- ---- areas ----

local Area = {}
Area.__index = Area

local function makeArea(name, store) return setmetatable({ name = name, store = store or shared }, Area) end

-- The table of the area's keys, made if `create`.
local function contents(area, create)
  local data = area.store[area.name]
  if not data and create then
    data = {}
    area.store[area.name] = data
  end
  return data
end

-- The area `name` (made if it does not exist yet; CreateCommonDataArea).
function CommonData.area(name)
  if type(name) ~= "string" then error("an area name is a string", 2) end
  local area = makeArea(name)
  contents(area, true)
  return area
end

-- The default area, where set / get / ... without an area go.
CommonData.defaultArea = makeArea(DEFAULT)

-- SetAreaCommonData / SetCommonData. (An area that does not exist yet is made: the original ignored the call.)
function Area:set(key, value)
  checkKey(key)
  if value == nil then error("a common data value is not nil (use delete to remove a key)", 2) end
  contents(self, true)[key] = copyValue(value, 1)
end

-- GetAreaCommonData / GetCommonData: the value, or `default` (nil if none) when the key is not there.
function Area:get(key, default)
  checkKey(key)
  local data = contents(self)
  local value = data and data[key]
  if value == nil then return default end
  return copyValue(value, 1)
end

function Area:has(key)
  checkKey(key)
  local data = contents(self)
  return data ~= nil and data[key] ~= nil
end

-- DeleteAreaCommonData / DeleteCommonData: one key.
function Area:delete(key)
  checkKey(key)
  local data = contents(self)
  if data then data[key] = nil end
end

-- ClearAreaCommonData / ClearCommonData: every key (the area stays).
function Area:clear()
  if contents(self) then self.store[self.name] = {} end
end

-- GetCommonDataValueKeyList: the keys, in order.
function Area:keys()
  local keys = {}
  for key in pairs(contents(self) or {}) do keys[#keys + 1] = key end
  table.sort(keys)
  return keys
end

-- CopyCommonDataArea: this area becomes a copy of `source`.
function Area:copyFrom(source)
  local from = contents(source)
  if not from then return end
  local copy = {}
  for key, value in pairs(from) do copy[key] = copyValue(value, 1) end
  self.store[self.name] = copy
end

-- ---- pointers ----

-- LoadCommonDataValuePointer / LoadAreaCommonDataValuePointer: a reference to one value, to read and write it later. Given a
-- `default`, a missing key is made with it (as the original did); without one, the reference of a missing key is not valid.
local Ref = {}
Ref.__index = Ref

function Area:ref(key, default)
  checkKey(key)
  if default ~= nil and not self:has(key) then self:set(key, default) end
  return setmetatable({ area = self, key = key }, Ref)
end

-- IsValidCommonDataValuePointer: the key is still there.
function Ref:isValid() return self.area:has(self.key) end

-- GetCommonDataPtr: the value, or `default` when it is gone.
function Ref:get(default) return self.area:get(self.key, default) end

-- SetCommonDataPtr: writes the value (nothing happens if the key was deleted since).
function Ref:set(value)
  if value == nil then error("a common data value is not nil", 2) end
  if self:isValid() then self.area:set(self.key, value) end
end

-- ---- the default area and the set of areas ----

function CommonData.set(key, value) CommonData.defaultArea:set(key, value) end
function CommonData.get(key, default) return CommonData.defaultArea:get(key, default) end
function CommonData.has(key) return CommonData.defaultArea:has(key) end
function CommonData.delete(key) CommonData.defaultArea:delete(key) end
function CommonData.clear() CommonData.defaultArea:clear() end
function CommonData.keys() return CommonData.defaultArea:keys() end
function CommonData.ref(key, default) return CommonData.defaultArea:ref(key, default) end

-- IsCommonDataAreaExists
function CommonData.exists(name) return shared[name] ~= nil end

-- GetCommonDataAreaKeyList: the names of the areas, in order.
function CommonData.areaNames()
  local names = {}
  for name in pairs(shared) do names[#names + 1] = name end
  table.sort(names)
  return names
end

-- DeleteWholeAreaCommonData: the area and everything in it.
function CommonData.deleteArea(name) shared[name] = nil end

-- CopyCommonDataArea: `destination` becomes a copy of `source` (made if need be).
function CommonData.copyArea(destination, source) CommonData.area(destination):copyFrom(makeArea(source)) end

-- ---- the bytes of an area ----

local function encodeValue(out, value)
  local kind = type(value)
  if kind == "number" then
    out[#out + 1] = string.pack("<Bd", 0, value)
  elseif kind == "boolean" then
    out[#out + 1] = string.pack("<BB", 1, value and 1 or 0)
  elseif kind == "string" then
    out[#out + 1] = string.pack("<BI4", 2, #value)
    out[#out + 1] = value
  else
    out[#out + 1] = string.pack("<BI4", 3, #value)
    for i = 1, #value do encodeValue(out, value[i]) end
  end
end

-- The area as a string: the file's contents. Keys are in byte order, so the same data always gives the same bytes.
function Area:encode()
  local data = contents(self) or {}
  local keys = self:keys()
  local out = { MAGIC, string.pack("<BI4", VERSION, #keys) }
  for _, key in ipairs(keys) do
    out[#out + 1] = string.pack("<I4", #key)
    out[#out + 1] = key
    encodeValue(out, data[key])
  end
  return table.concat(out)
end

local function decodeValue(bytes, position, depth)
  if depth > MAX_DEPTH then error("nested too deep") end
  local tag
  tag, position = string.unpack("<B", bytes, position)
  if tag == 0 then
    return string.unpack("<d", bytes, position)
  elseif tag == 1 then
    local flag
    flag, position = string.unpack("<B", bytes, position)
    return flag ~= 0, position
  elseif tag == 2 then
    local length
    length, position = string.unpack("<I4", bytes, position)
    if position + length - 1 > #bytes then error("truncated") end
    return string.sub(bytes, position, position + length - 1), position + length
  elseif tag == 3 then
    local count
    count, position = string.unpack("<I4", bytes, position)
    if count > #bytes then error("truncated") end -- (every item takes at least a byte)
    local list = {}
    for i = 1, count do list[i], position = decodeValue(bytes, position, depth + 1) end
    return list, position
  end
  error("unknown value")
end

-- Replaces the area with what `encode` made; false (and the area untouched) if the string is not that.
function Area:decode(bytes)
  if type(bytes) ~= "string" or string.sub(bytes, 1, #MAGIC) ~= MAGIC then return false end
  local ok, result = pcall(function()
    local position = #MAGIC + 1
    local version, count
    version, count, position = string.unpack("<BI4", bytes, position)
    if version ~= VERSION then error("a newer version") end
    if count > #bytes then error("truncated") end
    local data = {}
    for _ = 1, count do
      local length
      length, position = string.unpack("<I4", bytes, position)
      if position + length - 1 > #bytes then error("truncated") end
      local key = string.sub(bytes, position, position + length - 1)
      position = position + length
      data[key], position = decodeValue(bytes, position, 1)
    end
    if position ~= #bytes + 1 then error("bytes after the last value") end
    return data
  end)
  if not ok then return false end
  self.store[self.name] = result
  return true
end

-- ---- files ----

-- Where save and load go when no path is given (the original: <script folder>/data/<script name>_common_<area>.dat): a folder of the
-- game's own in the game folder's data/. It is called what the started script's folder under script/ is; set it to use another name.
local gameName = stage and stage.gameName and stage.gameName() or "game"
CommonData.saveName = gameName

function CommonData.savePath(area) return "data/" .. CommonData.saveName .. "/" .. area .. ".dat" end

-- The file to load: savePath, or while there is none, the one an older version saved. That was data/<saveName>_common_<area>.dat, with
-- the name "game" for a script that did not set one.
local function defaultLoadPath(area)
  local path = CommonData.savePath(area)
  if fs.exists(path) then return path end
  local oldName = CommonData.saveName == gameName and "game" or CommonData.saveName
  local old = "data/" .. oldName .. "_common_" .. area .. ".dat"
  return fs.exists(old) and old or path
end

-- SaveCommonDataAreaA1 / A2: writes the area to a file (the default path if none). In the sandbox that is a file in data/; with
-- th_dnh.def's fileAccess "game" or "full", wherever fs can write. True, or false and why.
function Area:save(path)
  local ok, reason = fs.saveCommonData(path or CommonData.savePath(self.name), self:encode())
  if ok then return true end
  return false, reason
end

-- LoadCommonDataAreaA1 / A2: replaces the area with the contents of a file; true, or false and why (the area is untouched).
function Area:load(path)
  local bytes, reason = fs.read(path or defaultLoadPath(self.name))
  if not bytes then return false, reason end
  if not self:decode(bytes) then return false, "not a common data file" end
  return true
end

-- ---- replays ----

-- SaveCommonDataAreaToReplayFile: the area goes into the replay of this stage (to come back with LoadCommonDataAreaFromReplayFile
-- when the stage is played back). Only while the stage is not a replay; true, or false if the stage records nothing.
function Area:saveToReplay()
  if stage.isReplay() then error("saveToReplay can only be called outside of replays", 2) end
  return stage.setReplayCommonData(self.name, self:encode()) == true
end

-- LoadCommonDataAreaFromReplayFile: replaces the area with the one the replay kept; true, or false if it kept none of that name.
-- Only while the stage is a replay.
function Area:loadFromReplay()
  if not stage.isReplay() then error("loadFromReplay can only be called during replays", 2) end
  local bytes = stage.getReplayCommonData(self.name)
  return bytes ~= nil and self:decode(bytes)
end

-- An area of its own, outside the run's data, with the contents `bytes` (what encode made; empty if nil or not that). A replay file keeps
-- its user data like this.
function CommonData.detached(bytes)
  local area = makeArea("data", {})
  if bytes then area:decode(bytes) end
  contents(area, true)
  return area
end

return CommonData
