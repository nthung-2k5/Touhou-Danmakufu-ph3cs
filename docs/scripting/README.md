# Scripting documentation

Scripts for this engine are written in **Luau** (Roblox's typed Lua dialect): plain `.lua` files that the engine loads from source,
run in a sandbox, and restarts when you save them. The documentation is split by what you are trying to do:

| Page | Read it when |
| --- | --- |
| [Getting started](getting-started.md) | you want a script running: where it goes, how it is listed, hot reload, a game folder that starts by itself |
| [Scripting in Luau](luau.md) | you want to understand how a script runs: the file contract, kinds of script, events, tasks, modules, determinism, file access, limits, packages, editor support |
| [Scripting in C#](dotnet.md) | you want to write a stage or a script in C# on .NET 11 (optional backend): how it is built and hosted, tasks and the `Yield` union |
| [API reference](api-reference.md) | you know what you want to do and need the function for it (generated from the typed stubs the editor uses) |
| [Porting from Danmakufu (.dnh)](porting-from-dnh.md) | you have a script in the old language and want to bring it over |

## A script in thirty seconds

```lua
--@kind single
--@title Ring
--@text A ring of shots every 40 frames

local Class = require("@std/class")
local BossStep = require("@std/bossscene").BossStep
local DS = require("@std/ds")
local Shot = require("@std/shot")
local Stage = require("@std/stage")

local Ring = Class.define(BossStep)
Ring.life = 300

function Ring.new() return setmetatable({}, Ring) end

function Ring:initialize()
  self.boss:moveTo(Stage.frameWidth() / 2, 90, 60)
end

function Ring:mainLoop()
  local boss = self.boss
  task.wait(60)
  while boss.life > 0 do
    for i = 0, 11 do Shot.createA1(boss.x, boss.y, 2.5, i * 30, DS.BALL_M_RED, 15) end
    for _ = 1, 40 do
      boss:setIntersectionCircleToShot(boss.x, boss.y, 32)
      boss:setIntersectionCircleToPlayer(boss.x, boss.y, 24)
      yield()
    end
  end
  boss:delete()
  script.close()
end

return Ring
```

Save it under `script/Ring/Ring.lua`, start the engine and pick it from the list. The library (`@std/...`) is documented in the
[API reference](api-reference.md); the same declarations give an editor completion and type checking.
