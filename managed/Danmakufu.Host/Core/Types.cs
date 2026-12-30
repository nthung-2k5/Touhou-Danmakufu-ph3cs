using System.Globalization;
using System.Numerics;

namespace Danmakufu.Host;

/// <summary>
/// A colour without alpha, each part 0 to 255 (opacity is set apart, by an <c>Alpha</c>). A tuple works where one is wanted,
/// <c>sprite.Color = (255, 128, 0);</c>, and so do the named colours, hex and HSV:
/// <code>
/// sprite.Color = Rgb.Red;
/// sprite.Color = Rgb.Parse("#ff8000");
/// sprite.Color = Rgb.FromHsv(frame * 4, 1, 1);         // a rainbow, one turn every 90 frames
/// sprite.Color = Rgb.Lerp(Rgb.White, Rgb.Red, 0.25f);  // a quarter of the way from white to red
/// </code>
/// </summary>
/// <param name="R">Red.</param>
/// <param name="G">Green.</param>
/// <param name="B">Blue.</param>
public readonly record struct Rgb(byte R, byte G, byte B)
{
    /// <summary>A grey: every part <paramref name="value"/> (<c>new Rgb(128)</c> is 128, 128, 128).</summary>
    public Rgb(byte value) : this(value, value, value) { }

    /// <summary>255, 255, 255: the picture's own colours, unchanged.</summary>
    public static Rgb White => new(255, 255, 255);
    /// <summary>0, 0, 0.</summary>
    public static Rgb Black => new(0, 0, 0);
    /// <summary>128, 128, 128.</summary>
    public static Rgb Gray => new(128, 128, 128);
    /// <summary>255, 0, 0.</summary>
    public static Rgb Red => new(255, 0, 0);
    /// <summary>0, 255, 0.</summary>
    public static Rgb Green => new(0, 255, 0);
    /// <summary>0, 0, 255.</summary>
    public static Rgb Blue => new(0, 0, 255);
    /// <summary>255, 255, 0.</summary>
    public static Rgb Yellow => new(255, 255, 0);
    /// <summary>0, 255, 255.</summary>
    public static Rgb Cyan => new(0, 255, 255);
    /// <summary>255, 0, 255.</summary>
    public static Rgb Magenta => new(255, 0, 255);
    /// <summary>255, 128, 0.</summary>
    public static Rgb Orange => new(255, 128, 0);

    /// <summary>A colour from a number written 0xRRGGBB: <c>Rgb.FromHex(0xff8000)</c> is orange. Bits above the lowest 24 are ignored.</summary>
    public static Rgb FromHex(uint rgb) => new((byte)(rgb >> 16), (byte)(rgb >> 8), (byte)rgb);

    /// <summary>The colour as a number 0xRRGGBB (<see cref="FromHex"/> the other way).</summary>
    public uint ToHex() => (uint)(R << 16 | G << 8 | B);

    /// <summary>
    /// A colour from text: "#RRGGBB" or the short "#RGB" (each digit doubled, "#f80" is "#ff8800"); the '#' may be left out, the case
    /// of the letters does not matter. Throws <see cref="FormatException"/> for anything else.
    /// </summary>
    /// <exception cref="FormatException"><paramref name="hex"/> is not a colour.</exception>
    public static Rgb Parse(string hex) =>
        TryParse(hex, out Rgb color) ? color : throw new FormatException($"\"{hex}\" is not a colour (#RGB or #RRGGBB).");

    /// <summary><see cref="Parse"/>, false instead of an exception.</summary>
    public static bool TryParse(string? hex, out Rgb color)
    {
        color = default;
        if (!Hex.TryParse(hex, out uint value, out int digits) || digits is not (3 or 6)) return false;
        color = digits == 3 ? FromHex(Hex.Widen(value, 3)) : FromHex(value);
        return true;
    }

    /// <summary>
    /// ColorHSVtoRGB: a colour from its hue in degrees (0 red, 120 green, 240 blue; any number, it wraps), its saturation and its
    /// value (brightness), both 0 to 1 (the old function took them 0 to 255).
    /// </summary>
    public static Rgb FromHsv(float hue, float saturation, float value)
    {
        saturation = Math.Clamp(saturation, 0, 1);
        value = Math.Clamp(value, 0, 1);
        float h = ((hue % 360) + 360) % 360 / 60;
        float c = value * saturation;
        float x = c * (1 - Math.Abs(h % 2 - 1));
        (float r, float g, float b) = (int)h switch
        {
            0 => (c, x, 0f),
            1 => (x, c, 0f),
            2 => (0f, c, x),
            3 => (0f, x, c),
            4 => (x, 0f, c),
            _ => (c, 0f, x),
        };
        float m = value - c;
        return new(ToByte((r + m) * 255), ToByte((g + m) * 255), ToByte((b + m) * 255));
    }

    /// <summary>The colour <paramref name="t"/> of the way from <paramref name="a"/> to <paramref name="b"/> (0 is a, 1 is b; held to 0 to 1).</summary>
    public static Rgb Lerp(Rgb a, Rgb b, float t)
    {
        t = Math.Clamp(t, 0, 1);
        return new(Mix(a.R, b.R, t), Mix(a.G, b.G, t), Mix(a.B, b.B, t));
    }

    /// <summary>Each part times <paramref name="factor"/>, held to 0 to 255: <c>Rgb.White * 0.5f</c> is a mid grey (dims a sprite to half).</summary>
    public static Rgb operator *(Rgb color, float factor) =>
        new(ToByte(color.R * factor), ToByte(color.G * factor), ToByte(color.B * factor));

    /// <summary>This colour with an alpha (0 invisible, 255 opaque).</summary>
    public Rgba WithAlpha(byte alpha) => new(R, G, B, alpha);

    /// <summary>A tuple as a colour: <c>sprite.Color = (255, 128, 0);</c></summary>
    public static implicit operator Rgb((byte R, byte G, byte B) color) => new(color.R, color.G, color.B);

    /// <summary>"#RRGGBB".</summary>
    public override string ToString() => $"#{ToHex():x6}";

    internal static byte Mix(byte a, byte b, float t) => ToByte(a + (b - a) * t);

    internal static byte ToByte(float value) => (byte)Math.Clamp(MathF.Round(value), 0, 255);
}

/// <summary>
/// A colour with alpha, each part 0 to 255 (for example <see cref="Text.VertexColor"/>). An <see cref="Rgb"/> or a tuple works where one
/// is wanted (an <see cref="Rgb"/> is opaque): <c>text.VertexColor = Rgb.Red;</c>, <c>text.VertexColor = (255, 255, 255, 128);</c>.
/// </summary>
/// <param name="R">Red.</param>
/// <param name="G">Green.</param>
/// <param name="B">Blue.</param>
/// <param name="A">Alpha: 0 invisible, 255 opaque.</param>
public readonly record struct Rgba(byte R, byte G, byte B, byte A)
{
    /// <summary>
    /// Every part, alpha included, <paramref name="value"/>: <c>new Rgba(0)</c> is <see cref="Transparent"/>, <c>new Rgba(255)</c> is
    /// <see cref="White"/>. For an opaque grey, <c>new Rgba(new Rgb(128))</c>.
    /// </summary>
    public Rgba(byte value) : this(value, value, value, value) { }

    /// <summary><paramref name="color"/> with the alpha <paramref name="alpha"/> (opaque if left out).</summary>
    public Rgba(Rgb color, byte alpha = 255) : this(color.R, color.G, color.B, alpha) { }

    /// <summary>Opaque white.</summary>
    public static Rgba White => new(255, 255, 255, 255);
    /// <summary>Opaque black.</summary>
    public static Rgba Black => new(0, 0, 0, 255);
    /// <summary>Nothing at all: 0, 0, 0, 0.</summary>
    public static Rgba Transparent => new(0, 0, 0, 0);

    /// <summary>The colour without its alpha.</summary>
    public Rgb Rgb => new(R, G, B);

    /// <summary>This colour with another alpha.</summary>
    public Rgba WithAlpha(byte alpha) => this with { A = alpha };

    /// <summary>A colour from a number written 0xRRGGBBAA, as in CSS: <c>Rgba.FromHex(0xff000080)</c> is half-transparent red.</summary>
    public static Rgba FromHex(uint rgba) => new((byte)(rgba >> 24), (byte)(rgba >> 16), (byte)(rgba >> 8), (byte)rgba);

    /// <summary>The colour as a number 0xRRGGBBAA (<see cref="FromHex"/> the other way).</summary>
    public uint ToHex() => (uint)(R << 24 | G << 16 | B << 8 | A);

    /// <summary>
    /// A colour from text: "#RRGGBBAA", "#RRGGBB" (opaque), or the short "#RGBA" and "#RGB"; the '#' may be left out, the case of the
    /// letters does not matter. Throws <see cref="FormatException"/> for anything else.
    /// </summary>
    /// <exception cref="FormatException"><paramref name="hex"/> is not a colour.</exception>
    public static Rgba Parse(string hex) =>
        TryParse(hex, out Rgba color) ? color : throw new FormatException($"\"{hex}\" is not a colour (#RGB, #RGBA, #RRGGBB or #RRGGBBAA).");

    /// <summary><see cref="Parse"/>, false instead of an exception.</summary>
    public static bool TryParse(string? hex, out Rgba color)
    {
        color = default;
        if (!Hex.TryParse(hex, out uint value, out int digits)) return false;
        switch (digits)
        {
            case 3: color = new(Rgb.FromHex(Hex.Widen(value, 3))); return true;
            case 4: color = FromHex(Hex.Widen(value, 4)); return true;
            case 6: color = new(Rgb.FromHex(value)); return true;
            case 8: color = FromHex(value); return true;
            default: return false;
        }
    }

    /// <summary>The colour <paramref name="t"/> of the way from <paramref name="a"/> to <paramref name="b"/>, alpha too (held to 0 to 1).</summary>
    public static Rgba Lerp(Rgba a, Rgba b, float t)
    {
        t = Math.Clamp(t, 0, 1);
        return new(Rgb.Mix(a.R, b.R, t), Rgb.Mix(a.G, b.G, t), Rgb.Mix(a.B, b.B, t), Rgb.Mix(a.A, b.A, t));
    }

    /// <summary>An <see cref="Rgb"/> as an opaque colour.</summary>
    public static implicit operator Rgba(Rgb color) => new(color);

    /// <summary>A tuple as a colour: <c>(255, 255, 255, 128)</c>.</summary>
    public static implicit operator Rgba((byte R, byte G, byte B, byte A) color) => new(color.R, color.G, color.B, color.A);

    /// <summary>"#RRGGBBAA".</summary>
    public override string ToString() => $"#{ToHex():x8}";

    // The engine's packed colour: 0xAARRGGBB (D3DCOLOR)
    internal uint ToArgb() => (uint)(A << 24 | R << 16 | G << 8 | B);

    internal static Rgba FromArgb(uint argb) => new((byte)(argb >> 16), (byte)(argb >> 8), (byte)argb, (byte)(argb >> 24));
}

// "#rgb" and the like, for Rgb and Rgba
file static class Hex
{
    public static bool TryParse(string? text, out uint value, out int digits)
    {
        value = 0;
        digits = 0;
        if (text is null) return false;
        ReadOnlySpan<char> span = text.AsSpan().Trim();
        if (span.StartsWith("#")) span = span[1..];
        digits = span.Length;
        return digits is > 0 and <= 8 && uint.TryParse(span, NumberStyles.AllowHexSpecifier, CultureInfo.InvariantCulture, out value);
    }

    // Each of the lowest `digits` hex digits written twice: 0xf80 -> 0xff8800
    public static uint Widen(uint value, int digits)
    {
        uint wide = 0;
        for (int i = digits - 1; i >= 0; i--)
        {
            uint d = (value >> (i * 4)) & 0xf;
            wide = (wide << 8) | (d << 4) | d;
        }
        return wide;
    }
}

// Our own type rather than System.Drawing.RectangleF, which needs System.Drawing.Common (Windows-only historically).
/// <summary>
/// A rectangle by its top-left corner and size, in pixels. The old functions took left, top, right, bottom: <see cref="FromLTRB"/>.
/// <code>
/// sprite.DestRect = RectF.Centered(64, 64);              // -32, -32, 64, 64: the picture centred on the object's position
/// sprite.DestRect = GameSystem.ScreenRect;               // the whole screen (on a full-window layer such as "overlay")
/// sprite.SourceRect = RectF.FromSize(32, 32).Offset(32 * frameIndex, 0);   // one frame of a strip
/// </code>
/// </summary>
/// <param name="X">Left edge.</param>
/// <param name="Y">Top edge.</param>
/// <param name="Width">Width.</param>
/// <param name="Height">Height.</param>
/// <example>
/// <code>
/// var cell = new RectF(64, 0, 32, 48);   // x, y, width and height, not right and bottom
/// </code>
/// </example>
public readonly record struct RectF(float X, float Y, float Width, float Height)
{
    /// <summary>The old script API's rect convention: left, top, right, bottom (the new one is x, y, width, height).</summary>
    public static RectF FromLTRB(float left, float top, float right, float bottom) => new(left, top, right - left, bottom - top);

    /// <summary>0, 0, <paramref name="width"/>, <paramref name="height"/>: from the origin, right and down.</summary>
    public static RectF FromSize(float width, float height) => new(0, 0, width, height);

    /// <summary>
    /// A rectangle of that size centred on the origin: -width/2, -height/2, width, height. As a sprite's <c>DestRect</c> it centres
    /// the picture on the object's position.
    /// </summary>
    public static RectF Centered(float width, float height) => new(-width / 2, -height / 2, width, height);

    /// <summary>A rectangle of that size centred on <paramref name="center"/>.</summary>
    public static RectF FromCenter(Vector2 center, float width, float height) => new(center.X - width / 2, center.Y - height / 2, width, height);

    /// <summary>The left edge (<see cref="X"/>).</summary>
    public float Left => X;
    /// <summary>The top edge (<see cref="Y"/>).</summary>
    public float Top => Y;
    /// <summary>The right edge: X + Width.</summary>
    public float Right => X + Width;
    /// <summary>The bottom edge: Y + Height.</summary>
    public float Bottom => Y + Height;

    /// <summary>The top-left corner.</summary>
    public Vector2 Position => new(X, Y);
    /// <summary>Width and height.</summary>
    public Vector2 Size => new(Width, Height);
    /// <summary>The middle of the rectangle.</summary>
    public Vector2 Center => new(X + Width / 2, Y + Height / 2);

    /// <summary>True if the point is inside (the left and top edges count, the right and bottom ones do not).</summary>
    public bool Contains(float x, float y) => x >= Left && x < Right && y >= Top && y < Bottom;

    /// <summary>True if the point is inside (the left and top edges count, the right and bottom ones do not).</summary>
    public bool Contains(Vector2 point) => Contains(point.X, point.Y);

    /// <summary>True if the two rectangles overlap (touching edges do not).</summary>
    public bool Intersects(RectF other) => other.Left < Right && Left < other.Right && other.Top < Bottom && Top < other.Bottom;

    /// <summary>The same rectangle moved by <paramref name="dx"/>, <paramref name="dy"/>.</summary>
    public RectF Offset(float dx, float dy) => this with { X = X + dx, Y = Y + dy };

    /// <summary>The same rectangle moved by <paramref name="delta"/>.</summary>
    public RectF Offset(Vector2 delta) => Offset(delta.X, delta.Y);

    /// <summary>Larger by <paramref name="amount"/> on every side (smaller if negative), around the same centre.</summary>
    public RectF Inflate(float amount) => Inflate(amount, amount);

    /// <summary>Larger by <paramref name="dx"/> on the left and right and <paramref name="dy"/> on the top and bottom.</summary>
    public RectF Inflate(float dx, float dy) => new(X - dx, Y - dy, Width + 2 * dx, Height + 2 * dy);

    /// <summary>Position and size times <paramref name="factor"/> (as a texture's rectangles are when the picture is drawn larger).</summary>
    public RectF Scale(float factor) => new(X * factor, Y * factor, Width * factor, Height * factor);
}
