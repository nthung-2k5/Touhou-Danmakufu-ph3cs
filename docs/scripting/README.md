# Scripting documentation

Scripts for this engine are written in **C#** or in **Luau**, and the script-select screen lists both kinds side by side.

## Choosing a language

| | C# (.NET 11) | Luau |
| --- | --- | --- |
| What it is | the engine's main language: each script is a small project that `dotnet build` turns into a `.dll` | the second, lighter choice: Roblox's typed Lua dialect, plain `.lua` files loaded from source |
| What you need | the .NET 11 SDK, and an engine built with `DNH_ENABLE_DOTNET` | a text editor; nothing to install or build |
| Change and see | build again: the running stage restarts on the new DLL | save the file: the running stage restarts |
| Safety | ordinary .NET code, trusted like any program | a sandbox: file access, memory and instruction limits set by the game's `th_dnh.def` |
| Editor | Rider or VS Code with the C# extension: completion, documentation, a debugger | VS Code with luau-lsp: completion, documentation, type checking |
| Written in it | the stage framework, the ExRumia stage and package, the default player | the same ExRumia package and default player, and the ported ph3sx samples |

Both reach the same engine through the same functions, so a stage plays the same in either (the replay tests check it frame for
frame). An engine built without the C# backend runs Luau scripts only. Pick C# for a larger game or if you know the language, Luau for
quick experiments and for scripts that must run sandboxed.

## Where to read

| Page | Read it when |
| --- | --- |
| **C#** | |
| [Getting started with C#](csharp/getting-started.md) | you want a C# script running: the SDK, the `dotnet new` template and its kinds of script, run, build and deploy, assets, editors and debugging, hot reload |
| [Scripts and tasks](csharp/scripts-and-tasks.md) | you want to understand how a C# script runs: `[Script]`, tasks and the `Yield` union, waiting for several things, `async DanmakuTask`, scenes, cleaning up |
| [The stage](csharp/the-stage.md) | you are writing a stage, a boss or a player: stage objects, firing bullets, events, boss events, pausing, common data, textures, fonts, sound |
| [Assets and build checks](csharp/build-checks.md) | you want the generated `Assets` class, or to know what a `DMK` warning or error from the build means |
| [Hosting](csharp/hosting.md) | you work on the engine's own C# side: how .NET is hosted, the repository's projects, the replay tests |
| [API reference (C#)](csharp/api-reference.md) | you know what you want to do and need the C# member for it (generated from the documentation the editor shows) |
| **Luau** | |
| [Getting started with Luau](luau/getting-started.md) | you want a Luau script running: where it goes, how it is listed, the samples, hot reload |
| [Scripting in Luau](luau/guide.md) | you want to understand how a Luau script runs: the file contract, kinds of script, events, tasks, modules, files, limits, scenes, packages, editor support |
| [API reference (Luau)](luau/api-reference.md) | you know what you want to do and need the Luau function for it (generated from the typed stubs the editor uses) |
| **Both** | |
| [The engine](engine.md) | coordinates, draw layers, `.anim` sprite files, hit areas, shot and item sheets, the stage events, determinism and replays, the game folder (`th_dnh.def`), the command line, script errors |
| [Bullet programs](bullet-programs.md) | you want thousands of bullets with logic of their own (homing, splitting, waving) without a task per bullet: the `.bullet` language |
| [Shaders](shaders.md) | you want to draw with a shader of your own: shader files, materials, the Godot-style shader language |
| [Porting from Danmakufu (.dnh)](porting-from-dnh.md) | you have a script in the old language and want to bring it over to C# or Luau |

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
        Boss.Collider(hurtbox: Collider.Circle(32), body: Collider.Circle(24));
        yield return Wait.Frames(60); // wait until the boss has arrived

        while (Boss.Life > 0)
        {
            // Twelve shots in a ring, the first one aimed at the player
            Shot.Fire(Boss.X, Boss.Y, new BulletStyle(DS.BALL_M_RED, Delay: 15), Motion.Linear(speed: 2.5, aim: true), Shape.Ring(12));

            for (int frame = 0; frame < 40 && Boss.Life > 0; frame++)
                yield return Wait.Frame;
        }

        Boss.Delete();
        CloseScript();
    }
}
```

Make the project with `dotnet new danmakufu-script -n Ring --kind single --engine <engine folder>` (install the template once from
`<engine>/template/csharp`, see [Getting started with C#](csharp/getting-started.md#your-own-script-the-project-template)), put this in its source file and run
`dotnet run`: it builds the DLL into the project's `bin/Debug/` and starts the engine on it. Every type and member is in the
[API reference (C#)](csharp/api-reference.md); the editor shows the same documentation.

The same attack in Luau:

```lua
--@kind single
--@title Ring
--@text A ring of shots every 40 frames

local Class = require("@std/class")
local BossStep = require("@std/bossscene").BossStep
local DS = require("@std/ds")
local Shot = require("@std/shot")
local Motion = require("@std/motion")
local Shape = require("@std/shape")
local Stage = require("@std/stage")
local Collider = require("@std/collider")

local Ring = Class.define(BossStep)
Ring.life = 300

function Ring.new() return setmetatable({}, Ring) end

function Ring:initialize()
  self.boss:moveTo(Stage.frameWidth() / 2, 90, 60)
end

function Ring:mainLoop()
  local boss = self.boss
  boss:collider { hurtbox = Collider.circle(32), body = Collider.circle(24) }
  task.wait(60)
  while boss.life > 0 do
    Shot.fire(boss.x, boss.y, {
      style = DS.BALL_M_RED, delay = 15, shape = Shape.ring{ n = 12 }, motion = Motion.linear{ speed = 2.5, aim = true },
    })
    task.wait(40)
  end
  boss:delete()
  script.close()
end

return Ring
```

Save it under `script/Ring/Ring.lua`, start the engine and pick it from the list. The Luau library (`@std/...`) is documented in the
[API reference (Luau)](luau/api-reference.md); the same declarations give an editor completion and type checking.
