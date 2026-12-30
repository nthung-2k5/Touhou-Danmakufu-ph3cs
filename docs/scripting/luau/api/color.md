# @std/core/color

<!-- Written by tools/gen_bindings.py from the typed stubs in data/game/types/std - do not edit by hand; edit the stubs. -->

[Luau API reference](README.md)

`require("@std/core/color")`

Colours as the old language handled them: packed ARGB integers (0xAARRGGBB), and conversions between RGB, HSV and the packed
form. A channel is a byte: a value outside 0-255 wraps round, as the original's cast to a byte does.

Also colour tables, as the C# Rgb and Rgba have them: named colours (Color.red ...), hex (Color.parse("#ff8000")), HSV 0 to 1
(Color.fromHsv), Color.lerp, Color.scale and Color.withAlpha.

```lua
sprite.color = Color.parse("#FF8040")
sprite.color = Color.lerp(Color.white, Color.red, 0.5)
local packed = Color.argbToHex(255, 255, 128, 64)   -- 0xFFFF8040
```

Errors: Color.parse and Color.parseRgba raise an error for text that is not a colour; the try forms return nil.

## Functions

- `Color.argbToHex(a: number | { number }, r: number?, g: number?, b: number?): number` - ColorARGBToHex: the packed colour of four channels, or of a list {a, r, g, b} (missing channels are 255).
- `Color.hexToArgb(hex: number, control: number?): { number }` - ColorHexToARGB: the channels of a packed colour as the list {a, r, g, b}. `control` (optional) picks other channels and orders them: two bits for how many channels to give minus one (bits 8-9), then four two-bit channel numbers (0 = a, 1 = r, 2 = g, 3 = b), first channel in the top bits. The default, 0x31b, is the four channels in order.
- `Color.rgbToHsv(red: number, green: number, blue: number): Hsv` - ColorRGBtoHSV
- `Color.hexToHsv(hex: number): Hsv` - ColorHexRGBtoHSV: the same for a packed colour.
- `Color.hsvToRgb(hue: number, saturation: number, value: number): Types.Rgb` - ColorHSVtoRGB: hue in degrees (any number, it wraps), saturation and value 0-255.
- `Color.hsvToHex(hue: number, saturation: number, value: number): number` - ColorHSVtoHexRGB: the same as a packed colour with no alpha (0x00RRGGBB; argbToHex adds one).
- `Color.fromHex(hex: number): Types.Rgb` - A colour from a number written 0xRRGGBB: Color.fromHex(0xff8000) is orange.
- `Color.toHex(color: Types.Rgb): number` - The colour as a number 0xRRGGBB (an alpha is left out).
- `Color.rgbaFromHex(hex: number): Types.Rgba` - A colour with alpha from a number written 0xRRGGBBAA, as in CSS: Color.rgbaFromHex(0xff000080) is half-transparent red.
- `Color.rgbaToHex(color: Types.Rgb): number` - The colour as a number 0xRRGGBBAA (opaque if it has no alpha).
- `Color.parse(text: string): Types.Rgb` - A colour from text: "#RRGGBB" or the short "#RGB" ("#f80" is "#ff8800"); the '#' may be left out, the case does not matter. An error for anything else.
- `Color.tryParse(text: string?): Types.Rgb?` - Color.parse without the error: nil for what is not a colour.
- `Color.parseRgba(text: string): Types.Rgba` - A colour with alpha from text: "#RRGGBBAA", "#RRGGBB" (opaque), or the short "#RGBA" and "#RGB". An error for anything else.
- `Color.tryParseRgba(text: string?): Types.Rgba?` - Color.parseRgba without the error: nil for what is not a colour.
- `Color.fromHsv(hue: number, saturation: number, value: number): Types.Rgb` - A colour from its hue in degrees (0 red, 120 green, 240 blue; it wraps), its saturation and its value, both 0 to 1 (hsvToRgb takes them 0 to 255).
- `Color.lerp(a: Types.Rgb, b: Types.Rgb, t: number): Types.Rgb` - The colour `t` of the way from `a` to `b` (0 is a, 1 is b; held to 0 to 1). If either has an alpha, so does the result (none counts as opaque).
- `Color.scale(color: Types.Rgb, factor: number): Types.Rgb` - Each part times `factor`, held to 0 to 255 (an alpha is kept): Color.scale(Color.white, 0.5) is a mid grey.
- `Color.withAlpha(color: Types.Rgb, alpha: number): Types.Rgba` - The colour with an alpha (0 invisible, 255 opaque): a new table.
- `Color.withoutAlpha(color: Types.Rgb): Types.Rgb` - The colour without its alpha: a new table.
- `Color.format(color: Types.Rgb): string` - "#rrggbb", or "#rrggbbaa" for a colour with an alpha.

## Type `Hsv`

| field | type | |
| --- | --- | --- |
| `h` | `number` | 0-359, in degrees. |
| `s` | `number` | 0-255 |
| `v` | `number` | 0-255 |
