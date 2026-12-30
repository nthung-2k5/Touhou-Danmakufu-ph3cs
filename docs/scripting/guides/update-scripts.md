---
id: DOC-090
title: "Update scripts written before 2026-12-30"
type: how-to
track: both
audience: scripter
build_scope: runtime
version: "develop (engine 1.4.0.1, scripting API 1.0.0)"
prerequisites: []
related: [../csharp/project-setup.md, ../luau/modules.md]
---

<!-- page: DOC-090 -->
# Update scripts written before 2026-12-30

On that day the scripting API got new names. What the functions do, and what they are called, did not change.

| | Before | Now |
| --- | --- | --- |
| C# | `using Danmakufu.Host;` | `using Danmakufu;` |
| Luau | `require("@std/shot")` | `require("@std/bullets/shot")` |
| The engine's program | `th_dnh_ph3sx` | `th_dnh_ph3cs` |

A script that still has the old names does not start:

- **C#**: the script is missing from the list. The log says that it was built when the namespace was `Danmakufu.Host`.
- **Luau**: `module '@std/shot' not found`.

## Change the names

1. Copy the folder of your game, so that you can go back.
2. See what would change. This needs Python 3 and the engine's source.

    ```powershell
    python tools/migrate_api.py path/to/your/game
    ```

3. Change it.

    ```powershell
    python tools/migrate_api.py path/to/your/game --write
    ```

4. Do what it lists under "To do by hand". `ScriptLoadContext`, `ScriptCatalog`, `ScriptEntry` and `HostEntry` are still in `Danmakufu.Host`: a file that uses one needs
   `using Danmakufu.Host;` as well.

## Build a C# script again

> **The API version is still 1.0.0.** NuGet keeps a version it has seen, so it would go on using the old packages.

1. Find NuGet's cache with `dotnet nuget locals global-packages --list`.
2. Delete the folders `danmakufu.host` and `danmakufu.sdk` in it.
3. Stop the build servers, which keep the old analyzers loaded: `dotnet build-server shutdown`.
4. Build the script against the new engine's `packages/` folder: [Set up a C# project](../csharp/project-setup.md).

The project file stays as it is: the packages are still called `Danmakufu.Sdk` and `Danmakufu.Host`.

To debug from VS Code, change `processName` in `.vscode/launch.json` to `th_dnh_ph3cs.exe`. Saves, `config.dat` and `th_dnh.def` keep their names.

## Where the Luau modules went

| Group | Modules |
| --- | --- |
| `core` | `class`, `color`, `enums`, `flow`, `rect`, `scene`, `signal`, `types` |
| `game` | `bossscene`, `collider`, `enemy`, `events`, `item`, `player`, `playerparts`, `spellarea`, `stage`, `stages`, `stgobject`, `stgsprite` |
| `bullets` | `ds`, `motion`, `patternshot`, `program`, `shape`, `shot`, `style` |
| `draw` | `camera`, `ease`, `effects`, `icemountain`, `layers`, `material`, `objects`, `rendertexture`, `shader`, `texture`, `tween` |
| `ui` | `hud`, `pause`, `replayscenes`, `textmenu`, `transition` |
| `engine` | `actions`, `assetload`, `commondata`, `input`, `path`, `replayfiles`, `script`, `sound`, `system` |
| `math` | `deg`, `geometry`, `mathx`, `matrix`, `rng` |

The [Luau API reference](../luau/api/README.md) lists them the same way.
