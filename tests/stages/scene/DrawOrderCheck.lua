--@kind stage
--@title Draw order check
--@text Test stage of draw_order_check: what covers what within a draw layer, read back from rendered pixels

-- Run by tests/runners/RunStageTest.cmake (draw_order_check in tests/CMakeLists.txt). Prints one PASS or FAIL line per check and
-- the summary line the test looks for. The drawing goes into a render target, whose pixels are then read.
local Objects = require("@std/draw/objects")
local Layers = require("@std/draw/layers")
local RenderTexture = require("@std/draw/rendertexture")
local Texture = require("@std/draw/texture")
local Stage = require("@std/game/stage")
local Shot = require("@std/bullets/shot")
local Types = require("@std/core/types")
local Enums = require("@std/core/enums")
local Motion = require("@std/bullets/motion")
local DS = require("@std/bullets/ds")

local failed, passed = 0, 0
local function check(name, got, want)
  if got == want then passed += 1 else failed += 1 end
  print(string.format("CHECK %s %s (got %s)", if got == want then "PASS" else "FAIL", name, tostring(got)))
end

local TARGET = "draw_order_check"
local RED, GREEN, BLUE = Types.rgb(255, 0, 0), Types.rgb(0, 255, 0), Types.rgb(0, 0, 255)

local function name(r, g, b)
  if r > 200 and g < 50 and b < 50 then return "red" end
  if g > 200 and r < 50 and b < 50 then return "green" end
  if b > 200 and r < 50 and g < 50 then return "blue" end
  if r > 200 and g > 200 and b > 200 then return "white" end
  return "other"
end

-- How many pixels of each colour `range` shows in `rect` (texture pixels)
local function count(range, rect)
  RenderTexture.render(TARGET, range, true)
  yield() -- (carried out at the end of the frame)
  yield()
  local bmp = Texture.encode(TARGET, rect, Enums.ImageFormat.Bmp)
  local data = buffer.fromstring(bmp)
  local start, width, height = buffer.readu32(data, 10), buffer.readi32(data, 18), math.abs(buffer.readi32(data, 22))
  local size = buffer.readu16(data, 28) // 8
  local stride = (width * size + 3) // 4 * 4
  local counts = { red = 0, green = 0, blue = 0, white = 0, other = 0 }
  for y = 0, height - 1 do
    for x = 0, width - 1 do
      local at = start + y * stride + x * size
      local colour = name(buffer.readu8(data, at + 2), buffer.readu8(data, at + 1), buffer.readu8(data, at))
      counts[colour] += 1
    end
  end
  return counts
end

-- The one colour seen where everything overlaps
local MIDDLE = { left = 120, top = 120, right = 124, bottom = 124 }
local function shown(layer)
  for colour, pixels in pairs(count(layer, MIDDLE)) do
    if pixels == 16 then return colour end
  end
  return "mixed"
end

local function square(color, layer)
  local sprite = Objects.Sprite2D.new { drawLayer = layer, color = color }
  sprite.destRect = Types.rectFromLTRB(100, 100, 150, 150)
  return sprite
end

return {
  mainLoop = function()
    check("the render target is made", RenderTexture.create(TARGET), true)
    Layers.define("check.one", { above = "overlay" })
    Layers.define("check.two", { above = "check.one" })

    local red, green, blue = square(RED, "check.one"), square(GREEN, "check.one"), square(BLUE, "check.one")
    check("the last one made is in front", shown("check.one"), "blue")
    red.drawOrder = 1
    check("a higher drawOrder is in front", shown("check.one"), "red")
    check("it reads back", red.drawOrder, 1)
    blue:bringToFront()
    check("bringToFront passes it", shown("check.one"), "blue")
    check("with the same drawOrder", blue.drawOrder, 1)
    blue:sendToBack()
    red:sendToBack()
    check("sendToBack twice", shown("check.one"), "green")
    green.visible = false
    check("the last one sent is the furthest back", shown("check.one"), "blue")
    red:bringInFrontOf(blue)
    check("bringInFrontOf", shown("check.one"), "red")
    red:sendBehind(blue)
    check("sendBehind", shown("check.one"), "blue")

    -- Going next to an object joins its layer
    green.visible = true
    green.drawLayer = "check.two"
    green.drawOrder = 7
    red:bringInFrontOf(green)
    check("the target's layer", red.drawLayer, "check.two")
    check("the target's drawOrder", red.drawOrder, 7)
    check("it is drawn there", shown("check.two"), "red")
    check("and no longer where it was", shown("check.one"), "blue")
    red:bringInFrontOf(red)
    check("next to itself: nothing", shown("check.two"), "red")

    local gone = square(BLUE, "check.one")
    gone:delete()
    red:sendBehind(gone)
    check("next to a deleted object: nothing", red.drawLayer, "check.two")
    check("a shot is no render object", (pcall(red.bringInFrontOf, red, Shot.fromHandle(1))), false)

    -- What an untouched text and sprite read is what they are drawn with: pushing the same values changes no pixel
    local region = { left = 100, top = 100, right = 200, bottom = 150 }
    Layers.define("check.three", { above = "check.two" })
    local plain = Objects.Text.new { drawLayer = "check.three", content = "MMMM", fontSize = 32, position = Types.vec3(100, 105, 0) }
    plain.fontBorderType = Enums.TextBorderType.Full
    local before = count("check.three", region)
    plain.fontColorTop, plain.fontColorBottom = plain.fontColorTop, plain.fontColorBottom
    plain.fontBorderWidth, plain.fontBorderColor = plain.fontBorderWidth, plain.fontBorderColor
    local after = count("check.three", region)
    check("an untouched text is white", before.white > 0, true)
    check("as it says it is", after.white == before.white and after.other == before.other, true)
    plain:delete()
    local dot = Objects.Sprite2D.new { drawLayer = "check.three", position = Types.vec3(110, 110, 0) }
    check("a sprite without rectangles is one pixel", count("check.three", region).white, 1)
    dot:delete()

    -- A text is many sprites: all of it goes
    local text = Objects.Text.new { drawLayer = "check.two", content = "MMMM", fontSize = 32 }
    text.position = Types.vec3(100, 105, 0)
    local all = { left = 102, top = 102, right = 148, bottom = 148 }
    check("a text of order 0 is behind", count("check.two", all).red, 46 * 46)
    text:bringToFront()
    check("a text to the front", count("check.two", all).red < 46 * 46, true)
    text:sendBehind(red)
    check("and behind again", count("check.two", all).red, 46 * 46)

    -- Bullets are in front of the 0s of their layer, and behind what is above 0
    local frame = Stage.frame()
    Shot.fire(125, 125, { style = DS.BALL_L_BLUE, motion = Motion.linear { speed = 0, angle = 90 } })
    task.wait(30)
    red.drawLayer = "bullets"
    red.drawOrder = 0
    local inFrame = { left = frame.x + 110, top = frame.y + 110, right = frame.x + 140, bottom = frame.y + 140 }
    check("a bullet covers drawOrder 0", count("bullets", inFrame).red < 900, true)
    red:bringToFront()
    check("and what was brought to the front of the 0s", count("bullets", inFrame).red < 900, true)
    red.drawOrder = 1
    check("but not drawOrder 1", count("bullets", inFrame).red, 900)

    print(string.format("SHAPES %d passed, %d failed", passed, failed))
    require("@std/game/stage").closeStage() -- (nothing left to see: the run need not go on to its frame limit)
  end,
}
