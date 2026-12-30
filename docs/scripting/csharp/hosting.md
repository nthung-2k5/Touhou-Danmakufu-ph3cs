---
id: DOC-075
title: "How the engine hosts C#"
type: explanation
track: none
audience: engine-contributor
build_scope: developer
version: "develop (engine 1.4.0.1, scripting API 1.0.0)"
prerequisites: [../contributing/architecture.md]
related: [../contributing/add-engine-function.md, ../contributing/change-csharp-api.md]
---

<!-- page: DOC-075 -->
# How the engine hosts C#

> **Developer scope.** This explains how .NET runs inside the engine. Writing a script needs none of it: begin with [Getting started with C#](getting-started.md).

## Coral and the runtime

The engine is a C++ program. A library named [Coral](https://github.com/nthung-2k5/Touhou-Danmakufu-ph3cs/tree/develop/external/Coral) starts the .NET runtime inside
it and lets both sides call each other. The repository has a copy with changes of its own. `FORK_PATCHES.md` in its folder lists them, so that they can be carried
over to a newer version. The largest are about loading assemblies from memory, unloading them, and MinGW.

The managed half of the engine is `Danmakufu.Host.dll`: the classes scripts use, the task scheduler, the stage framework. It lies in the game's `managed/` folder.

> **Every call into managed code holds one mutex.** The script list reads assemblies on a worker thread while the main thread may be running a script, and Coral's
> caches are not made for two threads. A slow listing can therefore hold up a frame. It cannot break one.

## One load context per script

.NET cannot unload a single assembly, only a *load context* with all that is in it. So there are two kinds:

```text
  C++ engine
  ================ native boundary: function pointers, one mutex ================
  shared context, loaded once, never unloaded
     Coral.Managed.dll     Danmakufu.Host.dll
              ^                    ^
              |  both resolve "Danmakufu.Host" to this one
     +--------+---------+  +-------+----------+
     | context 1        |  | context 2        |     one for each script DLL,
     |   MyGame.dll     |  |   Player.dll     |     collectible
     |   SomeLibrary.dll|  |                  |
     +------------------+  +------------------+
```

- **`Danmakufu.Host` must exist once.** If a script brought its own copy, its `Sprite2D` and the engine's would be two different types, and every cast between them
  would fail. So script projects refer to it without copying it, and the context hands out the shared one.
- **Assemblies are read into memory first.** Windows locks a DLL that is loaded from a file. From memory nothing is locked, and you can rebuild while the game runs.

Leaving a stage unloads the context. That is only a request: .NET frees it once nothing refers to it any more.

> **A static field or a thread that holds a script's type stops it from being unloaded.** The old code then stays in memory, one copy for each reload. The engine
> looks after a few seconds whether the context is really gone, and logs it if not. Static fields *of the script* are no problem; they go with it. The trouble is a
> reference from outside: a thread that still runs, a timer, or an event of a .NET class that you did not disconnect from.

## How C# calls the engine

The engine's functions are plain C functions. At start, their addresses are handed to managed code, as function pointers. `Native.g.cs` has a field and a small
method for each, and is [generated](../contributing/add-engine-function.md) from the C++ headers.

The usual way, `DllImport`, would need these functions to be exported from the program. That ties the scripts to the program's file name, and is awkward on some
platforms. Pointers avoid that, and cost less for each call.

The other direction goes through few entry points: load, tick, unload, list. Within a tick, the host runs all tasks in C#, without crossing the boundary for each.

## Listing scripts without loading them

The script list shows title and description, which stand in the `[Script]` attribute. Loading each assembly to read them would run foreign code only to show a menu, and
fill the memory. Instead the assembly's *metadata* is read as a file. So a script with a mistake still appears, and shows it only when it is started.

## API version checks

A script is compiled against one version of `Danmakufu.Host` and runs with that of the engine. If the two do not fit, the script would fail somewhere in the middle of a
stage, with a message about a missing method. So the engine compares the versions before it loads the script.

It refuses another major version, and a newer minor version than its own. An older minor version is fine: what the script uses is still there. How to raise the
number: [Change the C# scripting API](../contributing/change-csharp-api.md).

## Limits

- **The .NET 11 runtime must be installed on the machine.** It cannot be put into the game's folder.
- The sample scripts from `ph3sx` exist in Luau only.
- C# stages have been played on Windows only (MinGW build). On the other platforms the backend is built and its tests pass.
- C# 15 unions, which the tasks use, are new. Look at the .NET release notes before you rely on details of them.
- **C# scripts are not confined.** They can do what any program can. See [What a script is allowed to do](../concepts/script-trust.md).
