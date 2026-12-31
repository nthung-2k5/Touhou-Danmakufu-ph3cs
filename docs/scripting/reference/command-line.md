---
id: API-045
title: "Command line and environment variables"
type: reference
track: api-reference
audience: engine-contributor
build_scope: developer
version: "main (engine 1.4.0.1, scripting API 1.0.0)"
prerequisites: []
related: [../csharp/project-setup.md, ../guides/performance.md, ../contributing/tests.md]
---

# Command line and environment variables

> **Developer scope.** Release builds of the engine accept these flags too, but they are for development and testing. A finished game needs none of them.

## Summary

`th_dnh_ph3cs [flags] [script file] [-- script arguments]`

With no arguments the engine opens the title menu, or starts the package that [`th_dnh.def`](th-dnh-def.md) names. Flags may come in any order. An unknown flag is
ignored.

## Script file

```powershell
./th_dnh_ph3cs script/MyGame/Main.lua
```

A `.lua`, `.luau` or `.dll` file, relative to the working folder. Dropping a file on the executable does the same.

| The file holds | What happens |
| --- | --- |
| one package | it runs at once. When it ends, or on **R**, the engine opens the script list on its folder |
| anything else | the script list opens on its folder; with one script in the file, its Play menu is open |

- A file outside `script/` works as if its folder was given with `--script-dir`. A Luau script has to be in the engine's folder.
- `dotnet run` passes the project's DLL.
- A game folder whose `th_dnh.def` names a package ignores the file.

## Flags

| Flag | Value | What it does |
| --- | --- | --- |
| `--script-dir <folder>` | a folder; relative to the working folder | lists the scripts of a folder outside `script/`, and opens the script list there. May be given several times. `dotnet run` passes it, with the DLL as the script file |
| `--show-hitboxes` | none | draws every hit area over every stage |
| `--replay-ignore-program-hash` | none | plays a replay even if a bullet program it ran has changed since |
| `--collision-stats <out.json>` | a file | writes timings and counts of the collision checks when a stage ends, averaged after its first 60 frames |

### Replay test

`--replay-test` plays the first stage of a replay as fast as the machine allows, writes a report and exits. The keys that are held are ignored.

| Flag | Value | Default |
| --- | --- | --- |
| `--replay-test <file.rpy>` | the replay; relative to the working folder | required |
| `--script <file>` | the stage script, relative to the executable | required |
| `--type <class>` | for a C# DLL: the full class name, `Namespace.Class` | the first script class |
| `--player <file>` | the player script | the one the stage picks |
| `--player-type <class>` | for a C# DLL: its class | the first |
| `--report <out.json>` | where the report goes, relative to the working folder | `replay-report.json` |
| `--max-frames <n>` | stop after `n` frames; 0 plays until the stage ends | 0 |
| `--invincible` | none; keeps the player invincible | off |

The report is described in [File formats](../contributing/file-formats.md#replay-test-report).

## Script arguments

What follows `--` is not for the engine. A package or a menu reads it as a list of texts, in order: `GameSystem.Arguments` in C#, `System.arguments()` of
`@std/engine/system` in Luau.

```powershell
./th_dnh_ph3cs -- stage=2 debug
```

- The engine reads no flag after `--`, and scripts see nothing before it. Without a `--` the list is empty.
- **A stage cannot read them**, nor can its player or boss steps: it is an error. A replay does not record them, so it would play back differently. Read them in the
  package and hand the value over: [Start from the command line](../guides/play-stages.md#start-from-the-command-line).
- With `dotnet run`, write `--` twice, as the first belongs to `dotnet`: `dotnet run -- -- stage=2`.

> **Players can pass arguments too.** Take a shortcut for testing out of the finished game.

## Environment variables

Read once, the first time they are needed.

| Variable | Value | What it does |
| --- | --- | --- |
| `DNH_PROFILE_FRAMES` | milliseconds | logs each frame that takes longer (`Slow frame ... ms: assets, scripts, render`) and each stage update that does (`Slow stage update ... ms: tick, renderAll, harness`) |
| `DNH_PROFILE_TASKS` | milliseconds | Luau: logs each step of a task that takes longer (`Slow task step ... ms`) with its stack |

A value that is not a number, or 0, turns them off. `DANMAKUFU_ENGINE` is read by the C# project SDK, not by the engine
([Project settings](../csharp/project-settings.md#how-the-engine-is-found)).

## Example

```powershell
th_dnh_ph3cs --replay-test tests/replays/exrumia_synthetic.rpy --script script/ExRumia/ExRumia.dll --report out.json
```

```powershell
$env:DNH_PROFILE_FRAMES = 12; ./th_dnh_ph3cs --show-hitboxes
```

## Errors

| Case | What happens |
| --- | --- |
| the script file does not exist | an error in the log; the engine starts without it |
| `--script-dir` names no folder | a warning in the log; the folder is left out |
| `--replay-test` without a replay or a script, or `--max-frames` is not a number of 0 or more | the usage line goes to the error output, and the engine starts as if no test had been asked for |
| the replay or the script cannot be loaded | an error in the log, and the engine exits |
| a flag without its value | the flag is ignored |
