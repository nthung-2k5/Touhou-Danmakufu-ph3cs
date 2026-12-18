--@kind stage
--@title Sprite rectangles check
--@text Test stage of sprite_rects_check: a sprite whose rectangles were never set shows its whole texture at its own size

-- Run by tests/collision/RunCollisionTest.cmake (sprite_rects_check in tests/CMakeLists.txt). Prints one PASS or FAIL line per check
-- and the summary line the test looks for. Pictures are compared pixel by pixel with those of a sprite whose rectangles are written out.
local Objects = require("@std/objects")
local Layers = require("@std/layers")
local RenderTexture = require("@std/rendertexture")
local Texture = require("@std/texture")
local Types = require("@std/types")
local Enums = require("@std/enums")

local failed, passed = 0, 0
local function check(name, got, want)
  if got == want then passed += 1 else failed += 1 end
  print(string.format("CHECK %s %s (got %s)", if got == want then "PASS" else "FAIL", name, tostring(got)))
end

local TARGET = "sprite_rects_check"
local EFFECT = "script/default_system/img/Default_Effect.png"
local DIGITS = "script/default_system/img/Default_SystemDigit.png"

-- The layer as it is drawn now, as the bytes of a picture file
local function picture(layer)
  RenderTexture.render(TARGET, layer, true)
  yield() -- (carried out at the end of the frame)
  yield()
  return Texture.encode(TARGET, nil, Enums.ImageFormat.Bmp)
end

local function text(rect) return string.format("%g %g %g %g", rect.x, rect.y, rect.width, rect.height) end

return {
  mainLoop = function()
    check("the render target is made", RenderTexture.create(TARGET), true)
    Layers.define("rects", { above = "overlay" })
    local width, height = Texture.size(EFFECT)
    local digitsWidth, digitsHeight = Texture.size(DIGITS)
    check("the two textures differ in size", width ~= digitsWidth or height ~= digitsHeight, true)
    local blank = picture("rects")

    -- What `make` draws on an empty layer, with the object taken away again
    local function drawn(class, make, layer)
      local object = Objects[class].new { drawLayer = layer or "rects", position = Types.vec3(200, 150, 0) }
      make(object)
      local seen = picture(layer or "rects")
      object:delete()
      return seen
    end
    local function whole(x, y, w, h)
      return function(sprite)
        sprite:setTexture(EFFECT)
        sprite.sourceRect = Types.rect(0, 0, width, height)
        sprite.destRect = Types.rect(x, y, w, h)
      end
    end
    local written = drawn("Sprite2D", whole(0, 0, width, height))
    local centred = drawn("Sprite2D", whole(-width / 2, -height / 2, width, height))
    check("the written out one is seen", written ~= blank and centred ~= blank and written ~= centred, true)

    -- Sprite2D
    check("only a texture: all of it", drawn("Sprite2D", function(s) s:setTexture(EFFECT) end) == written, true)
    check("only a texture, centred", drawn("Sprite2D", function(s) s:setTexture(EFFECT) s:setDestCenter() end) == centred, true)
    check("centred before it has a texture", drawn("Sprite2D", function(s) s:setDestCenter() s:setTexture(EFFECT) end) == centred, true)
    check("another texture afterwards", drawn("Sprite2D", function(s)
      s:setTexture(DIGITS)
      yield() -- (drawn with the first one)
      yield()
      s:setTexture(EFFECT)
    end) == written, true)
    local part = Types.rect(8, 16, 24, 32)
    check("only a source: as large as it", drawn("Sprite2D", function(s) s:setTexture(EFFECT) s.sourceRect = part end)
      == drawn("Sprite2D", function(s) s:setTexture(EFFECT) s.sourceRect = part s.destRect = Types.rect(0, 0, 24, 32) end), true)
    check("only a destination: the whole texture on it",
      drawn("Sprite2D", function(s) s:setTexture(EFFECT) s.destRect = Types.rect(-50, -20, 100, 40) end)
      == drawn("Sprite2D", whole(-50, -20, 100, 40)), true)
    check("no texture: still a plain quad", drawn("Sprite2D", function(s) s.destRect = Types.rect(0, 0, 20, 20) end) ~= blank, true)

    -- SpriteList2D
    check("a list: all of the texture", drawn("SpriteList2D", function(s) s:setTexture(EFFECT) s:addVertex() end)
      == drawn("SpriteList2D", function(s) whole(0, 0, width, height)(s) s:addVertex() end), true)
    check("a list, centred", drawn("SpriteList2D", function(s) s:setTexture(EFFECT) s:setDestCenter() s:addVertex() end)
      == drawn("SpriteList2D", function(s) whole(-width / 2, -height / 2, width, height)(s) s:addVertex() end), true)

    -- Sprite3D, flat and facing the camera
    for _, billboard in { false, true } do
      local function in3D(make)
        return drawn("Sprite3D", function(s)
          s.billboard = billboard
          s.position = Types.vec3(0, 0, 0)
          make(s)
        end, "background")
      end
      local all = in3D(whole(0, 0, width, height))
      check("in 3D the written out one is seen", all ~= picture("background"), true)
      check("in 3D: all of the texture", in3D(function(s) s:setTexture(EFFECT) end) == all, true)
    end

    -- What the properties read
    for _, class in { "Sprite2D", "Sprite3D", "SpriteList2D" } do
      local sprite = Objects[class].new { visible = false }
      check(class .. " source without a texture", text(sprite.sourceRect), "0 0 0 0")
      check(class .. " destination without a texture", text(sprite.destRect), "0 0 1 1")
      sprite:setTexture(EFFECT)
      check(class .. " source", text(sprite.sourceRect), text(Types.rect(0, 0, width, height)))
      check(class .. " destination", text(sprite.destRect), text(Types.rect(0, 0, width, height)))
      sprite.sourceRect = part
      check(class .. " destination follows the source", text(sprite.destRect), "0 0 24 32")
      if sprite.setDestCenter then
        sprite.destRect = Types.rect(1, 2, 3, 4)
        sprite:setDestCenter()
        check(class .. " destination when centred", text(sprite.destRect), "-12 -16 24 32")
      end
      sprite:delete()
    end

    print(string.format("SHAPES %d passed, %d failed", passed, failed))
    while true do yield() end
  end,
}
