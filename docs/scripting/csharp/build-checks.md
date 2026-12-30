---
id: DOC-033
title: "Build diagnostics (DMK)"
type: reference
track: none
audience: gameplay-programmer
build_scope: tooling
version: "develop (engine 1.4.0.1, scripting API 1.0.0)"
prerequisites: []
related: [assets.md, ../concepts/determinism.md]
---

<!-- page: DOC-033 -->
# Build diagnostics (DMK)

> **Tooling only.** These checks run while a script project builds, in `dotnet build` and in the editor. Nothing of them is part of the game.

The `Danmakufu.Sdk` project SDK and the analyzers in the `Danmakufu.Host` package report them. A project made from the template has both. The names the
build generates from assets are in [Use generated asset names in C#](assets.md).

## SDK diagnostics

| Id | Severity | Meaning |
| --- | --- | --- |
| DMK0001 | warning | no engine is known (`dotnet run` and deploying need one) |
| DMK0002, DMK0003 | error | `dotnet run` / `DanmakufuDeploy` without an engine |

`-p:DanmakufuWarnNoEngine=false` turns DMK0001 off. How the engine is found is in [Project settings](project-settings.md#how-the-engine-is-found).

## Asset diagnostics

| Id | Severity | Meaning |
| --- | --- | --- |
| DMK1001 | warning | an `.anim` file the engine refuses, with its line |
| DMK1002 | warning | an `.anim` file's texture is not among the assets |
| DMK1004 | info | a generated name was numbered to keep it unique |
| DMK1005 | warning | an `.anim` file is declared but cannot be read |
| DMK1006 | warning | a sheet has a key the engine does not know |
| DMK1007 | warning | two graphics of a sheet have the same id |
| DMK1008 | warning | a graphic of a sheet has no id, or one the engine does not take |
| DMK1009 | warning | a graphic of a sheet goes outside its picture |
| DMK1010 | warning | a sheet is in the format of ph3, which the engine does not read |
| DMK1011 | warning | anything else the engine refuses a sheet for, with its line: text that is not TOML, a value of the wrong kind |

- DMK1001 applies the engine's own rules for [`.anim` files](../reference/anim-files.md).
- DMK1006, 1007, 1008 and 1011: **the engine does not load such a [sheet](../reference/shot-item-sheets.md#errors) at all.** DMK1006 is reported once per
  key and sheet.
- DMK1010: [convert the sheet](../reference/shot-item-sheets.md#convert-a-ph3-sheet).
- DMK1009 needs the picture to be a `.png` or `.bmp` among the assets, given relative to the sheet (`./` or `../`).

## Common data diagnostics

They are about [typed areas](../guides/save-data.md#declare-typed-areas-in-c).

| Id | Severity | Meaning |
| --- | --- | --- |
| DMK1101 | error | a `[CommonDataArea]` class (or a class it is in) is not `partial`, or is generic |
| DMK1102 | error | a partial property of it is not `static` |
| DMK1103 | error | a property's type is not one common data holds |
| DMK1104 | warning | two properties read and write the same key |
| DMK1105 | warning | a `[DefaultValue]` that is not a constant of the property's type (left out) |

## Frame task diagnostics

A script runs one frame at a time on the engine's thread ([Tasks and frames](../concepts/tasks-and-frames.md)). These compile, and fail when
they run:

| Id | Severity | What | Fix |
| --- | --- | --- | --- |
| DMK2001 | warning | `while (true)`, `for (;;)` or `do ... while (true)` with no `await`, no `yield return` and no way out (`break` of this loop, `return`, `throw`, `yield break`, `goto`): it never ends within the frame, and the engine freezes | wait inside: `await Wait.Frame` / `yield return Wait.Frame` |
| DMK2002 | **error** | awaiting a .NET `Task` (or anything that is not a frame wait, routine, signal or DanmakuTask) inside an `async DanmakuTask`: it throws there | `Wait.Frames(n)`; the code fix turns `await Task.Delay(1000)` into `await Wait.Frames(60)` |
| DMK2003 | **error** | a frame wait, routine, signal or DanmakuTask awaited in an `async` method that returns `Task`, `ValueTask` or `void` (an `async` lambda given to `Connect`, for one): it throws there | return `DanmakuTask`; the code fix changes the method's return type |
| DMK2004 | warning | an `async` method that is not a DanmakuTask at all: after its first `await` it carries on on the thread pool, where the script API must not be used | as DMK2003; suppress it for .NET work that never touches the engine |
| DMK2005 | warning | a DanmakuTask or an iterator routine called and thrown away (`Volley();` or `_ = Volley();`): it is cold, so none of its code runs | the code fixes: `AddTask(Volley());` (where the script's `AddTask` is in reach), `await Volley();` in a DanmakuTask, `yield return Volley();` in an iterator |

For DMK2005 the compiler's own CS4014 ("not awaited, so it carries on") is hidden on a DanmakuTask: a DanmakuTask that is not awaited
does not carry on, it does not start. A `Yield` is not a routine: `_ = Boss.MoveTo(...)` starts the move and is fine.

**The script API must not be used from the thread pool** (DMK2004, DMK2008): it is not thread-safe, and the engine does not wait for other threads.

## Replay diagnostics

A replay holds the keys pressed and the seed of the stage's random generator; everything else has to come out the same by itself
([Determinism and replays](../concepts/determinism.md)). These do not:

| Id | What | Instead |
| --- | --- | --- |
| DMK2006 | `new Random()`, `Random.Shared`, `Guid.NewGuid()`, `RandomNumberGenerator` | `Stage.Rand(min, max)`, `Stage.RandInt(min, max)` |
| DMK2007 | `DateTime.Now`, `UtcNow`, `Today`, `DateTimeOffset.Now`, `Environment.TickCount`, `Stopwatch`, `TimeProvider.System` | count frames |
| DMK2008 | `Task.Run`, `Task.Factory.StartNew`, `Parallel`, `ThreadPool`, `new Thread`, timers | do it in a task, a frame at a time |

They are warnings: suppress one where it cannot change what happens in a stage, such as the date written into a replay file:

```csharp
#pragma warning disable DMK2007 // the date shown in the replay list
var file = new ReplayFile { PlayerName = PlayerName, Date = DateTime.Now };
#pragma warning restore DMK2007
```

`Stage.Rand` and `Stage.RandInt` include both ends. Where a `Random` is the right thing (a menu, a tool, an effect a replay need not
match), `RandomExtensions` gives it what it lacks: `NextInc(1, 6)`, C# ranges (`Next(0..items.Length)` leaves the end out as
ranges do, `NextInc(1..6)` keeps it), and real numbers between two values, `NextSingle(0.5f, 1.5f)` and `NextDouble(min, max)` up
to the maximum, `NextSingleInc` and `NextDoubleInc` with it.

## Changing a severity

In the project's `.editorconfig`, as for any other analyzer:

```ini
dotnet_diagnostic.DMK2007.severity = none
```
