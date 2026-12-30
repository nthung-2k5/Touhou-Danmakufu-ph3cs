--!strict
-- Path helpers, as a script uses them (checked against the typed stubs by the luau_types test).
local Path = require("@std/engine/path")

return {
  initialize = function()
    local image = Path.fromScript("img/boss.png")
    print(Path.directory(image), Path.name(image), Path.stem(image), Path.extension(image))
    print(Path.join("script", "MyGame", "data"), Path.normalize("a/../b"), Path.isAbsolute(image))
    print(Path.withExtension(image, ".webp"), Path.relative(image, "script"))

    local files, reason = Path.listFiles(Path.directory(image))
    if files then
      for _, file in ipairs(files) do print(file, Path.isFile(file)) end
    else
      print("cannot list", reason)
    end
    for _, folder in ipairs(Path.listDirectories("script") or {}) do print(folder, Path.isDirectory(folder)) end
  end,
}
