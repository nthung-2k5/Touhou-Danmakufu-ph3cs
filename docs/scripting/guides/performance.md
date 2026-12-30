---
id: DOC-068
title: "Find slow frames"
type: how-to
track: none
audience: gameplay-programmer
build_scope: developer
version: "develop (engine 1.4.0.1, scripting API 1.0.0)"
prerequisites: [../concepts/frame-lifecycle.md]
related: [../concepts/bullet-control.md, preload-files.md]
---

<!-- page: DOC-068 -->
# Find slow frames

> **Developer scope.** The measurements here are for you while you write the game. Players never see them, and nothing of them has to be shipped.

**Goal:** find out why a stage stutters or is too slow, and fix it.

**You need** to know [what happens in a frame](../concepts/frame-lifecycle.md). At 60 frames a second, a frame has 16.7 ms.

> **Measure with a Release build of the engine.** A Debug build is many times slower, and slow in other places.

## Log slow frames

Set `DNH_PROFILE_FRAMES` to a number of milliseconds. Every frame that takes longer is written to the log:

```powershell
$env:DNH_PROFILE_FRAMES = "10"; .\th_dnh_ph3sx.exe
```

```text
Slow frame 34.2 ms: assets 0.1, scripts 31.8, render 2.3
```

Read which part is large:

| Part | Holds | Go on with |
| --- | --- | --- |
| assets | taking over what was loaded in the background | [Remove loading stalls](#remove-loading-stalls) |
| scripts | tasks, bullets, enemies, collision, and the files that scripts load | the next two sections, then [Move bullet logic out of tasks](#move-bullet-logic-out-of-tasks) |
| render | drawing, and waiting for the screen | [Use fewer batches](#use-fewer-batches) |

> **The variable is read once, when the engine starts.** Set it before, and start again after a change.

Waiting for the screen counts as render, so a limit near 16 ms reports frames that are fine.

## Find the slow Luau task

`DNH_PROFILE_TASKS` does the same for one step of one Luau task, and shows where the task stood:

```powershell
$env:DNH_PROFILE_TASKS = "2"; .\th_dnh_ph3sx.exe
```

```text
Slow task step 5.4 ms: script/MyGame/Stage1.lua:88 function rain
```

The line is where the step ended, so the slow part is before it. To make it cheaper, do less each frame: spread the work with a `yield()`, or compute it once at
the start.

For a C# script, use a .NET profiler: attach the one of Rider or Visual Studio to the running game.

## Remove loading stalls

A single slow frame, always at the same place, is nearly always a file read in the middle of the stage. The log names it without any setting:

```text
Synchronous Texture load took 41.7 ms: [script/MyGame/img/boss.png]
```

Every load of 2 ms or more is listed. [Load those files before](preload-files.md), in the background.

## Use fewer batches

The engine draws things together as long as they are alike. Each change of texture, blend mode, shader or material begins a new batch. To need fewer:

- Put many small pictures into one, and show parts of it with `SourceRect`.
- Share [one material](materials.md#share-one-between-many-shots) between all shots that look alike.
- Do not mix additive and normal objects one by one on the same layer. Give each kind a [layer](draw-layers.md).
- For hundreds of petals, snowflakes or sparks, use one [particle list](3d-backgrounds.md) and not a sprite for each.
- Give a [shader that reads the screen](../shaders.md#distort-the-screen) to few objects on few layers. Each such layer copies the whole screen.

## Move bullet logic out of tasks

A thousand bullets with a task each are a thousand script calls a frame. Go down this list and stop at the first that can do it
([which way to move a bullet](../concepts/bullet-control.md)):

1. **A motion** (`Motion.Linear`, `.After(...)`): costs nothing in the script.
2. **A bullet program**: any rule you like, run by the engine for all bullets at once ([Give bullets a program](../bullet-programs.md)).
3. **One task for all bullets**: a loop over a list, not a task for each.
4. **A task for each bullet**: for a handful.

Bullets that are out of sight cost too. Leave auto-delete on.

## Measure collision

Collision is seldom the problem, but you can measure it. The switch writes averages to a file when the stage ends:

```powershell
.\th_dnh_ph3sx.exe --collision-stats stats.json
```

What the numbers mean is in [Command line](../reference/command-line.md). If the counts are high, look for custom hit areas made of many shapes, and for
many large [erasing areas](hit-areas.md) at once.

To compare two builds of the engine itself under fixed loads, `tools/collision_bench.ps1` in the repository runs the same scenes each time
([Developer tools](../contributing/tools.md)).
