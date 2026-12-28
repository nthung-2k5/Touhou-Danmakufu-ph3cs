--@kind stage
--@title Text fonts check
--@text Test stage of text_fonts_check: texts share one open font per face and size, and keep their own size and style

-- Run by tests/collision/RunCollisionTest.cmake (text_fonts_check in tests/CMakeLists.txt). Prints one PASS or FAIL line per check
-- and the summary line the test looks for. Every text of a face and size uses the same open font (TextRenderer::font in
-- DxText.cpp), so these check that what one text asks for (its size, bold, underline, face) never shows on another.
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

local TARGET = "text_fonts_check"
local LAYER = "texts"

-- The layer as it is drawn now, as the bytes of a picture file
local function picture()
  RenderTexture.render(TARGET, LAYER, true)
  yield() -- (carried out at the end of the frame)
  yield()
  return Texture.encode(TARGET, nil, Enums.ImageFormat.Bmp)
end

local function text(options)
  options.content = options.content or "Shared fonts"
  options.drawLayer = LAYER
  options.position = Types.vec2(40, 40)
  return Objects.Text.new(options)
end

-- The picture of a text made with `options`, alone on the layer
local function drawn(options)
  local t = text(options)
  local shot = picture()
  t:delete()
  return shot
end

return {
  mainLoop = function()
    check("the render target is made", RenderTexture.create(TARGET), true)
    Layers.define(LAYER, { above = "overlay" })

    -- Sizes: texts of one face at different sizes measure differently, and changing one later changes nothing of another
    local small = text { fontSize = 20 }
    local large = text { fontSize = 40 }
    local smallWidth, largeWidth = small.totalWidth, large.totalWidth
    check("a larger size is wider", largeWidth > smallWidth, true)
    check("a larger size is taller", large.totalHeight > small.totalHeight, true)
    large.fontSize = 60
    check("growing one text leaves the other as it was", small.totalWidth, smallWidth)
    check("the grown one is wider still", large.totalWidth > largeWidth, true)
    local again = text { fontSize = 20 }
    check("a new text of the first size measures as the first", again.totalWidth, smallWidth)
    large.fontSize = 20
    check("set back, it measures as the others", large.totalWidth, smallWidth)
    small:delete()
    large:delete()
    again:delete()

    -- The same text in a markup size measures as one of that size: a span's size does not stay on the font
    local marked = text { fontSize = 30, content = "[font size=48]Shared fonts" }
    local plainLarge = text { fontSize = 48 }
    local plainBase = text { fontSize = 30 }
    local baseWidth = plainBase.totalWidth
    check("a markup size measures as that size", marked.totalWidth, plainLarge.totalWidth)
    local after = text { fontSize = 30 }
    check("a text after the markup one keeps its own size", after.totalWidth, baseWidth)
    marked:delete()
    plainLarge:delete()
    plainBase:delete()
    after:delete()

    -- A script text under size 24 is laid out at a multiple of its size and drawn scaled down: its markup sizes are scaled with it,
    -- so they come out as written
    for _, case in ipairs({ { 20, 40 }, { 16, 32 }, { 12, 48 } }) do
      local base, size = case[1], case[2]
      local small = text { fontSize = base, content = string.format("[font size=%d]Shared fonts", size) }
      local plain = text { fontSize = size }
      check(string.format("a markup size %d in a size %d text measures as size %d", size, base, size), small.totalWidth,
        plain.totalWidth)
      small:delete()
      plain:delete()
    end

    -- Style: bold and underline show on the text that asks for them, and only there
    local plain = drawn {}
    check("the plain text draws something", plain ~= drawn { content = "" }, true)
    local bold = drawn { fontBold = true }
    check("bold draws otherwise", bold ~= plain, true)
    local underlined = drawn { fontUnderline = true }
    check("underline draws otherwise", underlined ~= plain, true)
    check("underline is not bold", underlined ~= bold, true)
    check("a plain text after them draws as the first", drawn {}, plain)

    -- Two at once, one bold: each draws as it would alone
    local both = text { fontBold = true }
    local other = text { content = "" }
    other.position = Types.vec2(40, 40)
    local shot = picture()
    check("a bold text next to a plain one draws as bold", shot, bold)
    both:delete()
    other:delete()

    -- Face: another face measures otherwise, and switching one text's face leaves the others on theirs
    local first = text { fontSize = 20 }
    local second = text { fontSize = 20 }
    local switched = second:trySetFontFamily("Arial") or second:trySetFontFamily("DejaVu Sans")
    if switched then
      check("another face measures otherwise", second.totalWidth ~= first.totalWidth, true)
      check("the first keeps its face", first.totalWidth, smallWidth)
      check("fontFamily reflects the switched face", second.fontFamily ~= "", true)
    else
      print("(no second face installed: the face checks were skipped)")
    end
    first:delete()
    second:delete()

    -- Border types: Full outline and Shadow both draw distinctly from plain text and from each other
    local fullBorder = drawn {
      fontSize = 32,
      fontBorderType = Enums.TextBorderType.Full,
      fontBorderWidth = 3,
      fontBorderColor = Types.rgb(255, 0, 0),
    }
    local shadowBorder = drawn {
      fontSize = 32,
      fontBorderType = Enums.TextBorderType.Shadow,
      fontBorderWidth = 3,
      fontBorderColor = Types.rgb(255, 0, 0),
    }
    local noBorder32 = drawn { fontSize = 32 }
    check("full border draws otherwise from plain", fullBorder ~= noBorder32, true)
    check("shadow border draws otherwise from plain", shadowBorder ~= noBorder32, true)
    check("shadow border draws otherwise from full border", shadowBorder ~= fullBorder, true)

    -- Vertex gradient: top/bottom colors render distinctly from uniform white
    local gradient = drawn {
      fontSize = 32,
      fontColorTop = Types.rgb(255, 64, 64),
      fontColorBottom = Types.rgb(64, 64, 255),
    }
    check("gradient text draws otherwise from plain", gradient ~= noBorder32, true)

    -- Fixed width: overrides glyph advance for monospace layout
    local fixed = text { fontSize = 24, content = "iiii" }
    local naturalW = fixed.totalWidth
    fixed.fixedWidth = 24
    check("fixedWidth widens narrow glyphs", fixed.totalWidth > naturalW, true)
    fixed:delete()

    -- Custom font loading: missing file returns false cleanly
    check("missing custom font returns false", Objects.Text.loadFont("nonexistent_font_file.ttf", "missing"), false)

    print(string.format("SHAPES %d passed, %d failed", passed, failed))
    while true do yield() end
  end,
}
