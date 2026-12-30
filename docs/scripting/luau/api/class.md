# @std/core/class

<!-- Written by tools/gen_bindings.py from the typed stubs in data/game/types/std - do not edit by hand; edit the stubs. -->

[Luau API reference](README.md)

`require("@std/core/class")`

Classes with properties, for the standard library and for scripts that want the same style.

```lua
local Class = require("@std/core/class")
local Animal = Class.define()
function Animal.new(name) return setmetatable({ _name = name }, Animal) end
Class.property(Animal, "name", function(self) return self._name end, function(self, v) self._name = v end)
```

A property is read and written like a field (obj.name, obj.name = "x") but runs a function. A subclass is made with
Class.define(Parent): it starts with everything the parent has, and what it adds or replaces is its own.

## Functions

- `Class.define(parent: any?): any` - A new class, optionally a subclass of `parent`. (Typed loosely: the editor cannot follow members added at run time.)
- `Class.indexer(class: any, get: (self: any, index: number) -> any, set: ((self: any, index: number, value: any) -> ())?)` - What obj[n] reads and writes for a number n, on `class` and its subclasses: `get(self, n)`, `set(self, n, value)`.
- `Class.property(class: any, name: string, get: ((self: any) -> any)?, set: ((self: any, value: any) -> ())?)` - A property of `class`: `get` is called for a read, `set` (if any) for a write.
