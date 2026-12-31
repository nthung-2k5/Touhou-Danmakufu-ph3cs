# Luau script template

Four starter scripts for the engine, the Luau counterpart of the C# `danmakufu-script` template:

| file | what it is |
| --- | --- |
| `MyAttack.lua` | a boss attack (`--@kind single`): the boss flies to the top and fires a ring of shots every 40 frames |
| `MySpell.lua` | a spell card (`--@kind single`): a timer, a bonus and a magic circle. Copy `MagicCircle.lua` with it |
| `MagicCircle.lua` | the magic circle `MySpell.lua` draws under the boss; a library, yours to change or to leave out |
| `MyStage.lua` | a stage (`--@kind stage`): a falling line of shots every half second, then it ends itself |
| `MyPackage.lua` | a package (`--@kind package`): a title, one stage and an end screen. Copy `MyStage.lua` with it |

To use one: make a folder for your script under the game's `script/` folder, copy the file in, and rename the file and its
`--@title` as you like.

```
script/MyScript/MyAttack.lua
```

The script list finds it by its header (no build step), and editing the file while the game runs restarts the stage. The first
lines of a script are the header: `--@kind`, `--@title`, `--@text`, and optionally `--@image`, `--@background`, `--@players`.

To try a script, start the engine with its file: `th_dnh_ph3cs script/MyScript/MyPackage.lua`, or drop the file on the executable. A
package runs at once; any other script opens the script list with its Play menu. In VS Code, `Ctrl+Shift+B` (the task **run script** of
`.vscode/tasks.json`) does this with the script you are editing.

For completion and type checking, open the game folder in VS Code with the *Luau Language Server* extension: the folder ships
`types/` and `.vscode/` for it. See `docs/scripting/README.md` for the guides and `docs/scripting/luau/api/README.md` for the whole API, and `script/sample/` for more
examples (ring and fan attacks, pattern shots, render-to-texture effects).
