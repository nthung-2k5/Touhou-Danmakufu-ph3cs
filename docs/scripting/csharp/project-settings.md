---
id: DOC-031
title: "C# project settings"
type: reference
track: none
audience: gameplay-programmer
build_scope: tooling
version: "main (engine 1.4.0.1, scripting API 1.0.0)"
prerequisites: []
related: [project-setup.md, build-checks.md]
---

<!-- page: DOC-031 -->
# C# project settings

> **Tooling only.** These settings change how a script project builds and runs. The engine never reads them.

## Template options

`dotnet new danmakufu-script -n <name> [--kind <kind>] [--engine <folder>]`

| Option | Values | Default |
| --- | --- | --- |
| `--kind` | `single`, `plural`, `stage`, `package`, `player` | `single` |
| `--engine` | the engine's folder, absolute or relative to the new project | none: the engine is [looked up](#how-the-engine-is-found) |

| `--kind` | Makes |
| --- | --- |
| `single` | a boss attack: a ring of shots aimed at the player |
| `plural` | a boss fight: a normal attack, then a spell card |
| `stage` | a stage of falling lines of shots |
| `package` | a title screen, one stage and an end screen |
| `player` | a character with three shots forward and a bomb |

`--engine` writes `DanmakufuEngineDir` into the project, and `<engine>/packages` into a `nuget.config`.

## MSBuild properties

Set them in the `.csproj`, or for one command with `-p:Name=value`.

| Property | Default | What it does |
| --- | --- | --- |
| `DanmakufuEngineDir` | empty: looked up | the engine's folder, absolute or relative to the project |
| `DanmakufuEngineExecutable` | `<DanmakufuEngineDir>/<DanmakufuEngineName>` | the executable itself |
| `DanmakufuEngineName` | `th_dnh_ph3cs` | its name, without `.exe` |
| `DanmakufuEngineRegistration` | `ph3cs/engine.txt` in the user's profile | the file where the engine started last wrote its path |
| `DanmakufuWarnNoEngine` | `true` | `false` turns DMK0001 off |
| `DanmakufuDeployDir` | `<engine>/script/<AssemblyName>/` | where `DanmakufuDeploy` copies to |
| `DanmakufuAssetsFolder` | `assets` | the folder that is copied next to the DLL |
| `DanmakufuGenerateAssets` | `true` | `false`: no generated `Assets` class for that folder |
| `DanmakufuAssetsClass` | `Assets` | the name of that class |
| `DanmakufuReferenceHost` | `true` | `false`: no reference to the `Danmakufu.Host` package |
| `DanmakufuApiVersion` | the SDK's version | **read only** |

The SDK sets these for you; a project can change them:

| Property | Value | Why |
| --- | --- | --- |
| `TargetFramework` | `net11.0` | |
| `Nullable`, `ImplicitUsings` | `enable` | |
| `EnableDynamicLoading` | `true` | the engine loads the DLL in a context of its own |
| `AppendTargetFrameworkToOutputPath` | `false` | the output is `bin/Debug/` |
| `DebugType` | `portable` | the `.pdb` gives breakpoints and line numbers |
| `WarningsAsErrors` | adds `CS8509` | a `switch` that forgets a case fails the build |

## Targets

| Command | What it does |
| --- | --- |
| `dotnet build` | writes the DLL, its `.pdb` and the assets into `bin/Debug/` |
| `dotnet run` | builds, then starts the engine on the project's DLL: a package runs at once, anything else opens the script list |
| `dotnet build -t:DanmakufuDeploy` | builds, then copies the output into `DanmakufuDeployDir` |

## How the engine is found

The first of these that gives an engine is used:

1. `DanmakufuEngineDir`, in the project or on the command line.
2. The environment variable `DANMAKUFU_ENGINE`, the engine's folder.
3. The engine started last. An engine with the C# backend writes its path to `ph3cs/engine.txt` each time it starts, under `%APPDATA%` (Windows),
   `~/Library/Application Support` (macOS) or `$XDG_DATA_HOME`, else `~/.local/share` (others). A finished game and the replay test write nothing.

Building needs no engine. Without one, `dotnet build` warns ([DMK0001](build-checks.md#sdk-diagnostics)), and `dotnet run` and `DanmakufuDeploy` stop with DMK0002
or DMK0003.

## API version rules

The packages have the version of the scripting API, not of the engine. It is 1.0.0 now.

| The script was built against | The engine |
| --- | --- |
| the same version | runs it |
| an older minor version | runs it |
| **a newer minor version** | **refuses it**, with a message on screen |
| **another major version** | **refuses it**, with a message on screen |

- The minor version grows when the API gains something, the major version when it loses or changes something.
- The project names the version in its first line: `<Project Sdk="Danmakufu.Sdk/1.0.0">`.
