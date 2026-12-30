---
id: DOC-066
title: "Turn a package into a standalone game"
type: how-to
track: none
audience: gameplay-programmer
build_scope: runtime
version: "develop (engine 1.4.0.1, scripting API 1.0.0)"
prerequisites: [../reference/th-dnh-def.md, ../guides/play-stages.md]
related: [../reference/th-dnh-def.md, ../reference/configuration-tool.md, archives.md]
---

<!-- page: DOC-066 -->
# Turn a package into a standalone game

**Goal:** a folder you can give to players. They start the program, and your game appears, with no script list.

**You need** a [package script](../guides/play-stages.md) that runs from the script list, and to know [`th_dnh.def`](../reference/th-dnh-def.md).

## Lay out the game folder

Start from the engine's folder: the `bin` folder of a **Release** build. Copy it, and put your game under `script/`:

```text
MyGame/
├── th_dnh_ph3cs.exe            the engine; you may rename it
├── config.exe                  the settings tool, for the player
├── th_dnh.def                  you write this
├── game.dat                    packed files; optional
├── readme.txt, THIRD-PARTY-NOTICES.txt
├── nethost.dll                 ┐ only for a C# game
├── managed/                    ┘
├── resource/                   pictures and shaders of the engine itself
└── script/
    ├── default_system/         shot pictures, fonts and sounds the libraries use
    ├── player/                 the player characters you offer
    ├── stdlib/                 the Luau library; only for a Luau game
    └── MyGame/                 your scripts and their files
```

On Linux and macOS, the programs have no `.exe`, and there is no `nethost.dll`.

The files of `default_system` and the default player are not yours. Check that you may pass them on, and name their authors.

## Name the package in th_dnh.def

A C# game:

```toml
[package]
scriptPath = "script/MyGame/MyGame.dll"
```

A Luau game:

```toml
[package]
scriptPath = "script/MyGame/Main.lua"
```

- The path starts at the program's folder.
- If the DLL holds several packages, add `typeName = "MyGame.Main"`.
- The script must be a package. Anything else ends the program at once; the reason is in `th_dnh_ph3cs.log`.

The engine then starts your package directly, and ends when the package ends.

> **Two keys for development stay active:** R ends the game at once, and Backspace or F5 starts the package again from the beginning, without asking. There is
> no setting for that. So do not use these keys for anything of your own, and tell your players.

## Set the title, size and scaling

```toml
[window]
title = "My Game"
width = 640
height = 480
sizeList = ["640x480", "960x720", "1280x960"]
scaling = "sharp-bilinear"
showFps = false
```

`width` and `height` are the size of the picture you draw, not of the window. The player chooses the window with the settings tool, from `sizeList`. The
player's own choice of scaling goes before yours.

## Leave out development files

Delete:

- `types/`, `template/` and `.vscode/`: editor support
- `script/sample/`, `script/hello/`, `script/hello_cs/`, `script/ExRumia/`: examples
- sources and debug files: `.cs`, `.csproj`, `.pdb`, `.deps.json` of your script, `obj/`
- what your own play left: `config.dat`, `data/`, `replay/`, `th_dnh_ph3cs.log`
- `FileArchiver.exe`

If you delete a folder of `player/`, check that no script of yours names it.

To keep pictures and sounds out of sight, [pack them into an archive](archives.md).

## What players must install

| Your game | On Windows, players need |
| --- | --- |
| Luau | nothing more; for an engine built with MSVC, the Visual C++ runtime |
| C# | the **.NET 11 runtime** for x64, installed on the machine, besides that |

> **A C# game does not run without the .NET 11 runtime.** It cannot be put into the game's folder. Say so in your readme, with a link to
> <https://dotnet.microsoft.com/download/dotnet/11.0>. Players need the runtime, not the SDK.

Everyone needs a graphics card with OpenGL 4.6.

> **Ship the engine you tested with.** A script is only known to work with the engine build it was written for. A replay also belongs to the scripts it was
> recorded with. When you update the engine of a finished game, test the whole game again.

## Test the folder on a clean machine

Your own machine has things that players do not. So try the folder elsewhere, or in a virtual machine:

1. Copy the folder to a machine that has no .NET SDK and no copy of the engine. Use a path with a space in it.
2. For a C# game, start it once without the runtime, to see what players will see. Then install the runtime.
3. Start the game. The title of the window must be yours, and your package must appear.
4. Play to a stage, save something, and record a replay. Start again, and load both.
5. Look into `th_dnh_ph3cs.log` for `ERROR` and for files that were not found. Upper and lower case in file names matters on Linux.
6. Change a setting in `config.exe`, and check that the game follows it.
