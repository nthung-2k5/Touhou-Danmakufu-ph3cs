# @std/engine/commondata

<!-- Written by tools/gen_bindings.py from the typed stubs in data/game/types/std - do not edit by hand; edit the stubs. -->

[Luau API reference](README.md)

`require("@std/engine/commondata")`

Common data: named values that outlive a script and are seen by every script of the run - a package hands the difficulty and the
score to its stages, a stage tells the next one what the player did (the old SetCommonData / GetAreaCommonData family).

```lua
local CommonData = require("@std/engine/commondata")
CommonData.set("difficulty", 3)
local score = CommonData.area("score")
score:set("stage1", { 1200, 800 })
```

A value is a number, a boolean, a string or a list of values. What is stored is a copy. The data lives as long as a script of the run
does (it starts empty with every run).

Errors: a value that is not a number, boolean, string or list of those raises an error, as does nil; load and save return false
and a message instead.

## Functions

- `CommonData.area(name: string): Area` - The area `name` (made if it does not exist yet; CreateCommonDataArea).
- `CommonData.set(key: string, value: CommonValue)` - SetCommonData / GetCommonData / DeleteCommonData / ClearCommonData and the key list of the default area.
- `CommonData.get(key: string, default: CommonValue?): CommonValue?` - GetCommonData: the value of `key` in the default area, or `default` if it has none.
- `CommonData.has(key: string): boolean` - Whether the default area has a value under `key`.
- `CommonData.delete(key: string)` - DeleteCommonData: removes `key` from the default area.
- `CommonData.clear()` - ClearCommonData: empties the default area.
- `CommonData.keys(): { string }` - GetCommonDataValueKeyList: the keys of the default area, sorted.
- `CommonData.ref(key: string, default: CommonValue?): Ref` - LoadCommonDataValuePointer
- `CommonData.exists(name: string): boolean` - IsCommonDataAreaExists
- `CommonData.areaNames(): { string }` - GetCommonDataAreaKeyList: the names of the areas, in order.
- `CommonData.deleteArea(name: string)` - DeleteWholeAreaCommonData: the area and everything in it.
- `CommonData.copyArea(destination: string, source: string)` - CopyCommonDataArea: `destination` becomes a copy of `source` (made if need be).
- `CommonData.savePath(area: string): string` - The file an area is saved to when no path is given: data/&lt;saveName>/&lt;area>.dat.
- `CommonData.detached(bytes: string?): Area` - An area of its own, outside the run's data, with the contents `bytes` (what encode made; empty if nil or not that). A replay file keeps its user data like this.

## Type `CommonValue`

A value common data holds.

## Type `Ref`

LoadCommonDataValuePointer: a reference to one value, to read and write it later.

| field | type | |
| --- | --- | --- |
| `isValid` | `(self: Ref) -> boolean` | IsValidCommonDataValuePointer: the key is still there. |
| `get` | `(self: Ref, default: CommonValue?) -> CommonValue?` | GetCommonDataPtr: the value, or `default` when it is gone. |
| `set` | `(self: Ref, value: CommonValue) -> ()` | SetCommonDataPtr: writes the value (nothing happens if the key was deleted since). |

## Type `Area`

A named set of values (an area).

| field | type | |
| --- | --- | --- |
| `name` | `string` |  |
| `set` | `(self: Area, key: string, value: CommonValue) -> ()` | SetAreaCommonData. (An area that does not exist yet is made: the original ignored the call.) |
| `get` | `(self: Area, key: string, default: CommonValue?) -> CommonValue?` | GetAreaCommonData: the value, or `default` (nil if none) when the key is not there. |
| `has` | `(self: Area, key: string) -> boolean` |  |
| `delete` | `(self: Area, key: string) -> ()` | DeleteAreaCommonData: one key. |
| `clear` | `(self: Area) -> ()` | ClearAreaCommonData: every key (the area stays). |
| `keys` | `(self: Area) -> { string }` | GetCommonDataValueKeyList: the keys, in order. |
| `copyFrom` | `(self: Area, source: Area) -> ()` | CopyCommonDataArea: this area becomes a copy of `source`. |
| `ref` | `(self: Area, key: string, default: CommonValue?) -> Ref` | LoadCommonDataValuePointer / LoadAreaCommonDataValuePointer: given a `default`, a missing key is made with it (as the original did); without one, the reference of a missing key is not valid. |
| `encode` | `(self: Area) -> string` | The area as a string (the contents of a file): keys are in byte order, so the same data always gives the same bytes. |
| `decode` | `(self: Area, bytes: string) -> boolean` | Replaces the area with what `encode` made; false (and the area untouched) if the string is not that. |
| `save` | `(self: Area, path: string?) -> (boolean, string?)` | SaveCommonDataAreaA1 / A2: writes the area to a file (CommonData.savePath(name) if no path is given). Files are subject to the same rules as `fs`; true, or false and why. |
| `load` | `(self: Area, path: string?) -> (boolean, string?)` | LoadCommonDataAreaA1 / A2: replaces the area with the contents of a file; true, or false and why (the area is untouched). |
| `saveToReplay` | `(self: Area) -> boolean` | SaveCommonDataAreaToReplayFile: the area goes into the replay of this stage. Only while the stage is not a replay; true, or false if the stage records nothing. |
| `loadFromReplay` | `(self: Area) -> boolean` | LoadCommonDataAreaFromReplayFile: replaces the area with the one the replay kept; true, or false if it kept none of that name. Only while the stage is a replay. |
