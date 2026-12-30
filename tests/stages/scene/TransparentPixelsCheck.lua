--@kind stage
--@title Transparent pixels check
--@text Test stage of transparent_pixels_check: fully transparent pixels are not drawn, whatever the blend mode

-- Run by tests/runners/RunStageTest.cmake (transparent_pixels_check in tests/CMakeLists.txt). Prints one PASS or FAIL line per
-- check and the summary line the test looks for. The drawing goes into a render target, over a grey square, whose pixels are then read.
local Enums = require("@std/core/enums")
local Objects = require("@std/draw/objects")
local RenderTexture = require("@std/draw/rendertexture")
local Texture = require("@std/draw/texture")
local Types = require("@std/core/types")

local failed, passed = 0, 0
local function check(name, got, want)
  if got == want then passed += 1 else failed += 1 end
  print(string.format("CHECK %s %s (got %s)", if got == want then "PASS" else "FAIL", name, tostring(got)))
end

local TARGET = "transparent_check"
local LAYER = "menu"
local GREY = "128,128,128"

-- The colour in the middle of the square, with `object` drawn on it
local function seen(object)
  RenderTexture.render(TARGET, LAYER, true)
  yield() -- (carried out at the end of the frame)
  yield()
  object:delete()
  local bmp = Texture.encode(TARGET, { left = 124, top = 124, right = 125, bottom = 125 }, Enums.ImageFormat.Bmp)
  local b, g, r = string.byte(bmp, string.unpack("<I4", bmp, 11) + 1, -1)
  return string.format("%d,%d,%d", r, g, b)
end

local function sprite(mode, picture, alpha)
  local object = Objects.Sprite2D.new { drawLayer = LAYER, blendMode = mode, alpha = alpha }
  object:setTexture(script.directory() .. "transparent_" .. picture .. ".png")
  object.destRect = Types.rectFromLTRB(100, 100, 150, 150)
  return object
end

local function particle(mode, picture)
  local list = Objects.ParticleList2D.new { drawLayer = LAYER, blendMode = mode }
  list:setTexture(script.directory() .. "transparent_" .. picture .. ".png")
  list.sourceRect = Types.rect(0, 0, 8, 8)
  list.destRect = Types.rectFromLTRB(-25, -25, 25, 25)
  list:addInstance(Types.vec3(125, 125, 0))
  return list
end

return {
  mainLoop = function()
    RenderTexture.create(TARGET)
    local under = Objects.Sprite2D.new { drawLayer = LAYER, color = Types.rgb(128, 128, 128) }
    under.destRect = Types.rectFromLTRB(100, 100, 150, 150)

    local names = {}
    for name in pairs(Enums.BlendMode) do table.insert(names, name) end
    table.sort(names)
    for _, name in names do
      local mode = Enums.BlendMode[name]
      check(name .. ": transparent black", seen(sprite(mode, "black")), GREY)
      check(name .. ": transparent red", seen(sprite(mode, "red")), GREY)
      check(name .. ": an opaque picture at alpha 0", seen(sprite(mode, "opaque", 0)), GREY)
      check(name .. ": an opaque picture is drawn", seen(sprite(mode, "opaque")) ~= GREY, true)
      check(name .. ": a transparent particle", seen(particle(mode, "red")), GREY)
      check(name .. ": an opaque particle is drawn", seen(particle(mode, "opaque")) ~= GREY, true)
    end

    print(string.format("SHAPES %d passed, %d failed", passed, failed))
    require("@std/game/stage").closeStage() -- (nothing left to see: the run need not go on to its frame limit)
  end,
}
