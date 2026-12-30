---
id: DOC-001
title: "Scripting documentation: choosing a language"
type: explanation
track: concepts-book
audience: gameplay-programmer
build_scope: runtime
version: "develop (engine 1.4.0.1, scripting API 1.0.0)"
prerequisites: []
related: [csharp/getting-started.md, luau/getting-started.md, concepts/tasks-and-frames.md]
---

<!-- page: DOC-001 -->
# Scripting documentation: choosing a language

A game made with this engine is a set of scripts, written in **C#** or in **Luau**. This page explains what a script is, how the two
languages differ, and where to read on.

## What a script is

A script is a program the engine runs a little at a time, sixty times a second. It makes a boss, fires bullets, plays music, and waits in
between. The engine does the rest by itself: it moves the bullets, tests what touches what, and draws the picture. A script comes in one of
five kinds: one attack (`single`), a boss fight of several attacks (`plural`), a stage (`stage`), a whole game (`package`) or a player
character (`player`). The script-select screen lists the scripts of both languages side by side.

In C#, a boss attack that fires a ring of shots at the player every 40 frames (what `dotnet new danmakufu-script --kind single` gives you):

```csharp
using Danmakufu;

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

The same attack in Luau:

```lua
--@kind single
--@title Ring
--@text A ring of shots every 40 frames

local Class = require("@std/core/class")
local BossStep = require("@std/game/bossscene").BossStep
local DS = require("@std/bullets/ds")
local Shot = require("@std/bullets/shot")
local Motion = require("@std/bullets/motion")
local Shape = require("@std/bullets/shape")
local Stage = require("@std/game/stage")
local Collider = require("@std/game/collider")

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

The two do the same thing, line for line: the engine calls have the same names, in the style of each language.

## C# or Luau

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

> **A stage can only use a player written in its own language.** A C# stage offers the C# players and a Luau stage the Luau ones, so a
> game with characters of its own needs them in the language of its stages.

## What both languages share

Everything that is not the language itself is one engine underneath: the playfield and its coordinates, the draw layers, the events, the
sheets and animation files, the shader and bullet program languages, the replays, the game folder. Those pages are written once and give both
spellings, C# first. A C# member is `Shot.FireOne`, the same member in Luau is `Shot.fireOne`; an object method is `boss.MoveTo(...)` in one
and `boss:moveTo(...)` in the other.

What differs is around the edges. Pause events and typed save data exist in C# only, reading and writing files is .NET's own business in C# and
[a matter of permission](concepts/script-trust.md) in Luau, and the ph3sx sample scripts were ported to Luau only.

## Where to go next

```mermaid
flowchart TD
  Start([New here]) --> Pick{Which language?}
  Pick -->|C#| TC[Getting started with C#]
  Pick -->|Luau| TL[Getting started with Luau]
  TC --> Concepts[Concepts: how it works]
  TL --> Concepts
  Concepts --> Guides[How-to guides: get one thing done]
  Guides --> Ref[Reference: look something up]
  Ref --> AC[C# API reference]
  Ref --> AL[Luau API reference]
```

| You want to | C# | Luau |
| --- | --- | --- |
| get a first script running | [Getting started with C#](csharp/getting-started.md) | [Getting started with Luau](luau/getting-started.md) |
| understand how it works | [Scripts, tasks and frames](concepts/tasks-and-frames.md), then [one frame](concepts/frame-lifecycle.md) | the same |
| get one thing done | [Fire bullets](guides/fire-bullets.md), [write a boss fight](guides/boss-fights.md), [play stages from a package](guides/play-stages.md) | the same |
| look something up | [API reference (C#)](csharp/api/README.md), [project settings](csharp/project-settings.md), [build diagnostics](csharp/build-checks.md) | [API reference (Luau)](luau/api/README.md), [script files](luau/script-files.md) |
| look up a file format or a list | [stage events](reference/stage-events.md), [waits](reference/waits.md), [`th_dnh.def`](reference/th-dnh-def.md), [sheets](reference/shot-item-sheets.md) | the same |
| bring over an old `.dnh` script | [Port a .dnh script](porting-from-dnh.md) | the same |
| finish and hand out a game | [Turn a package into a standalone game](shipping/standalone-game.md) | the same |
| work on the engine | [How the engine is put together](contributing/architecture.md) | the same |
