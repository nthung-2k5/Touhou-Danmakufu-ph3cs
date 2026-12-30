--@kind stage
--@title Layer check
--@text Test stage of layer_check: draw layers scripts define, as many as they like, are drawn where they were put

-- Run by tests/runners/RunStageTest.cmake (layer_check in tests/CMakeLists.txt). Prints one PASS or FAIL line per check and the
-- summary line the test looks for. The drawing goes into a render target, whose pixels are then read.
local Enums = require("@std/core/enums")
local Item = require("@std/game/item")
local Layers = require("@std/draw/layers")
local Motion = require("@std/bullets/motion")
local DS = require("@std/bullets/ds")
local Objects = require("@std/draw/objects")
local RenderTexture = require("@std/draw/rendertexture")
local Shot = require("@std/bullets/shot")
local Stage = require("@std/game/stage")
local Texture = require("@std/draw/texture")
local Types = require("@std/core/types")

local failed, passed = 0, 0
local function check(name, got, want)
  if got == want then passed += 1 else failed += 1 end
  print(string.format("CHECK %s %s (got %s)", if got == want then "PASS" else "FAIL", name, tostring(got)))
end

local TARGET = "layer_check"
local COUNT = 200

-- What is in the target (or in `picture`; "" is the screen) at the end of the frame, as { red, green, blue } of pixel (x, y), and how many pixels of `rect` are drawn on
local function read(rect, picture)
  yield()
  yield()
  local data = buffer.fromstring(Texture.encode(picture or TARGET, rect, Enums.ImageFormat.Bmp))
  local start, width, height = buffer.readu32(data, 10), buffer.readi32(data, 18), math.abs(buffer.readi32(data, 22))
  local size = buffer.readu16(data, 28) // 8
  local stride = (width * size + 3) // 4 * 4
  local drawn = 0
  for y = 0, height - 1 do
    for x = 0, width - 1 do
      local at = start + y * stride + x * size
      if buffer.readu8(data, at) + buffer.readu8(data, at + 1) + buffer.readu8(data, at + 2) > 0 then drawn += 1 end
    end
  end
  return { buffer.readu8(data, start + 2), buffer.readu8(data, start + 1), buffer.readu8(data, start) }, drawn
end

local frame = Stage.frame()
local MIDDLE = { left = frame.x + 120, top = frame.y + 120, right = frame.x + 124, bottom = frame.y + 124 }
-- (the red of what covers everything else there: every square has a red of its own)
local function top(range)
  RenderTexture.render(TARGET, range, true)
  return read(MIDDLE)[1]
end

local function square(red, layer)
  local sprite = Objects.Sprite2D.new { drawLayer = layer, color = Types.rgb(red, 0, 0) }
  sprite.destRect = Types.rectFromLTRB(100, 100, 150, 150)
  return sprite
end

return {
  mainLoop = function()
    check("the render target is made", RenderTexture.create(TARGET), true)
    local bullets, effects = square(1, "bullets"), square(2, "effects")

    -- Each one goes under those before it, right above the bullets
    local squares = {}
    for i = 1, COUNT do
      Layers.define("many" .. i, { above = "bullets" })
      squares[i] = square(i + 20, "many" .. i)
    end
    check("the effects cover all of them", top({ from = "bullets", to = "effects" }), 2)
    effects:delete()
    local wrong = 0
    for _, i in { 1, 2, 50, 100, COUNT - 1, COUNT } do
      if top({ from = "bullets", to = "many" .. i }) ~= i + 20 then wrong += 1 end
      if top("many" .. i) ~= i + 20 then wrong += 1 end
    end
    check("a range ends at the layer it names", wrong, 0)
    check("the first one defined is the highest", top({ from = "bullets", to = "effects" }), 21)
    for i = 1, COUNT - 1 do squares[i]:delete() end
    check("the last one is still above the bullets", top({ from = "bullets", to = "effects" }), COUNT + 20)
    squares[COUNT]:delete()
    check("the bullets' own is under it", top({ from = "bullets", to = "effects" }), 1)
    bullets:delete()

    -- Next to a layer with no number between it and the next, and above the top
    Layers.define("over.menu", { above = "menu" })
    Layers.define("over.all", { above = "transition" })
    check("between the menu and its highlight", Layers.isBelow("menu", "over.menu") and Layers.isBelow("over.menu", "menu.highlight"), true)
    local cover = Objects.Sprite2D.new { drawLayer = "over.all", color = Types.rgb(77, 0, 0) }
    cover.destRect = Types.rectFromLTRB(0, 0, 640, 480)
    check("a whole space reaches above the transition", top({ space = "screen" }), 77)
    cover:delete()

    -- Shots and items on a defined layer, with nothing else on it
    Layers.define("own.shots", { above = "many1" })
    Layers.define("own.items", { above = "own.shots" })
    Stage.setShotDrawLayers("own.shots", "own.items")
    Shot.fire(122, 122, { style = DS.BALL_L_BLUE, motion = Motion.linear { speed = 0, angle = 90 } })
    Item.create(Enums.ItemType.Point, 200, 122, 1)
    task.wait(30)
    RenderTexture.render(TARGET, "own.shots", true)
    local _, shot = read({ left = frame.x + 100, top = frame.y + 100, right = frame.x + 144, bottom = frame.y + 144 })
    check("a shot is drawn on it", shot > 100, true)
    RenderTexture.render(TARGET, "own.items", true)
    local _, item = read({ left = frame.x, top = frame.y, right = frame.x + 380, bottom = frame.y + 440 })
    check("an item is drawn on it", item > 20, true)

    -- Hidden ranges, seen in what the screen shows (once the stage has faded in): a layer defined inside one is hidden, one beside it is not
    task.wait(30)
    RenderTexture.setVisible({ from = "background", to = "background.top" }, false)
    Layers.define("inside", { above = "background" })
    Layers.define("beside", { above = "background.top" })
    Layers.define("under", { below = "background" })
    local function onScreen(layer)
      local sprite = square(200, layer)
      local red = read(MIDDLE, "")[1]
      sprite:delete()
      return red > 190 -- (the stage draws something faint over it)
    end
    check("a layer defined inside a hidden range is hidden", onScreen("inside"), false)
    check("one defined above it is not", onScreen("beside"), true)
    check("one defined below it is not", onScreen("under"), true)
    RenderTexture.showAll()
    check("everything shown again", onScreen("inside"), true)

    -- What a name says of itself, and definitions that are refused
    local sprite = Objects.Sprite2D.new { drawLayer = "effects" }
    check("a named layer reads back", sprite.drawLayer, "effects")
    local space, camera = Layers.describe("effects")
    check("its space", space, "frame")
    check("it follows the camera", camera, true)
    check("the hud does not", select(2, Layers.describe("hud")), false)
    check("bullets are below effects", Layers.isBelow("bullets", "effects"), true)
    Layers.define("check.bomb", { above = "bullets" })
    sprite.drawLayer = "check.bomb"
    check("a defined layer", sprite.drawLayer, "check.bomb")
    check("is above what it names", Layers.isBelow("bullets", "check.bomb"), true)
    check("and below the next name", Layers.isBelow("check.bomb", "effects"), true)
    check("takes its camera flag", select(2, Layers.describe("check.bomb")), true)
    check("defining it again the same way is fine", (pcall(Layers.define, "check.bomb", { above = "bullets" })), true)
    check("another way is an error", (pcall(Layers.define, "check.bomb", { below = "bullets" })), false)
    Layers.define("check.under", { below = "backdrop" })
    check("a layer under backdrop is in background space", (Layers.describe("check.under")), "background")
    check("defining a built-in name is an error", (pcall(Layers.define, "hud", { above = "bullets" })), false)
    check("an unknown layer is an error", (pcall(function() sprite.drawLayer = "nowhere" end)), false)
    sprite:delete()

    print(string.format("SHAPES %d passed, %d failed", passed, failed))
    require("@std/game/stage").closeStage() -- (nothing left to see: the run need not go on to its frame limit)
  end,
}
