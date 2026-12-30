-- Colours as the old language handled them: packed ARGB integers (0xAARRGGBB), and conversions between RGB, HSV and the packed
-- form. A channel is a byte: a value outside 0-255 wraps round, as the original's cast to a byte does.
--
-- Also colour tables, as the C# Rgb and Rgba have them: named colours (Color.red ...), hex (Color.parse("#ff8000")), HSV 0 to 1
-- (Color.fromHsv), Color.lerp, Color.scale and Color.withAlpha.
local Types = require("@std/core/types")

local Color = {}

local function truncate(value)
  if value >= 0 then return math.floor(value) end
  return math.ceil(value)
end

local function byte(value) return truncate(value) % 256 end

-- ColorARGBToHex: the packed colour of four channels, or of a list {a, r, g, b} (missing channels are 255).
function Color.argbToHex(a, r, g, b)
  if type(a) == "table" then
    local list = a
    a, r, g, b = list[1], list[2], list[3], list[4]
  end
  a, r, g, b = byte(a or 255), byte(r or 255), byte(g or 255), byte(b or 255)
  return a * 16777216 + r * 65536 + g * 256 + b
end

-- ColorHexToARGB: the channels of a packed colour as the list {a, r, g, b}. `control` (optional) picks other channels and orders
-- them: two bits for how many channels to give minus one (bits 8-9), then four two-bit channel numbers (0 = a, 1 = r, 2 = g,
-- 3 = b), first channel in the top bits. The default, 0x31b, is the four channels in order.
function Color.hexToArgb(hex, control)
  hex = truncate(hex) % 4294967296
  local channels = {
    math.floor(hex / 16777216) % 256,
    math.floor(hex / 65536) % 256,
    math.floor(hex / 256) % 256,
    hex % 256,
  }
  local count, permute = 4, 0x1B
  if control and control % 1024 ~= 0x31B then
    control = truncate(control) % 1024
    count = math.floor(control / 256) % 4 + 1
    permute = control % 256
  end
  local picks = {
    math.floor(permute / 64) % 4,
    math.floor(permute / 16) % 4,
    math.floor(permute / 4) % 4,
    permute % 4,
  }
  local result = {}
  for i = 1, count do result[i] = channels[picks[i] + 1] end
  return result
end

-- ColorRGBtoHSV: hue 0-359 (degrees), saturation and value 0-255 as a table {h, s, v}.
function Color.rgbToHsv(red, green, blue)
  red, green, blue = byte(red), byte(green), byte(blue)
  local high = math.max(red, green, blue)
  local low = math.min(red, green, blue)
  local delta = high - low
  if delta < 0.00001 then return { h = 0, s = 0, v = high } end
  local saturation = math.floor(delta / high * 255 + 0.5)
  local hue
  if red >= high then
    hue = (green - blue) / delta
  elseif green >= high then
    hue = 2 + (blue - red) / delta
  else
    hue = 4 + (red - green) / delta
  end
  hue = math.fmod(hue * 60, 360)
  if hue < 0 then hue = hue + 360 end
  return { h = truncate(hue), s = saturation, v = high }
end

-- ColorHexRGBtoHSV: the same for a packed colour.
function Color.hexToHsv(hex)
  local channels = Color.hexToArgb(hex)
  return Color.rgbToHsv(channels[2], channels[3], channels[4])
end

local function hsvChannels(hue, saturation, value)
  hue = truncate(hue)
  saturation, value = byte(saturation), byte(value)
  local sector = math.fmod(hue, 360)
  if sector < 0 then sector = sector + 360 end
  local index = sector // 60
  local fraction = (sector % 60) / 60
  local s = saturation / 255
  local p = truncate(value * (1 - s))
  local q = truncate(value * (1 - s * fraction))
  local t = truncate(value * (1 - s * (1 - fraction)))
  local r, g, b
  if index == 0 then r, g, b = value, t, p
  elseif index == 1 then r, g, b = q, value, p
  elseif index == 2 then r, g, b = p, value, t
  elseif index == 3 then r, g, b = p, q, value
  elseif index == 4 then r, g, b = t, p, value
  else r, g, b = value, p, q end
  return math.clamp(r, 0, 255), math.clamp(g, 0, 255), math.clamp(b, 0, 255)
end

-- ColorHSVtoRGB: hue in degrees (any number, it wraps), saturation and value 0-255. Returns {r, g, b}.
function Color.hsvToRgb(hue, saturation, value)
  local r, g, b = hsvChannels(hue, saturation, value)
  return { r = r, g = g, b = b }
end

-- ColorHSVtoHexRGB: the same as a packed colour with no alpha (0x00RRGGBB; argbToHex adds one).
function Color.hsvToHex(hue, saturation, value)
  local r, g, b = hsvChannels(hue, saturation, value)
  return r * 65536 + g * 256 + b
end

-- ---- colour tables ({r, g, b} and {r, g, b, a}), as the C# Rgb and Rgba have them ----
-- Unlike the old functions above, these hold a part to 0-255 (rounding half to even, as the host does) instead of wrapping it.

local function toByte(value) return Types.clamp(Types.roundEven(value), 0, 255) end

local function frozen(r, g, b, a) return table.freeze({ r = r, g = g, b = b, a = a }) end

-- Named colours. They are frozen (a script cannot change them by mistake): copy one to change a part.
Color.white = frozen(255, 255, 255)
Color.black = frozen(0, 0, 0)
Color.gray = frozen(128, 128, 128)
Color.red = frozen(255, 0, 0)
Color.green = frozen(0, 255, 0)
Color.blue = frozen(0, 0, 255)
Color.yellow = frozen(255, 255, 0)
Color.cyan = frozen(0, 255, 255)
Color.magenta = frozen(255, 0, 255)
Color.orange = frozen(255, 128, 0)
-- Nothing at all: {0, 0, 0, 0}.
Color.transparent = frozen(0, 0, 0, 0)

-- A colour from a number written 0xRRGGBB: Color.fromHex(0xff8000) is orange.
function Color.fromHex(hex)
  hex = Types.truncate(hex) % 16777216
  return Types.rgb(hex // 65536, hex // 256 % 256, hex % 256)
end

-- The colour as a number 0xRRGGBB (its alpha, if it has one, is left out).
function Color.toHex(color) return color.r * 65536 + color.g * 256 + color.b end

-- A colour with alpha from a number written 0xRRGGBBAA, as in CSS: Color.rgbaFromHex(0xff000080) is half-transparent red.
function Color.rgbaFromHex(hex)
  hex = Types.truncate(hex) % 4294967296
  return Types.rgba(hex // 16777216, hex // 65536 % 256, hex // 256 % 256, hex % 256)
end

-- The colour as a number 0xRRGGBBAA (opaque if it has no alpha).
function Color.rgbaToHex(color) return Color.toHex(color) * 256 + (color.a or 255) end

-- The hex digits of "#rgb" and the like, and how many there are; nil if it is not hex
local function hexDigits(text)
  if type(text) ~= "string" then return nil end
  local digits = text:match("^%s*#?(%x+)%s*$")
  if not digits or #digits > 8 then return nil end
  return tonumber(digits, 16), #digits
end

-- Each of the lowest `count` hex digits written twice: 0xf80 -> 0xff8800
local function widen(value, count)
  local wide = 0
  for i = count - 1, 0, -1 do
    local digit = value // (16 ^ i) % 16
    wide = wide * 256 + digit * 17
  end
  return wide
end

-- Color.parse without the error: nil for what is not a colour.
function Color.tryParse(text)
  local value, count = hexDigits(text)
  if count == 3 then return Color.fromHex(widen(value, 3)) end
  if count == 6 then return Color.fromHex(value) end
  return nil
end

-- A colour from text: "#RRGGBB" or the short "#RGB" (each digit doubled, "#f80" is "#ff8800"); the '#' may be left out, the case of
-- the letters does not matter. An error for anything else.
function Color.parse(text)
  local color = Color.tryParse(text)
  if not color then error(("%q is not a colour (#RGB or #RRGGBB)"):format(tostring(text)), 2) end
  return color
end

-- Color.parseRgba without the error: nil for what is not a colour.
function Color.tryParseRgba(text)
  local value, count = hexDigits(text)
  if count == 3 then return Color.withAlpha(Color.fromHex(widen(value, 3)), 255) end
  if count == 4 then return Color.rgbaFromHex(widen(value, 4)) end
  if count == 6 then return Color.withAlpha(Color.fromHex(value), 255) end
  if count == 8 then return Color.rgbaFromHex(value) end
  return nil
end

-- A colour with alpha from text: "#RRGGBBAA", "#RRGGBB" (opaque), or the short "#RGBA" and "#RGB". An error for anything else.
function Color.parseRgba(text)
  local color = Color.tryParseRgba(text)
  if not color then error(("%q is not a colour (#RGB, #RGBA, #RRGGBB or #RRGGBBAA)"):format(tostring(text)), 2) end
  return color
end

-- A colour from its hue in degrees (0 red, 120 green, 240 blue; any number, it wraps), its saturation and its value (brightness),
-- both 0 to 1 (hsvToRgb takes them 0 to 255, as the old function did).
function Color.fromHsv(hue, saturation, value)
  saturation = Types.clamp(saturation, 0, 1)
  value = Types.clamp(value, 0, 1)
  local h = (hue % 360) / 60
  local c = value * saturation
  local x = c * (1 - math.abs(h % 2 - 1))
  local sector = math.floor(h)
  local r, g, b
  if sector == 0 then r, g, b = c, x, 0
  elseif sector == 1 then r, g, b = x, c, 0
  elseif sector == 2 then r, g, b = 0, c, x
  elseif sector == 3 then r, g, b = 0, x, c
  elseif sector == 4 then r, g, b = x, 0, c
  else r, g, b = c, 0, x end
  local m = value - c
  return Types.rgb(toByte((r + m) * 255), toByte((g + m) * 255), toByte((b + m) * 255))
end

local function mix(a, b, t) return toByte(a + (b - a) * t) end

-- The colour `t` of the way from `a` to `b` (0 is a, 1 is b; held to 0 to 1). If either has an alpha, so does the result (a colour
-- without one counts as opaque).
function Color.lerp(a, b, t)
  t = Types.clamp(t, 0, 1)
  local result = Types.rgb(mix(a.r, b.r, t), mix(a.g, b.g, t), mix(a.b, b.b, t))
  if a.a ~= nil or b.a ~= nil then result.a = mix(a.a or 255, b.a or 255, t) end
  return result
end

-- Each part times `factor`, held to 0 to 255 (the alpha is kept as it is): Color.scale(Color.white, 0.5) is a mid grey.
function Color.scale(color, factor)
  return { r = toByte(color.r * factor), g = toByte(color.g * factor), b = toByte(color.b * factor), a = color.a }
end

-- The colour with an alpha (0 invisible, 255 opaque): a new {r, g, b, a}.
function Color.withAlpha(color, alpha) return Types.rgba(color.r, color.g, color.b, alpha) end

-- The colour without its alpha: a new {r, g, b}.
function Color.withoutAlpha(color) return Types.rgb(color.r, color.g, color.b) end

-- "#rrggbb", or "#rrggbbaa" for a colour with an alpha.
function Color.format(color)
  if color.a ~= nil then return ("#%08x"):format(Color.rgbaToHex(color)) end
  return ("#%06x"):format(Color.toHex(color))
end

return Color
