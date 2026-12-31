---
id: DOC-036
title: "Set up an editor for Luau"
type: how-to
track: none
audience: gameplay-programmer
build_scope: tooling
version: "main (engine 1.4.0.1, scripting API 1.0.0)"
prerequisites: []
related: [getting-started.md, modules.md]
---

<!-- page: DOC-036 -->
# Set up an editor for Luau

> **Tooling only.** The `types/` folder and the editor settings only help while you write. The game does not read them, and you need not ship them.

**Goal:** completion, tooltips and type errors for the engine and the standard library while you write a script.

**You need** VS Code, or another editor that can run [luau-lsp](https://github.com/JohnnyMorganz/luau-lsp).

## Install luau-lsp

1. In VS Code, open the extensions view and install **Luau Language Server** (`JohnnyMorganz.luau-lsp`).
2. **Disable other Lua extensions for this folder**, such as sumneko's *Lua*: open the extension's page and choose **Disable (Workspace)**. Two servers
   on one file report errors that contradict each other.

## Open the right folder

Open the **game folder**: the one that holds the engine's executable, `script/` and `types/`. In the source repository that is `luau/`.

Do not open a folder above it. The settings are in `.vscode/settings.json` of the game folder, and VS Code reads only those of the folder you opened.

| Setting | Why it is there |
| --- | --- |
| `luau-lsp.platform.type`: `standard` | the default is Roblox, whose `task` and other globals clash with the engine's |
| `luau-lsp.types.definitionFiles` | loads `types/engine.d.luau` (`task`, `script`, `fs`, `io` ...) and `types/native.d.luau` |
| `luau-lsp.require.mode`: `relativeToFile` | makes `require("./name")` mean what it means in the engine |
| `files.associations`: `*.lua` as `luau` | treats `.lua` files as Luau |

Then open a script and type `require("@std/`. The list of modules appears.

<!-- TODO(visual): screenshot of completion for a @std module. -->

## Run the script you are editing

Press `Ctrl+Shift+B`. The task **run script** (`.vscode/tasks.json`) starts the engine with the open file: a package runs at once, any other
script opens the script list with its Play menu. Open the script itself, not a module it requires.

## Turn on strict checking

Write this as the first line of a script:

```lua
--!strict
```

The editor now reports wrong argument types, misspelled members and values that may be nil. `types/examples/` has a small script that checks cleanly.

Many calls can return nil, for example at the shot cap. In strict mode you have to say what happens then:

```lua
--!strict
local Enums = require("@std/core/enums")
local Item = require("@std/game/item")

local item = Item.create(Enums.ItemType.PowerSmall, 192, 100)
if item then item:moveToPlayer() end
```

## Fix wrong completions

| You see | Do this |
| --- | --- |
| Roblox names such as `Instance` or `game` | the settings were not found: open the game folder itself |
| `Unknown require: @std/...` | `script/.luaurc` is missing or was replaced. It points `@std` at `types/std` |
| "Unknown global `task`" | `types/engine.d.luau` is not loaded: check that `types/` is beside `script/` |
| Every error twice | another Lua extension is active: disable it for this folder |
| No help for members of your own class | expected: classes made with `Class.define` are typed loosely, because the editor cannot follow members added at run time |

The files in `types/std` describe the library for the editor. The engine runs `script/stdlib`. Changing a file in `types/` changes only what the editor
says.

Next: [Split Luau code into modules and classes](modules.md).
