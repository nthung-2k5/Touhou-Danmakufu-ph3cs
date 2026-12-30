# @std/engine/path

<!-- Written by tools/gen_bindings.py from the typed stubs in data/game/types/std - do not edit by hand; edit the stubs. -->

[Luau API reference](README.md)

`require("@std/engine/path")`

Paths as strings: joining, taking apart, tidying, and finding what is in a folder (GetFileDirectory, GetFileName,
GetFileNameWithoutExtension, GetFileExtension, GetFilePathList, GetDirectoryList, IsFileExists, IsDirectoryExists ...).

```lua
local Path = require("@std/engine/path")
Path.join("script/MyGame", "img", "boss.png")   --> "script/MyGame/img/boss.png"
Path.directory("script/a/b.txt")                --> "script/a/"
Path.stem("script/a/b.txt")                     --> "b"
Path.normalize("script/a/../b/./c.png")         --> "script/b/c.png"
```

Only text is handled, except by isFile, isDirectory, listFiles and listDirectories, which go through `fs` and follow its file access
rules. Both "/" and "\\" separate; what is made uses "/". The game folder itself is "" (as script.directory() says).

## Functions

- `Path.isAbsolute(path: string): boolean` - "/x", "\\x" and "C:/x" are absolute; "C:x" is not.
- `Path.join(...: string): string` - Joins the parts with "/". An absolute part starts over; empty parts are left out. Nothing else is tidied (see normalize).
- `Path.directory(path: string): string` - GetFileDirectory: everything up to and including the last separator ("" if there is none).
- `Path.name(path: string): string` - GetFileName: what follows the last separator ("" for a path that ends in one).
- `Path.stem(path: string): string` - GetFileNameWithoutExtension
- `Path.extension(path: string): string` - GetFileExtension: with its dot (".png"); "" if there is none (".hidden" has none).
- `Path.withExtension(path: string, extension: string?): string` - The path with its extension replaced (with or without the dot); nil or "" takes the extension off.
- `Path.normalize(path: string): string` - Tidies a path: "\\" becomes "/", repeated separators and "." names go, ".." cancels the name before it (it stays in a relative path with nothing to cancel, and is dropped at a root). A trailing "/" is kept. The game folder comes out as "".
- `Path.relative(path: string, base: string): string?` - The way from folder `base` to `path` ("../img/a.png"); "" if they are the same place; nil if there is none (one is absolute and the other not, or they are on different drives).
- `Path.fromScript(path: string): string` - A path given relative to the running script's folder, as a path relative to the game folder (GetCurrentScriptDirectory + path).
- `Path.isFile(path: string): boolean` - IsFileExists (false for what `fs` does not let the script see).
- `Path.isDirectory(path: string): boolean` - IsDirectoryExists
- `Path.listFiles(directory: string): ({ string }?, string?)` - GetFilePathList: the files in a folder (not the folders), as paths that start with `directory`, in name order. nil and a reason if it cannot be listed.
- `Path.listDirectories(directory: string): ({ string }?, string?)` - GetDirectoryList: the same for the folders in it.
