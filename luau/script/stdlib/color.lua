-- Colours as the old language handled them: packed ARGB integers (0xAARRGGBB), and conversions between RGB, HSV and the packed
-- form. A channel is a byte: a value outside 0-255 wraps round, as the original's cast to a byte does.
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

return Color
