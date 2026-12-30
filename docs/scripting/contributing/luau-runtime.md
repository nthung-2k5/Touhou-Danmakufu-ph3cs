---
id: DOC-077
title: "How the Luau runtime works"
type: explanation
track: none
audience: engine-contributor
build_scope: developer
version: "develop (engine 1.4.0.1, scripting API 1.0.0)"
prerequisites: [architecture.md, ../concepts/script-trust.md]
related: [../concepts/script-trust.md, add-engine-function.md]
---

<!-- page: DOC-077 -->
# How the Luau runtime works

> **Developer scope.** This explains the engine's Luau side (`src/danmakufu/luau`). To write scripts, see the [API reference](../luau/api/README.md).

## One sandbox per script

There is one Luau state for the whole program, on the main thread. All scripts live in it, but each runs on a thread of its own with its own globals. A script sees the
standard libraries, read-only, and cannot see another script's globals.

One state for each script would separate them more. But then a stage could not hand a table to its player, nor share the library's modules and events with it.
The aim is that scripts do not trip over each other, not that they defend against each other.

```text
 LuauRuntime  (one Luau state)
  |-- module cache:  @std/bullets/shot, @std/game/events, ./helper ...      shared by all
  |-- LuauScript "framework.lua"                               a task group
  |-- LuauScript "Stage1.lua"                                  a task group
  |     |-- table the file returned
  |     |-- task: mainLoop
  |     |-- task: rings            owner: object 41 (the boss)
  |     `-- groups it made         a boss step, a child script
  `-- LuauScript "RumiaPlayer.lua"                             a task group
```

`math.random` is removed, on purpose. A replay could not repeat it.

## Coroutines and task groups

A task is a coroutine. A wait is a yield, and the next tick resumes it. `task.wait(60)` simply yields 60 times. It works from any depth of calls, because the whole
coroutine stops, not one function.

Tasks are collected in *groups*. A script is one, and so is each step of a boss fight. A group ends as a whole: when an attack is over, its group is stopped, and all
that it started goes with it. Tasks that a task starts join its group.

## Task owners

A task can belong to an object or to another task. When its owner is gone, it ends, without running again. The check is made when the task would be resumed, not when
the owner goes. So deleting an object never runs script code in the middle of the engine's work.

An owner is a number: the handle of a stage object, or 2^32 plus the handle of a drawn object. The runtime does not know what these are. It asks the engine whether the
number still stands for something. That is how the tests can run it without an engine.

## Memory limit and instruction budget

Two limits hold back a script with a mistake:

- **Memory:** all scripts together, 512 MB by default. Past it an allocation fails, and the task that asked for it gets an error.
- **Budget:** 20 million steps of one task in one frame. A step is a function call or a turn of a loop. Past it the task ends with an error.

> **The budget counts steps, not time.** So it stops a script at the same place on every machine. A limit in milliseconds would end a task on a slow computer and
> not on a fast one, and a replay would drift apart.

A script cannot catch its way out. The budget stays used up until the task's step ends, so a `pcall` around the loop is stopped again at once.

Both can be changed in [`th_dnh.def`](../reference/th-dnh-def.md#scripting).

## How @std is loaded

`require("@std/bullets/shot")` reads `script/stdlib/bullets/shot.lua`: ordinary Luau source, which players can read and which ships with the game. A module runs once, and all scripts
get the same table. Modules are read with the rights of a sandboxed script, whatever the game allows otherwise: `require` never leaves the game folder.

The library calls the engine through the table `native`, whose functions are [generated](add-engine-function.md). The table is there for scripts as well, but it is not
an API: it changes without notice.

The type files in `data/game/types/std` are separate, written by hand. The editor uses them, the game does not. A test checks the bundled scripts against them.

> **File access is checked in `FilePolicy`, and nowhere else.** `fs`, `io` and `require` all ask it. A new function that opens files must do so too. A check of its own
> would sooner or later differ, and a sandbox with two doors is locked by the weaker one.

## The framework script around a stage

What the engine adds to each stage in Luau is a script too: `framework.lua`. The backend loads it before the stage. It loads the shot sheet, makes the player and the panel,
turns the engine's events into signals, and runs the boss scene for a script that is only a single attack.

Its tasks are in a group of their own that runs first each frame ([How a stage runs and ends](stage-simulation.md)). In C#, `StageFramework` does the same. Moving this
into scripts keeps the engine small, and lets a game replace parts of it, such as the panel.

What scripts may do with files: [What a script is allowed to do](../concepts/script-trust.md).
