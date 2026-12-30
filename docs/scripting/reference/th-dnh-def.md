---
id: DOC-026
title: "The game folder and th_dnh.def"
type: reference
track: none
audience: gameplay-programmer
build_scope: runtime
version: "develop (engine 1.4.0.1, scripting API 1.0.0)"
prerequisites: []
related: [../shipping/standalone-game.md, configuration-tool.md, ../concepts/script-trust.md]
---

<!-- page: DOC-026 -->
# The game folder and th_dnh.def

## Folder layout

```text
game folder/
├── th_dnh_ph3cs.exe      the engine
├── config.exe            the configuration tool
├── th_dnh.def            what the game is; optional
├── config.dat            the player's settings, written by the tool
├── script/               the scripts, each game in a folder of its own
│   └── stdlib/           the Luau library
├── data/<game>/          common data files
└── replay/               replays
```

`th_dnh.def` is a TOML file beside the executable. **Every key is optional**, and so is the file.

```toml
[package]
scriptPath = "script/MyGame/MyGame.dll"
archives = ["game.dat"]

[window]
title = "My Game"
scaling = "bilinear"

[input]
mouseControl = "off"

[scripting]
fileAccess = "sandbox"
```

## [package]

| Key | Type | Default | What it does |
| --- | --- | --- | --- |
| `scriptPath` | string | none | the package script to start, relative to the executable: a C# `.dll`, or a Luau file with `--@kind package`. The engine then has no title menu and no script list, and ends when the package ends |
| `typeName` | string | the first script class | for a DLL with several scripts: the full name (`Namespace.Class`) of the one to start |
| `archives` | list of strings | none | the `.dat` archives to load, relative to the executable; see [Pack files into archives](../shipping/archives.md) |

## [window]

| Key | Type | Default | Range | What it does |
| --- | --- | --- | --- | --- |
| `title` | string | the engine's | | the text of the title bar |
| `width` | integer | 640 | 150 to 3840 | the width of the picture the game draws |
| `height` | integer | 480 | 150 to 2160 | its height |
| `sizeList` | list of strings | the size times 1, 1.25, 1.5 and 2 | `"640x480"` | the window sizes the configuration tool offers |
| `scaling` | string | `"bilinear"` | `nearest`, `bilinear`, `bicubic`, `integer`, `sharp-bilinear`, `lanczos`, `pixel-art` | how the picture is scaled to the window |
| `fps` | integer | 60 | 1 or more | frames per second |
| `skipRate` | integer | 20 | 1 to 50 | how many times faster the game runs while fast-forward is held |
| `showFps` | boolean | `true` | | the frame-rate counter |
| `unfocusedProcessing` | boolean | `false` | | go on running while another window has the focus |

## [input]

| Key | Type | Default | Values | What it does |
| --- | --- | --- | --- | --- |
| `mouseControl` | string | `"off"` | `off`, `on`, `auto-slow` | whether the mouse steers the player in a stage |

`scaling` and `mouseControl` are the game's defaults. The player's own choice in the [configuration tool](configuration-tool.md) comes first.

## [scripting]

**These limits apply to Luau only.** A C# script is ordinary .NET code and has none; see
[What a script is allowed to do](../concepts/script-trust.md).

| Key | Type | Default | What it does |
| --- | --- | --- | --- |
| `fileAccess` | string | `"sandbox"` | `sandbox`, `game` or `full`: what scripts may read and write |
| `memoryLimitMB` | integer | 512 | what all scripts may allocate together; 0 is no limit |
| `instructionBudget` | integer | 20000000 | function calls and loop turns of one task in one frame; 0 is no limit |

## Out-of-range and unknown values

| What is wrong | What happens |
| --- | --- |
| `width`, `height`, `fps` or `skipRate` out of range | the nearest allowed value is used |
| a negative or too large `memoryLimitMB` or `instructionBudget` | logged; the default is used |
| an unknown name for `scaling` or `mouseControl` | logged; the default is used |
| an unknown name for `fileAccess` | logged; `sandbox` is used |
| `archives` is not a list, or holds something else than strings | logged; that part is left out |
| an entry of `sizeList` that is not `<width>x<height>` | left out |
| the file is not valid TOML | logged; the whole file is ignored |
| an unknown key | ignored |
