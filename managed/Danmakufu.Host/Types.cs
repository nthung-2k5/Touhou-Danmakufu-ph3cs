namespace Danmakufu.Host;

/// <summary>A colour without alpha, each part 0 to 255 (opacity is set apart, by an <c>Alpha</c>).</summary>
/// <param name="R">Red.</param>
/// <param name="G">Green.</param>
/// <param name="B">Blue.</param>
public readonly record struct Rgb(byte R, byte G, byte B);

/// <summary>A colour with alpha, each part 0 to 255 (for example <see cref="Text.VertexColor"/>).</summary>
/// <param name="R">Red.</param>
/// <param name="G">Green.</param>
/// <param name="B">Blue.</param>
/// <param name="A">Alpha: 0 invisible, 255 opaque.</param>
public readonly record struct Rgba(byte R, byte G, byte B, byte A)
{
    // The engine's packed colour: 0xAARRGGBB (D3DCOLOR)
    internal uint ToArgb() => (uint)(A << 24 | R << 16 | G << 8 | B);

    internal static Rgba FromArgb(uint argb) => new((byte)(argb >> 16), (byte)(argb >> 8), (byte)argb, (byte)(argb >> 24));
}

// Our own type rather than System.Drawing.RectangleF, which needs System.Drawing.Common (Windows-only historically).
/// <summary>A rectangle by its top-left corner and size, in pixels. The old functions took left, top, right, bottom: <see cref="FromLTRB"/>.</summary>
/// <param name="X">Left edge.</param>
/// <param name="Y">Top edge.</param>
/// <param name="Width">Width.</param>
/// <param name="Height">Height.</param>
public readonly record struct RectF(float X, float Y, float Width, float Height)
{
    /// <summary>The old script API's rect convention: left, top, right, bottom (the new one is x, y, width, height).</summary>
    public static RectF FromLTRB(float left, float top, float right, float bottom) => new(left, top, right - left, bottom - top);
}
