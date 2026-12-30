-- Paths as strings: joining, taking apart, tidying, and finding what is in a folder (GetFileDirectory, GetFileName,
-- GetFileNameWithoutExtension, GetFileExtension, GetFilePathList, GetDirectoryList, IsFileExists, IsDirectoryExists ...).
--
--   local Path = require("@std/engine/path")
--   Path.join("script/MyGame", "img", "boss.png")      --> "script/MyGame/img/boss.png"
--   Path.directory("script/a/b.txt")                    --> "script/a/"        (ends in "/", like script.directory())
--   Path.name("script/a/b.txt")                         --> "b.txt"
--   Path.stem("script/a/b.txt")                         --> "b"
--   Path.extension("script/a/b.txt")                    --> ".txt"
--   Path.normalize("script/a/../b/./c.png")             --> "script/b/c.png"
--   Path.fromScript("img/boss.png")                     --> this script's folder + "img/boss.png"
--
-- Only text is handled here: nothing is read from the disk except by isFile, isDirectory, listFiles and listDirectories, which go
-- through `fs` and so follow its file access rules. Both "/" and "\" separate; what is made uses "/". A path relative to the game
-- folder, which is what `fs`, textures and sounds take, has no leading "/"; the game folder itself is "" (as script.directory() says).
local Path = {}

local function checkPath(value, argument)
  if type(value) ~= "string" then
    error(string.format("bad argument #%d (a path is a string, not a %s)", argument, type(value)), 3)
  end
end

-- "/x", "\x", "C:/x" (a drive with no slash after it, "C:x", is relative to that drive's own current folder, so it is not absolute here)
function Path.isAbsolute(path)
  checkPath(path, 1)
  return string.find(path, "^[/\\]") ~= nil or string.find(path, "^%a:[/\\]") ~= nil
end

-- Joins the parts with "/". A part that is absolute starts over (as in Python's os.path.join); empty parts are left out. Nothing else is
-- tidied: use normalize for that.
function Path.join(...)
  local result = ""
  for i = 1, select("#", ...) do
    local part = select(i, ...)
    checkPath(part, i)
    if part ~= "" then
      if result == "" or Path.isAbsolute(part) then
        result = part
      elseif string.find(result, "[/\\]$") then
        result = result .. part
      else
        result = result .. "/" .. part
      end
    end
  end
  return result
end

-- GetFileDirectory: everything up to and including the last separator ("" if there is none).
function Path.directory(path)
  checkPath(path, 1)
  return string.match(path, "^(.*[/\\])") or ""
end

-- GetFileName: what follows the last separator ("" for a path that ends in one).
function Path.name(path)
  checkPath(path, 1)
  return string.match(path, "[^/\\]*$")
end

-- Where the extension starts in a name: the last "." that is not the first character ("archive.tar.gz" -> ".gz"; ".hidden", "." and
-- ".." have none).
local function extensionStart(name)
  if name == "." or name == ".." then return nil end
  local start = nil
  for position in string.gmatch(name, "()%.") do
    if position > 1 then start = position end
  end
  return start
end

-- GetFileNameWithoutExtension
function Path.stem(path)
  local name = Path.name(path)
  local start = extensionStart(name)
  return start and string.sub(name, 1, start - 1) or name
end

-- GetFileExtension: with its dot (".png"); "" if there is none.
function Path.extension(path)
  local name = Path.name(path)
  local start = extensionStart(name)
  return start and string.sub(name, start) or ""
end

-- The path with its extension replaced by `extension` (with or without the dot); nil or "" takes the extension off.
function Path.withExtension(path, extension)
  checkPath(path, 1)
  local name = Path.name(path)
  local start = extensionStart(name)
  local base = string.sub(path, 1, #path - #name) .. (start and string.sub(name, 1, start - 1) or name)
  if extension == nil or extension == "" then return base end
  checkPath(extension, 2)
  if string.sub(extension, 1, 1) ~= "." then extension = "." .. extension end
  return base .. extension
end

-- Where a path starts (the root) and its folder and file names without the separators.
local function parse(path)
  local text = string.gsub(path, "\\", "/")
  local root = string.match(text, "^%a:/") or (string.find(text, "^/") and "/") or ""
  local names = {}
  for name in string.gmatch(string.sub(text, #root + 1), "[^/]+") do names[#names + 1] = name end
  return root, names, string.find(text, "/$") ~= nil
end

-- Tidies a path: "\" becomes "/", repeated separators and "." names go, and ".." cancels the name before it. A ".." that has nothing to
-- cancel stays in a relative path and is dropped at a root ("/..": the root has no parent). A trailing "/" is kept. The game folder
-- comes out as "".
function Path.normalize(path)
  checkPath(path, 1)
  local root, names, trailing = parse(path)
  local out = {}
  for _, name in ipairs(names) do
    if name == "." then
      -- (nothing)
    elseif name == ".." then
      if #out > 0 and out[#out] ~= ".." then
        out[#out] = nil
      elseif root == "" then
        out[#out + 1] = ".."
      end
    else
      out[#out + 1] = name
    end
  end
  return root .. table.concat(out, "/") .. ((trailing and #out > 0) and "/" or "")
end

-- The way from folder `base` to `path` ("../img/a.png"), or nil if there is none (one is absolute and the other not, or they are on
-- different drives). "" if they are the same place. Both are normalized first.
function Path.relative(path, base)
  checkPath(path, 1)
  checkPath(base, 2)
  local pathRoot, pathNames = parse(Path.normalize(path))
  local baseRoot, baseNames = parse(Path.normalize(base))
  if pathRoot ~= baseRoot then return nil end

  local common = 0
  while common < #pathNames and common < #baseNames and pathNames[common + 1] == baseNames[common + 1] do
    common = common + 1
  end
  -- A base that still has ".." to go cannot be undone by "..": there is no way back from "..".
  for i = common + 1, #baseNames do
    if baseNames[i] == ".." then return nil end
  end

  local steps = {}
  for _ = common + 1, #baseNames do steps[#steps + 1] = ".." end
  for i = common + 1, #pathNames do steps[#steps + 1] = pathNames[i] end
  return table.concat(steps, "/")
end

-- A path given relative to the running script's folder, as a path relative to the game folder (GetCurrentScriptDirectory + path). An
-- absolute path is only tidied.
function Path.fromScript(path)
  checkPath(path, 1)
  return Path.normalize(Path.join(script.directory(), path))
end

-- IsFileExists / IsDirectoryExists (what `fs` lets the script see: false for what it may not look at).
function Path.isFile(path)
  checkPath(path, 1)
  local stat = fs.stat(path)
  return stat ~= nil and not stat.isDirectory
end

function Path.isDirectory(path)
  checkPath(path, 1)
  local stat = fs.stat(path)
  return stat ~= nil and stat.isDirectory
end

local function entries(directory, wantDirectories)
  checkPath(directory, 1)
  local list, reason = fs.list(directory)
  if not list then return nil, reason end
  local paths = {}
  for _, entry in ipairs(list) do
    if entry.isDirectory == wantDirectories then paths[#paths + 1] = Path.join(directory, entry.name) end
  end
  return paths
end

-- GetFilePathList: the files in a folder (not the folders; not what is inside them), as paths that start with `directory`, in name order.
-- nil and a reason if the folder cannot be listed.
function Path.listFiles(directory) return entries(directory, false) end

-- GetDirectoryList: the same for the folders in it.
function Path.listDirectories(directory) return entries(directory, true) end

return Path
