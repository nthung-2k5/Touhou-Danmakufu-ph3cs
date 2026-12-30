---
id: DOC-067
title: "Pack game files into a .dat archive"
type: how-to
track: none
audience: gameplay-programmer
build_scope: tooling
version: "develop (engine 1.4.0.1, scripting API 1.0.0)"
prerequisites: [standalone-game.md]
related: [standalone-game.md, ../contributing/file-formats.md]
---

<!-- page: DOC-067 -->
# Pack game files into a .dat archive

> **Tooling only.** The File Archiver is a separate program for you as the author. Do not ship it with the game; the game only reads what it makes.

**Goal:** the pictures, sounds and other files of a game in one file.

**You need** a [game folder that works](standalone-game.md).

## Choose the files

These can be packed: pictures, sounds, fonts, models, shaders, shot and item sheets, animation files, bullet programs.

These must stay loose:

> **Scripts are not read from archives.** Leave `.dll`, `.lua` and `.luau` files, the modules a script `require`s, and `th_dnh.def` as they are. The same goes for
> files that a script opens itself, with `fs`, `io` or `System.IO`.

## Create the archive

1. Start `FileArchiver.exe`, which is beside the engine.
2. Press **Open Folder** and choose the **game folder itself**, not a folder inside it. The paths in the archive start there.
3. Untick everything, then tick the files you want to pack. A folder's box ticks all that is in it.
4. Press **Start Archive** and save as `game.dat` in the game folder.

<!-- TODO(visual): screenshot of the File Archiver with a game folder open and a few files ticked. -->

After you change a file, press **Rescan** and tick again. An archive cannot be changed; make it anew.

> **The archive must be inside the game folder.** Paths start at the archive's own folder. `script/MyGame/a.png` in `game.dat` is the file you know by that name.
> In an archive under `script/MyGame/`, the same file must be called `a.png`.

## Name it in th_dnh.def

```toml
[package]
scriptPath = "script/MyGame/MyGame.dll"
archives = ["game.dat"]
```

Then move the packed files out of the game folder, and start the game. If something is missing, the log names the file. A missing or damaged archive is logged
too, and the game starts without it.

Scripts need no change. They use the same paths as before.

## Ship a fix beside it or in a second archive

You need not pack everything again:

- **Put the new file at its normal place.** A loose file wins over a packed one.
- **Or make a second archive** with only the changed files, and name it last. A later archive wins over an earlier one.

```toml
[package]
scriptPath = "script/MyGame/MyGame.dll"
archives = ["game.dat", "patch1.dat"]
```

This also means that players can replace your pictures with their own.

## What packing does and does not protect

> **Packing is not secrecy.** The files are encrypted, but the key is part of the engine, and the engine's source is public. Whoever wants the pictures gets
> them.

What it does: the files are not lying about, they are smaller unless they were compressed already, and a file that was damaged or changed is noticed and refused.

How the format is built: [File formats the engine writes](../contributing/file-formats.md).
