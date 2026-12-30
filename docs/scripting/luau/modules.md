---
id: DOC-047
title: "Split Luau code into modules and classes"
type: how-to
track: none
audience: gameplay-programmer
build_scope: runtime
version: "develop (engine 1.4.0.1, scripting API 1.0.0)"
prerequisites: [script-files.md]
related: [script-files.md, ../guides/events.md]
---

<!-- page: DOC-047 -->
# Split Luau code into modules and classes

**Goal:** share code between files, and give your own objects methods and properties.

**You need** to know [what a script file looks like](script-files.md).

## Require a file

1. Write a file without a `--@kind` line that returns something, usually a table. `script/mygame/rings.lua`:

    ```lua
    local Motion = require("@std/bullets/motion")
    local Shape = require("@std/bullets/shape")
    local Shot = require("@std/bullets/shot")

    local Rings = {}

    function Rings.fire(x, y, style, count)
      return Shot.fire(x, y, { style = style, shape = Shape.ring{ n = count }, motion = Motion.linear{ speed = 2 } })
    end

    return Rings
    ```

2. Require it from a script in the same folder:

    ```text
    local Rings = require("./rings")
    Rings.fire(192, 100, DS.BALL_S_RED, 24)
    ```

| You write | Where the engine looks |
| --- | --- |
| `require("./rings")` | beside the script that asks |
| `require("script/mygame/rings")` | from the game folder |
| `require("@std/bullets/shot")` | in the standard library |

The name is tried as `rings.lua`, `rings.luau`, `rings/init.lua` and `rings/init.luau`, in that order.

> **A path can never leave the game folder.** `..`, absolute paths and drive letters are errors, and a link that leads outside is not followed.

> **`./` inside a module means the running script's folder, not the module's.** If `rings.lua` in a subfolder requires a file of its own, use the path
> from the game folder.

If a module fails, the error names it. Fix it and require it again: a failed module is not remembered. Two modules that require each other are an error
("requires itself (a cycle)"): move what both need into a third one.

## Share state and signals between scripts

A module runs **once**. Every script that requires it gets the same table, so a value or a signal in it is shared. This is how a player script and a stage
script tell each other things.

1. Put the signal in a module, `script/mygame/messages.lua`:

    ```lua
    local Signal = require("@std/core/signal")

    return { bossEnraged = Signal.new(), rank = 1 }
    ```

2. Listen in one script:

    ```text
    local Messages = require("script/mygame/messages")
    Messages.bossEnraged:connect(function(level) Messages.rank = level end, player)
    ```

3. Fire it from another: `Messages.bossEnraged:fire(2)`.

Give the listener an owner, as above, or disconnect it yourself. The engine drops the listeners of `@std/game/events` when a stage starts, but not those of your
own signals.

**The table lives longer than a stage.** Set `rank` back when a stage starts, or a replay begins with what the last run left behind. Keep values that a
replay must restore in [common data](../guides/save-data.md).

## Define a class

1. Make the class with `Class.define()` and give it a `new`:

    ```lua
    local Class = require("@std/core/class")
    local Objects = require("@std/draw/objects")

    local Gauge = Class.define()

    function Gauge.new(x, y)
      local self = setmetatable({ _value = 0 }, Gauge)
      self.label = Objects.Text.new { position = { x = x, y = y }, drawLayer = "hud" }
      return self
    end

    function Gauge:add(amount: number)
      self._value = math.min(self._value + amount, 100)
      self.label.content = string.format("%d%%", self._value)
    end

    return Gauge
    ```

2. Use it: `local gauge = Gauge.new(20, 20)`, then `gauge:add(5)`.
3. For a class based on another, pass the parent. The child starts with a copy of everything the parent has **at that moment**, so define the parent's
   methods first:

    ```text
    local BossGauge = Class.define(Gauge)

    function BossGauge.new(x, y)
      local self = Gauge.new(x, y)
      return setmetatable(self, BossGauge)
    end

    function BossGauge:add(amount)
      Gauge.add(self, amount * 2)   -- the parent's method
    end
    ```

A boss step is such a class too, but declare it with [`BossStep.define`](../guides/boss-fights.md#declare-a-step), which also checks its values.

## Add properties

A property looks like a field and runs a function:

```lua
local Class = require("@std/core/class")
local Gauge = Class.define()

Class.property(Gauge, "value",
  function(self) return self._value end,                          -- gauge.value
  function(self, v) self._value = math.clamp(v, 0, 100) end)      -- gauge.value = 250

Class.property(Gauge, "isFull", function(self) return self._value == 100 end)
```

Leave out the last function for a property that is only read. Writing to one is not an
error: it sets an ordinary field on that object, which hides the property from then on.

`Class.indexer(class, get, set)` does the same for `gauge[1]`: it is called for every number used as an index.
