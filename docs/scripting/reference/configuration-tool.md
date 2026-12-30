---
id: DOC-027
title: "The configuration tool and default controls"
type: reference
track: none
audience: gameplay-programmer
build_scope: tooling
version: "develop (engine 1.4.0.1, scripting API 1.0.0)"
prerequisites: []
related: [th-dnh-def.md]
---

<!-- page: DOC-027 -->
# The configuration tool and default controls

> **Tooling only.** This page describes `config`, a separate program next to the engine. The engine only reads the file it writes.

**Save and Exit** writes `config.dat`, **Exit without Saving** leaves it as it was, and **Start Game** starts the engine named in the Option tab.

<!-- TODO(visual): screenshots of the Display, Input and Option tabs of config.exe. -->

## Display tab

| Label | What it does |
| --- | --- |
| Window Size | the sizes of [`window.sizeList`](th-dnh-def.md#window) |
| Scaling | Bilinear, Bicubic, Sharp bilinear, Lanczos, Pixel art, Nearest, Integer |
| Fullscreen, Windowed | the screen mode |
| Use Borderless Windowed in Fullscreen Mode | a window over the whole screen instead of exclusive fullscreen |
| Enable VSync in Exclusive Fullscreen | |
| Anti-Aliasing | the samples per pixel the graphics card offers |
| Color Mode | 32-bit (Recommended), 16-bit |
| Frameskip | None (Recommended), 1/2, 1/3, Automatic |

| Scaling | Result |
| --- | --- |
| Bilinear | smooth at any size |
| Bicubic | smooth, sharper than bilinear |
| Sharp bilinear | hard pixels at the whole multiple below the size, then linear; the same as bilinear below 2x |
| Lanczos | the sharpest smooth filter; can ring around hard edges |
| Pixel art | flat pixels with clean edges at any size |
| Nearest | hard pixels; uneven at sizes that are not a whole multiple |
| Integer | hard pixels at the largest whole multiple that fits, black bars around it |

## Input tab

| Part | What it does |
| --- | --- |
| Key Config | a table of actions with a keyboard and a gamepad button each. Click one, then press the new key |
| Input Devices | the devices that were found, with their ids |

## Option tab

| Label | What it does |
| --- | --- |
| the executable path, Browse | what Start Game starts |
| Show LogWindow on startup | opens the log window with the engine |
| Save LogWindow logs to file | writes `th_dnh_ph3sx.log` beside the executable |
| Hide mouse cursor | see below |
| Mouse control | Off; On: the player walks to the cursor, the left button bombs, the right button turns it off and on; On, creep near the cursor: the player is also slow near the cursor |

The **Hide mouse cursor** box is bound to the setting `showCursor` without being turned around: ticking it *shows* the cursor. This is a mistake
in the tool, not in the engine.

## Default keyboard and gamepad controls

| Action | Keyboard | Gamepad |
| --- | --- | --- |
| Left, Right, Up, Down | arrow keys | D-pad |
| Shot, OK | Z | South (A on an Xbox pad) |
| Bomb, Cancel | X | East (B) |
| Slow movement (focus) | Left Shift | West (X) |
| User 1 | C | North (Y) |
| User 2 | V | Left shoulder |
| Pause | Esc | Right shoulder |
| Fast-forward | Left Ctrl | |

## Development keys in a stage

They work in stages started from the script list, not in a finished game.

| Key | What it does |
| --- | --- |
| R | back to the script list |
| F5, Backspace | start the stage again |

The stage also starts again by itself when a script file it uses changes. That is checked once a second.

## What config.dat stores

| Record | Set in |
| --- | --- |
| `screenMode`, `windowSizeIndex`, `scalingMode`, `borderlessFullscreen`, `useVSync`, `multiSamples`, `colorMode`, `fpsType` | the Display tab |
| `keyMap`, `gamepadIndex`, `gamepadResponse` | the Input tab |
| `executableLaunchPath`, `showLogWindow`, `writeLogToFile`, `showCursor`, `mouseControl` | the Option tab |

**In the engine the player's saved choice overrides the game's default**: `th_dnh.def` is read first, then `config.dat`. It is a binary file for this
engine only; deleting it brings the defaults back.
