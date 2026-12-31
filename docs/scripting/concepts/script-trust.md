---
id: DOC-016
title: "What scripts are trusted with"
type: explanation
track: concepts-book
audience: gameplay-programmer
build_scope: runtime
version: "main (engine 1.4.0.1, scripting API 1.0.0)"
prerequisites: [tasks-and-frames.md]
related: [../reference/th-dnh-def.md, ../guides/save-data.md]
---

<!-- page: DOC-016 -->
# What scripts are trusted with

People hand scripts to each other. Starting one means running somebody else's program, and the two languages answer that differently.

## C# is ordinary .NET code

A C# script is a compiled .NET assembly. It can read and write files, open connections and start programs, as any program of yours can, and the
engine neither asks nor limits. **Run a C# script as you would run an `.exe` from the same person.** The gain is that the whole of .NET is there for a
game that wants it.

## Luau runs in a sandbox

A Luau script gets the language, the standard library and what the engine hands it. It cannot load native code or leave the game folder through a
path: `..` and symbolic links are followed first, and what counts is where the path really leads. Each script has a world of its own, so one cannot
reach into another except through a module both load.

What it may do with files comes in three levels.

| | `sandbox` (default) | `game` | `full` |
| --- | --- | --- | --- |
| read in the game folder | yes | yes | yes |
| read elsewhere | no | no | yes |
| save common data in `data/` | yes | yes | yes |
| write in the game folder | no | yes, except the files below | yes |
| write elsewhere | no | no | yes |
| write `th_dnh.def`, `config.dat`, executables, libraries and other files the system would run (`.lnk`, `.vbs` ...), `script/stdlib` | no | **no** | yes |

At every level, **writes are refused while a replay plays**, saves included, because watching a recording must not change the disk. Refused calls give
back `nil` and a message. They do not raise an error.

## Who grants file access

The level is a setting of the game, `scripting.fileAccess` in [`th_dnh.def`](../reference/th-dnh-def.md), and never of the script. **A script cannot
raise its own access.** That is also why the `game` level keeps `th_dnh.def` out of reach: a script able to edit it could give itself the rest at the
next start.

The setting fails closed. **A misspelt level reads as `sandbox`**, with a line in the log, so a typing mistake costs some convenience and not
someone's files.

Saving scores needs no extra access. A script that asks for more than `sandbox` should have a reason its author can name.

## Why limits count steps, not time

A Luau script is also limited in memory and in work: a task that makes too many calls and loop turns in a single frame is stopped with an error, and
the others go on. The obvious way would be a stopwatch, "no longer than 50 milliseconds". But a stopwatch stops a slow machine's script and not a
fast one's, and [the same replay](determinism.md) would then end differently on the two. Counting steps stops it **at the same place everywhere**. The
budget is generous, twenty million steps a frame by default, so that only runaway code meets it.

C# has no such budget. A loop that never waits [freezes the game](tasks-and-frames.md#what-a-wait-does).

The keys and defaults are in [The game folder](../reference/th-dnh-def.md), and what to do with files in
[Save scores, settings and files](../guides/save-data.md).
