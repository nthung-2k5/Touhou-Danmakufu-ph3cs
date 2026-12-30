--!strict
-- Common data: named values that outlive a script and are seen by every script of the run - a package hands the difficulty and the
-- score to its stages, a stage tells the next one what the player did (the old SetCommonData / GetAreaCommonData family).
--
--     local CommonData = require("@std/engine/commondata")
--     CommonData.set("difficulty", 3)
--     local score = CommonData.area("score")
--     score:set("stage1", { 1200, 800 })
--
-- A value is a number, a boolean, a string or a list of values. What is stored is a copy. The data lives as long as a script of the run
-- does (it starts empty with every run).
--
-- Errors: a value that is not a number, boolean, string or list of those raises an error, as does nil; load and save return false
-- and a message instead.

--- A value common data holds.
export type CommonValue = number | boolean | string | { CommonValue }

--- LoadCommonDataValuePointer: a reference to one value, to read and write it later.
export type Ref = {
  --- IsValidCommonDataValuePointer: the key is still there.
  isValid: (self: Ref) -> boolean,
  --- GetCommonDataPtr: the value, or `default` when it is gone.
  get: (self: Ref, default: CommonValue?) -> CommonValue?,
  --- SetCommonDataPtr: writes the value (nothing happens if the key was deleted since).
  set: (self: Ref, value: CommonValue) -> (),
}

--- A named set of values (an area).
export type Area = {
  name: string,
  --- SetAreaCommonData. (An area that does not exist yet is made: the original ignored the call.)
  set: (self: Area, key: string, value: CommonValue) -> (),
  --- GetAreaCommonData: the value, or `default` (nil if none) when the key is not there.
  get: (self: Area, key: string, default: CommonValue?) -> CommonValue?,
  has: (self: Area, key: string) -> boolean,
  --- DeleteAreaCommonData: one key.
  delete: (self: Area, key: string) -> (),
  --- ClearAreaCommonData: every key (the area stays).
  clear: (self: Area) -> (),
  --- GetCommonDataValueKeyList: the keys, in order.
  keys: (self: Area) -> { string },
  --- CopyCommonDataArea: this area becomes a copy of `source`.
  copyFrom: (self: Area, source: Area) -> (),
  --- LoadCommonDataValuePointer / LoadAreaCommonDataValuePointer: given a `default`, a missing key is made with it (as the original did); without one, the reference of a missing key is not valid.
  ref: (self: Area, key: string, default: CommonValue?) -> Ref,
  --- The area as a string (the contents of a file): keys are in byte order, so the same data always gives the same bytes.
  encode: (self: Area) -> string,
  --- Replaces the area with what `encode` made; false (and the area untouched) if the string is not that.
  decode: (self: Area, bytes: string) -> boolean,
  --- SaveCommonDataAreaA1 / A2: writes the area to a file (CommonData.savePath(name) if no path is given). Files are subject to the same rules as `fs`; true, or false and why.
  save: (self: Area, path: string?) -> (boolean, string?),
  --- LoadCommonDataAreaA1 / A2: replaces the area with the contents of a file; true, or false and why (the area is untouched).
  load: (self: Area, path: string?) -> (boolean, string?),
  --- SaveCommonDataAreaToReplayFile: the area goes into the replay of this stage. Only while the stage is not a replay; true, or false if the stage records nothing.
  saveToReplay: (self: Area) -> boolean,
  --- LoadCommonDataAreaFromReplayFile: replaces the area with the one the replay kept; true, or false if it kept none of that name. Only while the stage is a replay.
  loadFromReplay: (self: Area) -> boolean,
}

local CommonData = {}

--- The area `name` (made if it does not exist yet; CreateCommonDataArea).
function CommonData.area(name: string): Area return nil :: any end
--- The default area, where set / get / ... without an area go.
CommonData.defaultArea = (nil :: any) :: Area

--- SetCommonData / GetCommonData / DeleteCommonData / ClearCommonData and the key list of the default area.
function CommonData.set(key: string, value: CommonValue): () end
--- GetCommonData: the value of `key` in the default area, or `default` if it has none.
function CommonData.get(key: string, default: CommonValue?): CommonValue? return nil end
--- Whether the default area has a value under `key`.
function CommonData.has(key: string): boolean return false end
--- DeleteCommonData: removes `key` from the default area.
function CommonData.delete(key: string): () end
--- ClearCommonData: empties the default area.
function CommonData.clear(): () end
--- GetCommonDataValueKeyList: the keys of the default area, sorted.
function CommonData.keys(): { string } return {} end
--- LoadCommonDataValuePointer
function CommonData.ref(key: string, default: CommonValue?): Ref return nil :: any end

--- IsCommonDataAreaExists
function CommonData.exists(name: string): boolean return false end
--- GetCommonDataAreaKeyList: the names of the areas, in order.
function CommonData.areaNames(): { string } return {} end
--- DeleteWholeAreaCommonData: the area and everything in it.
function CommonData.deleteArea(name: string): () end
--- CopyCommonDataArea: `destination` becomes a copy of `source` (made if need be).
function CommonData.copyArea(destination: string, source: string): () end

--- The folder in data/ where save and load go when no path is given. It starts as the name of the started script's folder under script/; set it to use another.
CommonData.saveName = "game" :: string
--- The file an area is saved to when no path is given: data/<saveName>/<area>.dat.
function CommonData.savePath(area: string): string return "" end

--- An area of its own, outside the run's data, with the contents `bytes` (what encode made; empty if nil or not that). A replay file keeps its user data like this.
function CommonData.detached(bytes: string?): Area return nil :: any end

return CommonData
