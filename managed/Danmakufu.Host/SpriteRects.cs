namespace Danmakufu.Host;

/// <summary>The rectangles the engine draws a sprite with now, also when the script set none (the engine's SpriteRects).</summary>
internal readonly record struct SpriteRects(RectF Source, RectF Destination)
{
    internal static unsafe SpriteRects Read(int handle)
    {
        double* v = stackalloc double[8]; // x, y, width and height of the source, then of the destination
        if (Dnh_Sprite_GetRects(handle, v) == 0) return default;
        return new SpriteRects(
            new RectF((float)v[0], (float)v[1], (float)v[2], (float)v[3]), new RectF((float)v[4], (float)v[5], (float)v[6], (float)v[7]));
    }
}
