namespace Danmakufu.Host;

/// <summary>An opaque-color-channel triple (no alpha) - used by property setters that pair with a separate Alpha property, matching the native SetColor/SetAlpha split.</summary>
public readonly record struct Rgb(byte R, byte G, byte B);

/// <summary>A color+alpha quad, for the handful of native calls that take all four channels together (e.g. Text.VertexColor).</summary>
public readonly record struct Rgba(byte R, byte G, byte B, byte A)
{
    // The engine's packed colour: 0xAARRGGBB (D3DCOLOR)
    internal uint ToArgb() => (uint)(A << 24 | R << 16 | G << 8 | B);

    internal static Rgba FromArgb(uint argb) => new((byte)(argb >> 16), (byte)(argb >> 8), (byte)argb, (byte)(argb >> 24));
}

/// <summary>A float (x, y, width, height) rectangle - this project's own type rather than System.Drawing.RectangleF, which needs the System.Drawing.Common package (Windows-only support historically) and this engine is deliberately cross-platform.</summary>
public readonly record struct RectF(float X, float Y, float Width, float Height)
{
    /// <summary>The old script API's rect convention: left, top, right, bottom (the new one is x, y, width, height).</summary>
    public static RectF FromLTRB(float left, float top, float right, float bottom) => new(left, top, right - left, bottom - top);
}
