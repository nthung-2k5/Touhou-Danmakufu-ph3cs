# Getting started with C#

C# is the engine's main scripting language; Luau scripts run beside C# ones ([Getting started with Luau](../luau/getting-started.md)). A C# script is a
small project that `dotnet build` turns into a `.dll`; the engine loads it into a load context of its own and reloads it when you
build again. The script-select screen lists C# and Luau scripts side by side, and a stage may use a player of its own kind only (a C#
stage lists the C# players).

The rest of the C# documentation:

| Page | What is there |
| --- | --- |
| [Tasks and frames](../concepts/tasks-and-frames.md), [Run, stop and combine tasks](../guides/tasks.md) | how a script runs, tasks and `Yield`, waiting, stopping a task, `Result<T>`, `async DanmakuTask` |
| [Scenes and packages](../concepts/scenes-and-packages.md), [Object lifetime](../concepts/object-lifetime.md) | the kinds of script, results of scenes, cleaning up |
| [Fire bullets](../guides/fire-bullets.md), [Stage events](../guides/events.md), [Boss fights](../guides/boss-fights.md), [Players](../guides/players.md) | what happens in a stage; the sidebar and the [overview](../README.md) list the other guides |
| [Assets and build checks](build-checks.md) | the generated `Assets` class (and the classes of `.anim` files and named sheets), and what the build reports: frame-task and replay mistakes |
| [Hosting](hosting.md) | how the engine runs .NET, working on the engine's own C# side, the replay tests, limits |
| [API reference (C#)](api/README.md) | every public type and member of `Danmakufu.Host` (the same documentation the editor shows) |
| [Coordinates](../concepts/coordinates.md), [Draw layers](../concepts/draw-layers.md), [Determinism and replays](../concepts/determinism.md), [`th_dnh.def`](../reference/th-dnh-def.md) | what C# and Luau share |
| [Shaders](../shaders.md) | shaders and materials, and the engine's shader language |

## What you need

- The **.NET 11 SDK** to build scripts, and the **.NET 11 runtime** (installed machine-wide) to run them.
- An engine built with the C# backend: the CMake option `DNH_ENABLE_DOTNET` (off by default; an engine built without it runs Luau
  scripts only).

```
cmake -S . -B build -DDNH_ENABLE_DOTNET=ON
cmake --build build --target DnhExecutor
```

CI builds it on Windows (MinGW and MSVC), Linux and macOS and runs the host's unit tests there; C# stages have been played, and the C#
replay test run, on Windows (MinGW) only so far.

The build leaves, next to the executable:

| Folder | What is there |
| --- | --- |
| `managed/` | `Coral.Managed.dll` and `Danmakufu.Host.dll`: the runtime host and the script API every script references |
| `packages/` | `Danmakufu.Sdk` and `Danmakufu.Host` as NuGet packages, which script projects build with (see below) |
| `template/csharp/` | the `dotnet new` template for script projects |
| `script/ExRumia/`, `script/player/default_player/` | the C# ExRumia stage and package, and the default player (Rumia) |
| `script/hello_cs/` | `HelloSprite`, the smallest script |

## Your own script: the project template

The build copies a `dotnet new` template to `template/csharp/` next to the executable. Install it once, then make a project anywhere:

```
dotnet new install <engine>/template/csharp
dotnet new danmakufu-script -n MyAttack --kind single --engine <engine>   # --kind: single, plural, stage, package, player
cd MyAttack
dotnet run                                                               # builds, then starts the engine on the script
```

`--kind` picks what you start from; each gives one small, working source file:

| `--kind` | You get | Run it |
| --- | --- | --- |
| `single` (default) | a boss attack (`BossStep`): a ring of shots aimed at the player | from the script list, as a stage |
| `plural` | one boss scene that plays a normal attack and then a spell card (timer, spell bonus) | from the script list, as a stage |
| `stage` | a stage whose timeline fires falling lines of shots and ends itself | from the script list |
| `package` | a title screen (Start / Quit), one stage, and an end screen (Retry / Title / Quit); no replays or pause (see ExRumia's package for those) | from the script list, or as the `[package]` of a game folder's [`th_dnh.def`](../reference/th-dnh-def.md) |
| `player` | a character: three shots forward and a bomb that clears the screen; borrows the default player's picture and shot sheet | it appears in the player-select screen of every C# stage |

A spell card is only "captured", and its bonus paid, when the player neither bombed nor was shot down during it. The stage counts both
itself; a player script has nothing to report.

**The project needs no engine to build.** It uses the `Danmakufu.Sdk` project SDK (`<Project Sdk="Danmakufu.Sdk/1.0.0">`), which
references the `Danmakufu.Host` package: the API as a reference assembly only, the public types and members without their code, with
its XML documentation. Nothing of it is copied next to the script; the engine runs every script against the `Danmakufu.Host` it loaded
itself. The engine's build puts both packages in `<engine>/packages/`, a local package source ([below](#the-local-package-source)).

### The local package source

`Danmakufu.Sdk` and `Danmakufu.Host` are not on nuget.org yet: a script project gets them from the engine's `packages/` folder, used
as a local NuGet source (a folder of `.nupkg` files). The engine's build makes that folder; to make the packages without building the
engine, pack them from the repository:

```
dotnet pack extras/dotnet/src/Danmakufu.Host -c Release -o <folder>
dotnet pack extras/dotnet/src/Danmakufu.Sdk -c Release -o <folder>
```

Then tell NuGet about the folder, in one of three ways:

- **`dotnet new danmakufu-script --engine <engine>`** does it for you: the new project gets a `nuget.config` that adds
  `<engine>/packages` beside your other sources. Nothing else to do.
- **For one project** made without `--engine` (or one of your own): add a `nuget.config` next to it.

    ```
    dotnet new nugetconfig
    dotnet nuget add source <engine>/packages --name ph3cs-engine --configfile nuget.config
    ```

    `dotnet new nugetconfig` writes a file that starts with `<clear />` and lists nuget.org only, so the project sees nuget.org and the
    engine's folder and none of your machine's other sources; delete the `<clear />` line to keep them.

- **For every project on the machine**: add the folder to your user NuGet configuration (`%APPDATA%\NuGet\NuGet.Config` on Windows,
  `~/.nuget/NuGet/NuGet.Config` elsewhere).

    ```
    dotnet nuget add source <engine>/packages --name ph3cs-engine
    ```

Use an absolute path, or one relative to the `nuget.config` it is written in. `dotnet nuget list source` shows the sources a folder
sees, and `dotnet restore` then finds `Danmakufu.Sdk` (an error that the SDK `Danmakufu.Sdk/1.0.0` could not be resolved means no
source has it). On Windows, run `dotnet nuget add source` from PowerShell or cmd: from Git Bash it may reject the path as invalid.

**Rebuilt packages of the same version are not picked up.** NuGet copies a package into its cache (`~/.nuget/packages`) the first time
it restores it and never looks at the source again for that version. The engine raises the version whenever the API changes
([API versions](#api-versions)), so this only bites while you change `Danmakufu.Host` yourself: then clear the two packages from the
cache before building the script again.

```
dotnet nuget locals global-packages --list      # where the cache is
```

and delete its `danmakufu.host` and `danmakufu.sdk` folders (or `dotnet nuget locals global-packages --clear`, which empties all of
it).

## Run, build, deploy

| Command | What it does |
| --- | --- |
| `dotnet build` | writes `MyAttack.dll`, its `.pdb` and the assets into `bin/Debug/` |
| `dotnet run` | builds, then starts the engine on the project's DLL: a package runs at once, anything else opens the script list |
| `dotnet build -t:DanmakufuDeploy` | builds, then copies the output into `<engine>/script/MyAttack/` (`-p:DanmakufuDeployDir=...` elsewhere); a package that a game folder's `th_dnh.def` names has to be there |

**`--script-dir <folder>`** (any number of times) makes the engine list the scripts of a folder outside `script/`: it opens the script
list on that folder, with the Play menu already open when it holds a single script; going up shows it as a folder of the top level, and
its scripts are mixed into every other list (a player script shows in the player select of every C# stage). The script's
`ScriptDirectory` is then its absolute folder.

### Finding the engine

**`--engine` is optional.** Given, it is written into the project as `DanmakufuEngineDir` (absolute, or relative to the project;
backslashes are fine, the template turns them into `/`) and the engine's `packages/` folder into `nuget.config`. Left out, `dotnet new`
prints a warning, and the project finds an engine when it needs one, in this order:

1. `DanmakufuEngineDir` in the `.csproj`, or `-p:DanmakufuEngineDir=...`;
2. the `DANMAKUFU_ENGINE` environment variable (the engine's folder);
3. the engine started last: an engine with the C# backend writes the path of its executable to `ph3cs/engine.txt` under `%APPDATA%`
   (Windows), `~/Library/Application Support` (macOS) or `$XDG_DATA_HOME`, else `~/.local/share` (others), each time it starts. A game
   started from its `th_dnh.def` package and the replay test write nothing.

When none of them gives an engine, `dotnet build` still builds and warns (`DMK0001`, silenced by `-p:DanmakufuWarnNoEngine=false`), and
`dotnet run` stops with an error saying what to set (`DMK0002`).

### Project settings

Every setting of the SDK is an MSBuild property: set it in the `.csproj`, or for one command with `-p:Name=value`.

| property | default | what it does |
| --- | --- | --- |
| `DanmakufuEngineDir` | empty: looked up as above | the engine's folder, absolute or relative to the project |
| `DanmakufuEngineExecutable` | `<DanmakufuEngineDir>/<DanmakufuEngineName>` | the engine's executable itself, for one that is not in its own folder or has another name |
| `DanmakufuEngineName` | `th_dnh_ph3cs` | the executable's name in that folder, without `.exe` |
| `DanmakufuEngineRegistration` | `ph3cs/engine.txt` in the user's profile, as above | the file the last engine started wrote its path into |
| `DanmakufuWarnNoEngine` | `true` | `false` silences the `DMK0001` warning when no engine is found |
| `DanmakufuDeployDir` | `<engine>/script/<AssemblyName>/` | where `DanmakufuDeploy` copies the output |
| `DanmakufuAssetsFolder` | `assets` | the folder copied next to the DLL ([Assets](#assets)) |
| `DanmakufuGenerateAssets` | `true` | `false` leaves the folder's files out of the generated `Assets` class ([Assets and build checks](build-checks.md)) |
| `DanmakufuAssetsClass` | `Assets` | the name of that class |
| `DanmakufuReferenceHost` | `true` | `false` leaves out the reference to the `Danmakufu.Host` package, for a project that brings its own |

`DanmakufuApiVersion` is the scripting API version of the SDK in use ([API versions](#api-versions)); read it, do not set it.

## Assets

The template has an `assets/` folder; everything under it (subfolders too) is copied by `dotnet build` next to the DLL, without the
`assets/` part: `assets/boss.png` becomes `bin/Debug/boss.png` and `assets/sfx/shot.wav` becomes `bin/Debug/sfx/shot.wav` (and
`<engine>/script/MyAttack/boss.png` once deployed). The same goes for sounds, models and data files.

Every one of those files is also a member of the generated `Assets` class, with its full path: `sprite.SetTexture(Assets.Boss_png)`,
`Sound.PlaySe(Assets.Sfx.Shot_wav)`. It works anywhere (a player script, a static field), and a file that is renamed or removed fails
the build where it is used. An `.anim` file also gets a class of its clips and values, and a sheet that names its graphics a class of
their ids: see [Assets and build checks](build-checks.md).

The path can also be built by hand from the script's own folder: `sprite.SetTexture(ScriptDirectory + "boss.png")`.
`ScriptDirectory` belongs to a script instance and is empty in a constructor; where there is none (a static field initializer, a static
helper, a player script) ask for the DLL's folder by its assembly:
`static readonly string Dir = Scheduler.DirectoryOf(typeof(MyAttack).Assembly);` (ending with `/`: relative to the engine folder for a
DLL inside it, absolute for one outside it, such as a project's `bin/Debug/`; known before any of your code runs).
`[Script(Image = "./preview.png")]` takes `./` for the DLL's folder.

The copy rule is in `Danmakufu.Sdk` (an `Include` of `assets/**` whose `Link` is the file's path without the `assets/` part;
`DanmakufuAssetsFolder` names another folder); the folder's own README is not copied.

## Editors and debugging

The project comes with a `MyAttack.slnx` solution file, for Rider and the VS Code C# Dev Kit; `dotnet build` works on either. The
documentation in the `Danmakufu.Host` package shows in both editors as tooltips and in completion; the same text is in the
[API reference](api/README.md).

The `.pdb` is loaded along with the DLL, so a debugger can bind breakpoints in your script and stack traces carry line numbers
(`at MyAttack.MyAttack.MainLoop()+MoveNext() in Single.cs:line 21`). Use the Debug build, the default.

| Editor | Build and run | Debug |
| --- | --- | --- |
| **VS Code** (C# Dev Kit or the C# extension) | `Ctrl+Shift+B` builds; the task **run engine** runs `dotnet run` (`.vscode/tasks.json`) | start the engine, then the launch configuration **Attach to engine** (`.vscode/launch.json`) |
| **Rider** | the launch profile **Danmakufu engine** (`Properties/launchSettings.json`) runs the project, as `dotnet run` does | **Run > Attach to Process**, pick `th_dnh_ph3cs.exe` (CoreCLR) |
| **Command line** | `dotnet run` | `dotnet-dump`/`dotnet-trace` attach as to any .NET process |

The template also carries an `.editorconfig` that makes a forgotten case in a `switch` over a union an error (`CS8509`) in your
editor as well as in the build (the SDK makes it an error in the build). Unions are C# 15, so use a recent editor version: an old one
may underline `Yield` although the build is fine. The editor settings were checked to generate and build; the attach flows themselves
depend on your editor version, so if one does not attach, use **Attach to Process** manually and choose the CoreCLR debugger.

An exception in your script ends the task it was raised in and shows on screen and in the log: see
[Script errors](../guides/script-errors.md).

## Hot reload

The engine loads script DLLs from memory, so a build never meets a locked file, and it watches the DLLs of what is running: build again
while a stage plays and the stage restarts with the new code. **F5** (or **Backspace**) in the stage restarts it by hand. A reload is a
restart, not a patch of the running script: the stage begins again from frame 0.

## API versions

The packages carry the version of the scripting API (`extras/dotnet/Danmakufu.Version.props`), not the engine's: the minor version grows when
the API gains something, the major version when it loses or changes something. The engine refuses a script, or a player, built against
an API it does not have (a newer minor version, or another major one) with a message on screen, instead of letting it fail half-way
through a stage. A script built against an older minor version runs.

## Next

Read [Tasks and frames](../concepts/tasks-and-frames.md) for how a script runs, then [Fire bullets](../guides/fire-bullets.md). A whole game written in C# is in
the repository: `extras/dotnet/examples/ExRumia/` (a boss stage and a package with title, replay and end screens) and
`extras/dotnet/examples/DefaultPlayer/` (the default player). Coming from the old language? See [Porting from Danmakufu](../porting-from-dnh.md).
