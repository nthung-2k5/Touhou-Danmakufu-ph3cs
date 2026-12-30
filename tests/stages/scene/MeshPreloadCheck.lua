--@kind stage
--@title Mesh preload check
--@text Test stage of mesh_preload_check: 3D models loaded in the background say when they are done, and come with their pictures

-- Run by tests/runners/RunStageTest.cmake (mesh_preload_check in tests/CMakeLists.txt). Prints one PASS or FAIL line per check
-- and the summary line the test looks for. The models are squares of 200 x 200: the .obj has a red picture in a file of its own, the
-- .glb a blue one inside it.
local Enums = require("@std/core/enums")
local Flow = require("@std/core/flow")
local Objects = require("@std/draw/objects")
local Texture = require("@std/draw/texture")
local Types = require("@std/core/types")

local Mesh = Objects.Mesh

local failed, passed = 0, 0
local function check(name, got, want)
  if got == want then passed += 1 else failed += 1 end
  print(string.format("CHECK %s %s (got %s)", if got == want then "PASS" else "FAIL", name, tostring(got)))
end

-- The colour in the middle of the screen as last drawn, by its strongest channel
local function middle()
  local bmp = Texture.encode("", nil, Enums.ImageFormat.Bmp)
  local offset = string.unpack("<I4", bmp, 11)
  local width, height, _, bits = string.unpack("<i4i4I2I2", bmp, 19)
  local bytes = bits // 8
  local stride = (width * bytes + 3) // 4 * 4 -- rows are padded to 4 bytes
  local at = offset + math.abs(height) // 2 * stride + width // 2 * bytes + 1
  local b, g, r = string.byte(bmp, at, at + 2)
  if r > 2 * math.max(g, b) then return "red" elseif b > 2 * math.max(r, g) then return "blue" end
  return string.format("%d,%d,%d", r, g, b)
end

-- What a mesh with this model looks like in the middle of the screen
local function shown(path)
  local mesh = Mesh.new { drawLayer = "menu", coordinate2D = true }
  mesh.position = Types.vec3(220, 140, 0)
  if not mesh:load(path) then return "not loaded" end
  yield()
  yield()
  local colour = middle()
  mesh:delete()
  return colour
end

return {
  mainLoop = function()
    local here = script.directory()
    local obj, glb = here .. "preload_model.obj", here .. "preload_model.glb"
    for _ = 1, 10 do yield() end

    local first = Mesh.preloadAsync(obj)
    check("a model on a worker is not done in the frame it is asked for", first:isDone(), false)
    local again = Mesh.preloadAsync(obj)
    local second = Mesh.preloadAsync(glb)
    local broken = Mesh.preloadAsync(here .. "preload_broken.glb")
    local missing = Mesh.preloadAsync(here .. "no_such_file.glb")
    check("a missing model is done at once", missing:isDone(), true)
    check("... and did not load", missing:succeeded(), false)
    check("awaiting a model says it loaded", Flow.await(first), true)
    check("asked for twice, both end", again:succeeded(), true)
    check("the .glb loaded", Flow.await(second), true)
    check("a broken model did not", Flow.await(broken), false)
    check("the picture of the .obj was loaded with it", (Texture.size(here .. "preload_model.png")), 16)
    check("the .obj is drawn with its picture", shown(obj), "red")
    check("the .glb is drawn with the picture inside it", shown(glb), "blue")

    -- Let go of, and loaded again
    Mesh.unload(obj)
    Mesh.unload(glb)
    Texture.unload(here .. "preload_model.png")
    yield()
    local early = Mesh.preloadAsync(glb)
    check("let go of, it is loaded anew", early:isDone(), false)
    check("a model on its way can be used right now, picture and all", shown(glb), "blue")
    check("... which ends its load", early:succeeded(), true)

    Mesh.unload(glb)
    yield()
    local dropped = Mesh.preloadAsync(glb)
    Mesh.unload(glb)
    check("a load let go of on its way did not succeed", dropped:succeeded(), false)
    check("asked for again, it loads", Flow.await(Mesh.preloadAsync(glb)), true)

    -- A picture asked for by itself while the model that needs it loads
    local model, picture = Mesh.preloadAsync(obj), Texture.loadAsync(here .. "preload_model.png")
    Flow.all(model, picture)
    check("a model and its picture at once: the model", model:succeeded(), true)
    check("... and the picture", picture:succeeded(), true)
    check("... and it is drawn with it", shown(obj), "red")

    Mesh.unload(obj)
    check("preload loads at once", Mesh.preload(obj), true)
    check("... and says when it cannot", Mesh.preload(here .. "preload_broken.glb"), false)

    print(string.format("SHAPES %d passed, %d failed", passed, failed))
    require("@std/game/stage").closeStage() -- (nothing left to see: the run need not go on to its frame limit)
  end,
}
