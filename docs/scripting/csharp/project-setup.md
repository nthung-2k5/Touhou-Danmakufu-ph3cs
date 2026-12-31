---
id: DOC-034
title: "Set up, run and deploy a C# project"
type: how-to
track: none
audience: gameplay-programmer
build_scope: tooling
version: "main (engine 1.4.0.1, scripting API 1.0.0)"
prerequisites: [project-settings.md]
related: [getting-started.md, project-settings.md, debugging.md]
---

<!-- page: DOC-034 -->
# Set up, run and deploy a C# project

> **Tooling only.** This page is about the project on your machine. What ends up in the game is the DLL and its assets.

Goal: a script project that builds, starts in the engine and can be copied into a game folder. You need the .NET 11 SDK. The first script itself is in
[Getting started with C#](getting-started.md).

## Get an engine that runs C#

1. Build the engine with the CMake option `DNH_ENABLE_DOTNET`. It is off by default, and an engine without it runs Luau only. See
   [Building](https://github.com/nthung-2k5/Touhou-Danmakufu-ph3cs#building).
2. Install the .NET 11 runtime for the whole machine. The SDK brings it along.
3. Check that `managed/`, `packages/` and `template/csharp/` are next to the executable.

## Add the package source

The two packages (`Danmakufu.Sdk`, `Danmakufu.Host`) are not on nuget.org. The engine's `packages/` folder is their source.

1. Install the template once:

    ```powershell
    dotnet new install <engine>/template/csharp
    ```

2. Make the project with `--engine`. It gets a `nuget.config` that names the folder:

    ```powershell
    dotnet new danmakufu-script -n MyAttack --kind single --engine <engine>
    ```

If you left `--engine` out, or want the source for every project, add it yourself:

```powershell
dotnet nuget add source <engine>/packages --name ph3cs-engine
```

- Use an absolute path. On Windows run the command in PowerShell or cmd: from Git Bash the path may be rejected.
- For one project only, run `dotnet new nugetconfig` first and add `--configfile nuget.config`.
- `The SDK 'Danmakufu.Sdk/1.0.0' specified could not be found` means that no source has the package. `dotnet nuget list source` shows what the folder sees.

To make the packages without building the engine:

```powershell
dotnet pack extras/dotnet/src/Danmakufu.Host -c Release -o <folder>
```

```powershell
dotnet pack extras/dotnet/src/Danmakufu.Sdk -c Release -o <folder>
```

## Point the project at an engine

With `--engine` this is done. Otherwise do one of these:

- write `<DanmakufuEngineDir>` into the `.csproj`;
- set the environment variable `DANMAKUFU_ENGINE` to the engine's folder;
- start the engine once. It leaves its path where projects look for it.

The order is in [How the engine is found](project-settings.md#how-the-engine-is-found).

## Build and run

1. In the project's folder:

    ```powershell
    dotnet run
    ```

    It builds and starts the engine. A package runs at once; for any other script, the script list opens on your project.

2. Leave the stage running, change the code, and build again in a second terminal with `dotnet build`. The stage starts again with the new code.
   **F5** starts it again by hand.

A reload starts the stage from frame 0. It does not patch the running script.

## Deploy into a game folder

1. Build and copy in one step:

    ```powershell
    dotnet build -t:DanmakufuDeploy
    ```

    The output goes to `<engine>/script/MyAttack/`. Add `-p:DanmakufuDeployDir=<folder>` for another place.

2. For a package that should start by itself, name it in [`th_dnh.def`](../reference/th-dnh-def.md#package).

## Pick up rebuilt packages

**NuGet never reads a version again that is in its cache.** This only matters if you change `Danmakufu.Host` yourself without raising its version.

1. Find the cache:

    ```powershell
    dotnet nuget locals global-packages --list
    ```

2. Delete the folders `danmakufu.host` and `danmakufu.sdk` in it.
3. Build the script again.
