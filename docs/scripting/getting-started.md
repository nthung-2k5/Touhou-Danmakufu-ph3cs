# Getting started with Luau

This page is for Luau scripts. A C# script starts from the `dotnet new` template instead: see
[Your own script: the project template](dotnet.md#your-own-script-the-project-template).

Luau scripts are source files in the game folder: no SDK to install, nothing to build. You need the engine's folder (the one that
holds `th_dnh_ph3sx.exe`) and a text editor; VS Code with the *Luau Language Server* extension gives you completion and type checking
(see [Editor support](luau.md#editor-support-completion-and-type-checking)).

## Your first script

1. Make a folder for it under `script/`, for example `script/MyScript/`.
2. Copy `template/MyAttack.lua` (a boss attack) or `template/MyStage.lua` (a stage) from the game folder into it.
3. Start the engine, pick a script category from the title menu, find your script by its `--@title`, choose Play, then a player.

```lua
--@kind single
--@title MyAttack
--@text A ring of shots every 40 frames
```

The engine reads these header lines to list the script and never runs a script to do so. The rest of the file is the script: see
[Scripting in Luau](luau.md) for the file contract, tasks and modules, and [Samples](#samples) for working examples.

Put the assets a script loads (images, sounds, models) next to it and load them with `script.directory() .. "name.png"`. A path
that starts with `./` in a header (`--@image ./preview.png`) is relative to the script's folder, anything else to the game folder.

## Samples

| where | what |
| --- | --- |
| `script/sample/` | SampleA01-A03 (basic shots), B01-B04 (pattern shots, transforms, lasers), E01-E02 (render-to-texture effects), RB01-RB03 (drawing, rotating and listing rectangles of an image), RC01-RC03 (particle lists, a custom GLSL shader, 3D), PS01-PS03 (pixel shaders: monotone, a mask image, a wavering distortion), VS01-VS03 (vertex shaders, 2D and 3D) |
| `script/ExRumia/` | a boss fight, a stage and a whole package (title, two stages, pause, replay save and select, end screen) |
| `script/player/default_player/` | the default player, a full player script |
| `script/hello/HelloSprite.lua` | the smallest script that draws something |

## Edit and see

The engine watches the script, the modules it `require`s and the bundled library: about a second after one of them is saved the
running stage restarts on the new code. **F5** (or **Backspace**) restarts the stage by hand, **R** goes back to the select screen. A
reload is a restart, not a patch of the running script: the stage begins again from frame 0.

`print(...)` and `warn(...)` go to the engine's log (the console it was started from). A task that errors is logged with a traceback
and ends; the other tasks go on. A script that loops without ever yielding is stopped with an error ([limits](luau.md#limits)).

## A game folder that starts by itself

The select screen is for trying scripts out. A finished game skips it: put a `th_dnh.def` next to the executable that names the
package script to run.

```toml
[package]
scriptPath = "script/MyGame/MyGame.lua"   # relative to the executable; a script with --@kind package

[window]
title = "My Game"
scaling = "bilinear"      # how the frame is scaled to the window: nearest, bilinear, bicubic, integer, sharp-bilinear, lanczos, pixel-art

[input]
mouseControl = "off"     # the mouse steers the player in a stage: off, on or auto-slow (the player's own choice in config.exe wins)

[scripting]
fileAccess = "sandbox"   # what the scripts may do on disk: sandbox, game or full
```

With a `package.scriptPath` the executor starts that package at once, has no title menu and no script-select screen, and ends when the
package script closes.

## Handing a script to someone else

Give them the folder from `script/` (the `.lua` files and the assets). The engine and the library in `script/stdlib` have no stable
version number yet: a script is only known to work with the build it was written against.
