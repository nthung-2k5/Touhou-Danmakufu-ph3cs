# Scripting documentation

Scripts for this engine are written in **C#** on .NET 11: each script is a small project that `dotnet build` turns into a `.dll`,
which the engine loads into its own load context and reloads when you rebuild it. **Luau** (Roblox's typed Lua dialect) is the
second, lighter choice: plain `.lua` files that the engine loads from source, runs in a sandbox, and restarts when you save them,
with no SDK to install. The script-select screen lists both kinds side by side. The C# backend is built with the CMake option
`DNH_ENABLE_DOTNET` and needs the .NET 11 SDK (and runtime); without it, an engine build runs Luau scripts only.

The documentation is split by what you are trying to do:

| Page | Read it when |
| --- | --- |
| [Scripting in C#](dotnet.md) | you want to write a script in C#: the `dotnet new` template and its kinds of script, assets, how scripts are built and hosted, tasks and the `Yield` union, the C# side of the API (the editor shows its documentation from `Danmakufu.Host.xml`) |
| [Getting started with Luau](getting-started.md) | you want a Luau script running: where it goes, how it is listed, hot reload, a game folder that starts by itself |
| [Scripting in Luau](luau.md) | you want to understand how a Luau script runs: the file contract, kinds of script, events, tasks, modules, determinism, file access, limits, packages, editor support |
| [API reference (Luau)](api-reference.md) | you know what you want to do and need the Luau function for it (generated from the typed stubs the editor uses) |
| [Porting from Danmakufu (.dnh)](porting-from-dnh.md) | you have a script in the old language and want to bring it over to Luau (for C#, [Scripting in C#](dotnet.md) gives the C# name of each old function it covers) |

## A script in thirty seconds

In C#, a boss attack that fires a ring of shots at the player every 40 frames (what `dotnet new danmakufu-script --kind single` gives you):

```csharp
using Danmakufu.Host;

namespace Ring;

[Script(ScriptType.Single, Title = "Ring", Text = "A ring of shots every 40 frames")]
public sealed class RingAttack : BossStep
{
    public override double Life => 300;

    public override void Initialize()
    {
        Boss.MoveTo(Stage.FrameWidth / 2, 90, 60);
    }

    public override IEnumerable<Yield> MainLoop()
    {
        yield return Wait.Frames(60); // wait until the boss has arrived

        while (Boss.Life > 0)
        {
            Player player = Player.Current!;
            double toPlayer = Deg.Atan2(player.Y - Boss.Y, player.X - Boss.X);

            for (int i = 0; i < 12; i++)
                Shot.CreateA1(Boss.X, Boss.Y, 2.5f, (float)(toPlayer + i * 30), DS.BALL_M_RED, 15);

            for (int frame = 0; frame < 40 && Boss.Life > 0; frame++)
            {
                Boss.SetIntersectionCircleToShot(Boss.X, Boss.Y, 32);
                Boss.SetIntersectionCircleToPlayer(Boss.X, Boss.Y, 24);
                yield return Wait.Frame;
            }
        }

        Boss.Delete();
        CloseScript();
    }
}
```

Make the project with `dotnet new danmakufu-script -n Ring --kind single --engine <engine folder>` (install the template once from
`<engine>/template/csharp`, see [Scripting in C#](dotnet.md#your-own-script-the-project-template)), put this in its source file and run
`dotnet run`: it builds the DLL into the project's `bin/Debug/` and starts the engine on it.

The same attack in Luau:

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

Save it under `script/Ring/Ring.lua`, start the engine and pick it from the list. The Luau library (`@std/...`) is documented in the
[API reference](api-reference.md); the same declarations give an editor completion and type checking.
