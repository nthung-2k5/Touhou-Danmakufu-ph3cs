---
id: DOC-084
title: "Developer tools"
type: reference
track: none
audience: engine-contributor
build_scope: tooling
version: "develop (engine 1.4.0.1, scripting API 1.0.0)"
prerequisites: []
related: [add-engine-function.md, ../guides/3d-backgrounds.md]
---

<!-- page: DOC-084 -->
# Developer tools

> **Tooling only.** These programs help with work on the repository. None of them is part of the engine or of a shipped game.

Run them from the repository's root.

## gen_bindings.py

Writes everything that comes from the engine's function declarations and the Luau stubs. Needs Python 3 and nothing else.

```powershell
python -I tools/gen_bindings.py
```

| Option | What it does |
| --- | --- |
| none | writes the files that changed, and deletes pages of modules that are gone |
| `--check` | writes nothing; exit code 1 if a file is out of date, an export has no declaration, the library calls a function that does not exist, or a library function has no `---` comment |

| It reads | It writes |
| --- | --- |
| `src/danmakufu/interop/*.hpp` | `LuauBindings.g.cpp`, `DotNetBindings.g.cpp`, `extras/dotnet/src/Danmakufu.Host/Host/Native.g.cs`, `data/game/types/native.d.luau` |
| `data/game/script/stdlib/bullets/ds.lua` | `data/game/types/std/bullets/ds.luau` |
| `data/game/types/std/**/*.luau`, `data/game/types/engine.d.luau` | `docs/scripting/luau/api/*.md` |

The test `interop_bindings` runs it with `--check`.

## convert_sheet.py

Writes TOML sheets from the shot and item sheets of ph3. Needs Python 3.11 or later and nothing else.

```powershell
python tools/convert_sheet.py path/to/a/game
```

See [Convert a ph3 sheet](../reference/shot-item-sheets.md#convert-a-ph3-sheet). The test `convert_sheet` covers it.

## migrate_api.py

Changes scripts from before 2026-12-30 to the API's new names. Needs Python 3 and nothing else.

```powershell
python tools/migrate_api.py path/to/a/game
```

It lists the changes; `--write` makes them. See [Update scripts](../guides/update-scripts.md). The test `migrate_api` covers it.

## LuauTypesCheck

Checks Luau scripts against the type files, as the editor does. It is built with the tests.

```powershell
build/mingw-debug/tests/LuauTypesCheck.exe --defs data/game/types/native.d.luau --defs data/game/types/engine.d.luau --std data/game/types/std --game data/game/script data/game/script/hello/HelloSprite.lua
```

| Option | Value |
| --- | --- |
| `--defs` | a file with global definitions; may be given several times |
| `--std` | the folder that `@std/` stands for |
| `--game` | the folder that plain `require` paths start from |
| `--solver` | `new` (default) or `old` |
| the rest | scripts to check |

It prints `file:line:column: message` for each problem, and ends with exit code 1 if there was one. Scripts without `--!strict` are checked loosely. The test
`luau_types` runs it over the bundled scripts.

## Danmakufu.ApiReference

Writes the C# reference in `docs/scripting/csharp/api` from the comments of `Danmakufu.Host`.

```powershell
dotnet run --project extras/dotnet/src/Danmakufu.ApiReference
```

`-- --check` only compares, and ends with exit code 1 if the pages are out of date. `Danmakufu.Host.Tests` does the same.

## collision_bench.ps1

Runs fixed scenes with up to 9800 bullets, 100 curved lasers or 256 erasing shots, and prints how long collision took.

```powershell
pwsh tools/collision_bench.ps1
```

> **Use a Release build.** The numbers of a Debug build say nothing about the game.

| Parameter | Default | |
| --- | --- | --- |
| `-Game` | `build/mingw-release/bin` | the game folder to test |
| `-Exe` | `th_dnh_ph3cs.exe` | the program in it |
| `-Frames` | 660 | how long each scene runs |
| `-OutDir` | a folder in the temporary files | where the full numbers go |

It needs a window, and copies a script into the game folder for the time it runs.

## Model converters

Both turn a Metasequoia model (`.mqo`, text format 1.0) into `.obj` and `.mtl`, which the engine can load.

| | `tools/mqo2obj.py` | `tools/MqoToObj` |
| --- | --- | --- |
| Run | `python tools/mqo2obj.py model.mqo [folder]` | `dotnet run --project tools/MqoToObj -- <file or folder> [output]` |
| Whole folders | no | yes |
| `.bmp` textures | become `.png`; needs Pillow | not converted |
| Object scale, rotation, translation | ignored | applied |

Neither handles mirroring, lathes or patches. Using the result: [Convert an old .mqo model](../guides/3d-backgrounds.md#convert-an-old-mqo-model).
