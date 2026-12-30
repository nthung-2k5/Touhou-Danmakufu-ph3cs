---
id: DOC-030
title: "Luau script files: header, kinds and contract"
type: reference
track: none
audience: gameplay-programmer
build_scope: runtime
version: "develop (engine 1.4.0.1, scripting API 1.0.0)"
prerequisites: []
related: [getting-started.md, ../concepts/scenes-and-packages.md]
---

<!-- page: DOC-030 -->
# Luau script files: header, kinds and contract

What the engine reads from a `.lua` or `.luau` file under `script/`.

```lua
--@kind stage
--@title My first stage
--@text Shown under the title in the script list

local Stage = require("@std/game/stage")

return {
  mainLoop = function()
    task.wait(60)
    Stage.closeStage()
  end,
}
```

## Header keys

Lines of the form `--@key value` in the comments at the top of the file. **Building the script list never runs a script: only the header
is read.**

| Key | Value | At first |
| --- | --- | --- |
| `kind` | `single`, `plural`, `stage`, `package` or `player` | none: the file is a [library](#libraries) |
| `title` | the name in the script list; a script without one is not listed | |
| `text` | the text under it | |
| `image` | a picture for the script list | |
| `id` | a name for the script that does not change with its title | the file's name |
| `replayName` | the short name replays keep | |
| `background` | contains `icemountain`: the stage gets the built-in background | none |
| `system` | read and kept, not used yet | |
| `customHud` | `true`: the stage draws its own HUD | `false` |
| `players` | the ids of the players to choose from, separated by commas | every player that is not hidden |
| `hidden` | `true`: not shown in the script list; it can still be started | `false` |
| `stage` | `false`: not run as a stage. A package needs it | `true` |

## Script kinds

| `--@kind` | What it is | What runs around it when started from the list |
| --- | --- | --- |
| `single` | one boss step | a stage and a boss scene with this one step |
| `plural` | one boss fight | a stage |
| `stage` | a timeline of waves and boss fights | the player, HUD, pause menu and end screen |
| `package` | a whole game | nothing; it plays stages with `Stages.start` |
| `player` | a player character | not started from the list, but offered for a stage |

## What the file returns

| Kind | Returns | Called |
| --- | --- | --- |
| `single` | a class with `new()`, made with [`BossStep.define`](../guides/boss-fights.md) | `initialize(self)` once `self.boss` exists, then `mainLoop(self)` as a task |
| `plural`, `stage`, `package` | a table | `initialize(self)` at once when loaded (optional); `mainLoop(self)` as the first task |
| `package` | also `hud`, a [HUD](../guides/hud.md) | |
| `player` | a table with `new()` | on the new object: `create()`, then `run()` |

- A script ends when its main loop and every task it started have ended, or at `script.close()`.
- A stage also ends at `Stage.closeStage()`, or when the player is out of lives. It stays up for 300 more frames.
- `hud` in the table of a stage is an error: the stage does not start.

## Libraries

A file without `--@kind` is a library. It can be [`require`d](modules.md) but not started, and the script list does not show it.

## How paths in headers resolve

| Key | Resolved against |
| --- | --- |
| `image` | a path that starts with `./` is in the script's folder; any other is in the game folder |
| `background` | not a path that is opened: a value that contains `icemountain` turns on the built-in background, any other value (or none) leaves the background to the script |
| `players` | not paths: ids (`id`) of player scripts, separated by commas. In the player-select screen only players written in Luau are offered to a Luau stage |

`id` is the file's name without its extension when it is left out. Unknown keys are ignored. The header ends at the first line that is neither
blank nor a comment.
