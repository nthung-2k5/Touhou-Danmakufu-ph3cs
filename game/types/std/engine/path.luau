--!strict
-- Paths as strings: joining, taking apart, tidying, and finding what is in a folder (GetFileDirectory, GetFileName,
-- GetFileNameWithoutExtension, GetFileExtension, GetFilePathList, GetDirectoryList, IsFileExists, IsDirectoryExists ...).
--
--     local Path = require("@std/engine/path")
--     Path.join("script/MyGame", "img", "boss.png")   --> "script/MyGame/img/boss.png"
--     Path.directory("script/a/b.txt")                --> "script/a/"
--     Path.stem("script/a/b.txt")                     --> "b"
--     Path.normalize("script/a/../b/./c.png")         --> "script/b/c.png"
--
-- Only text is handled, except by isFile, isDirectory, listFiles and listDirectories, which go through `fs` and follow its file access
-- rules. Both "/" and "\" separate; what is made uses "/". The game folder itself is "" (as script.directory() says).
local Path = {}

--- "/x", "\x" and "C:/x" are absolute; "C:x" is not.
function Path.isAbsolute(path: string): boolean return false end
--- Joins the parts with "/". An absolute part starts over; empty parts are left out. Nothing else is tidied (see normalize).
function Path.join(...: string): string return "" end
--- GetFileDirectory: everything up to and including the last separator ("" if there is none).
function Path.directory(path: string): string return "" end
--- GetFileName: what follows the last separator ("" for a path that ends in one).
function Path.name(path: string): string return "" end
--- GetFileNameWithoutExtension
function Path.stem(path: string): string return "" end
--- GetFileExtension: with its dot (".png"); "" if there is none (".hidden" has none).
function Path.extension(path: string): string return "" end
--- The path with its extension replaced (with or without the dot); nil or "" takes the extension off.
function Path.withExtension(path: string, extension: string?): string return "" end
--- Tidies a path: "\" becomes "/", repeated separators and "." names go, ".." cancels the name before it (it stays in a relative path with nothing to cancel, and is dropped at a root). A trailing "/" is kept. The game folder comes out as "".
function Path.normalize(path: string): string return "" end
--- The way from folder `base` to `path` ("../img/a.png"); "" if they are the same place; nil if there is none (one is absolute and the other not, or they are on different drives).
function Path.relative(path: string, base: string): string? return nil end
--- A path given relative to the running script's folder, as a path relative to the game folder (GetCurrentScriptDirectory + path).
function Path.fromScript(path: string): string return "" end
--- IsFileExists (false for what `fs` does not let the script see).
function Path.isFile(path: string): boolean return false end
--- IsDirectoryExists
function Path.isDirectory(path: string): boolean return false end
--- GetFilePathList: the files in a folder (not the folders), as paths that start with `directory`, in name order. nil and a reason if it cannot be listed.
function Path.listFiles(directory: string): ({ string }?, string?) return nil, nil end
--- GetDirectoryList: the same for the folders in it.
function Path.listDirectories(directory: string): ({ string }?, string?) return nil, nil end

return Path
