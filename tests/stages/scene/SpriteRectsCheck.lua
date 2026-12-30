--@kind stage
--@title Sprite rectangles check
--@text Test stage of sprite_rects_check: a sprite whose rectangles were never set shows its whole texture at its own size

-- Run by tests/runners/RunStageTest.cmake (sprite_rects_check in tests/CMakeLists.txt). Prints one PASS or FAIL line per check
-- and the summary line the test looks for. Pictures are compared pixel by pixel with those of a sprite whose rectangles are written out.
local Objects = require("@std/draw/objects")
local Layers = require("@std/draw/layers")
local RenderTexture = require("@std/draw/rendertexture")
local Texture = require("@std/draw/texture")
local Types = require("@std/core/types")
local Enums = require("@std/core/enums")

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

    -- Each quad of a list has the colour and alpha it was added with, and what is set afterwards changes none of them: the list
    -- draws as sprites of those colours do
    local quads = { { 60, Types.rgb(255, 255, 255), 255 }, { 200, Types.rgb(255, 128, 64), 255 }, { 340, Types.rgb(64, 255, 64), 128 } }
    local function list(count, after)
      return drawn("SpriteList2D", function(s)
        s:setTexture(EFFECT)
        s.destRect = Types.rect(0, 0, 100, 100)
        for i = 1, count do
          s.position, s.color, s.alpha = Types.vec2(quads[i][1], 150), quads[i][2], quads[i][3]
          s:addVertex()
        end
        if after then after(s) end
      end)
    end
    local function sprites(count)
      local made = {}
      for i = 1, count do
        made[i] = Objects.Sprite2D.new { drawLayer = "rects", position = Types.vec2(quads[i][1], 150), color = quads[i][2], alpha = quads[i][3] }
        made[i]:setTexture(EFFECT)
        made[i].destRect = Types.rect(0, 0, 100, 100)
      end
      local seen = picture("rects")
      for _, sprite in made do sprite:delete() end
      return seen
    end
    check("a list: quads of three colours, each its own", list(3) == sprites(3), true)
    check("a list: a coloured quad is not coloured twice", list(2) == sprites(2), true)
    check("a list: a colour and alpha set after the last quad change nothing", list(3, function(s)
      s.color, s.alpha = Types.rgb(0, 0, 255), 10
    end) == sprites(3), true)
    check("a list: the colours are seen", list(3) ~= list(2) and list(2) ~= list(1), true)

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

    -- A source rectangle keeps its fractions: half a pixel along is drawn between the two whole-pixel places (sampled linearly), and
    -- reads back as it was set. (Until 2026-12 the engine cut each part to whole pixels.)
    local function from(x, y)
      return function(s)
        s:setTexture(EFFECT)
        s.sourceRect = Types.rect(x, y, 24, 24)
        s.destRect = Types.rect(0, 0, 96, 96) -- (enlarged, so a fraction of a texture pixel is several screen pixels)
      end
    end
    for _, class in { "Sprite2D", "SpriteList2D" } do
      local function at(x, y)
        return drawn(class, function(s)
          from(x, y)(s)
          if s.addVertex then s:addVertex() end
        end)
      end
      local at8, at9, between = at(8, 16), at(9, 16), at(8.5, 16)
      check(class .. ": whole pixels 8 and 9 differ", at8 ~= at9, true)
      check(class .. ": 8.5 is neither 8 nor 9", between ~= at8 and between ~= at9, true)
      check(class .. ": 8.5 down is neither 16 nor 17", at(8, 16.5) ~= at8 and at(8, 16.5) ~= at(8, 17), true)
      check(class .. ": a fractional width is kept", drawn(class, function(s)
        from(8, 16)(s)
        s.sourceRect = Types.rect(8, 16, 24.5, 24)
        if s.addVertex then s:addVertex() end
      end) ~= at8, true)
    end
    local exact = Objects.Sprite2D.new { visible = false }
    exact:setTexture(EFFECT)
    exact.sourceRect = Types.rect(8.5, 16.25, 24.5, 31.75)
    local _, sx, sy, sw, sh, dx, dy, dw, dh = native.Dnh_Sprite_GetRects(exact.handle)
    check("the engine keeps the fractions", string.format("%g %g %g %g", sx, sy, sw, sh), "8.5 16.25 24.5 31.75")
    check("an unset destination is as large, fractions and all", string.format("%g %g %g %g", dx, dy, dw, dh), "0 0 24.5 31.75")
    exact:setDestCenter()
    _, _, _, _, _, dx, dy, dw, dh = native.Dnh_Sprite_GetRects(exact.handle)
    check("centred on a fractional source", string.format("%g %g %g %g", dx, dy, dw, dh), "-12.25 -15.875 24.5 31.75")
    exact:delete()

    print(string.format("SHAPES %d passed, %d failed", passed, failed))
    require("@std/game/stage").closeStage() -- (nothing left to see: the run need not go on to its frame limit)
  end,
}
