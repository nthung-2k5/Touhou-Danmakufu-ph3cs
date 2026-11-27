--!strict
-- Colours as the old language handled them: packed ARGB integers (0xAARRGGBB), and conversions between RGB, HSV and the packed
-- form. A channel is a byte: a value outside 0-255 wraps round, as the original's cast to a byte does.
local Types = require("@std/types")

export type Hsv = {
  --- 0-359, in degrees.
  h: number,
  --- 0-255
  s: number,
  --- 0-255
  v: number,
}

local Color = {}

--- ColorARGBToHex: the packed colour of four channels, or of a list {a, r, g, b} (missing channels are 255).
function Color.argbToHex(a: number | { number }, r: number?, g: number?, b: number?): number return 0 end
--- ColorHexToARGB: the channels of a packed colour as the list {a, r, g, b}. `control` (optional) picks other channels and orders them: two bits for how many channels to give minus one (bits 8-9), then four two-bit channel numbers (0 = a, 1 = r, 2 = g, 3 = b), first channel in the top bits. The default, 0x31b, is the four channels in order.
function Color.hexToArgb(hex: number, control: number?): { number } return {} end
--- ColorRGBtoHSV
function Color.rgbToHsv(red: number, green: number, blue: number): Hsv return nil :: any end
--- ColorHexRGBtoHSV: the same for a packed colour.
function Color.hexToHsv(hex: number): Hsv return nil :: any end
--- ColorHSVtoRGB: hue in degrees (any number, it wraps), saturation and value 0-255.
function Color.hsvToRgb(hue: number, saturation: number, value: number): Types.Rgb return nil :: any end
--- ColorHSVtoHexRGB: the same as a packed colour with no alpha (0x00RRGGBB; argbToHex adds one).
function Color.hsvToHex(hue: number, saturation: number, value: number): number return 0 end

return Color
