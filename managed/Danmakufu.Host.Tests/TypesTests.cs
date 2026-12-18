using System.Numerics;
using Danmakufu.Host;

namespace Danmakufu.Host.Tests;

public class TypesTests
{
    [Theory]
    [InlineData("#ff8000", 255, 128, 0)]
    [InlineData("FF8000", 255, 128, 0)]
    [InlineData("#f80", 255, 136, 0)]
    [InlineData("  #000000 ", 0, 0, 0)]
    public void Rgb_parses_hex(string text, int r, int g, int b) => Assert.Equal(new Rgb((byte)r, (byte)g, (byte)b), Rgb.Parse(text));

    [Theory]
    [InlineData("")]
    [InlineData("#")]
    [InlineData("#ff80")]
    [InlineData("#ff800080")] // alpha is Rgba's
    [InlineData("#gg0000")]
    [InlineData(null)]
    public void Rgb_refuses_what_is_not_a_colour(string? text)
    {
        Assert.False(Rgb.TryParse(text, out _));
        if (text is not null) Assert.Throws<FormatException>(() => Rgb.Parse(text));
    }

    [Fact]
    public void Rgb_hex_goes_both_ways()
    {
        Assert.Equal(Rgb.Orange, Rgb.FromHex(0xff8000));
        Assert.Equal(0xff8000u, Rgb.Orange.ToHex());
        Assert.Equal("#ff8000", Rgb.Orange.ToString());
    }

    [Theory]
    [InlineData(0, 255, 0, 0)]
    [InlineData(120, 0, 255, 0)]
    [InlineData(240, 0, 0, 255)]
    [InlineData(60, 255, 255, 0)]
    [InlineData(360, 255, 0, 0)]  // wraps
    [InlineData(-120, 0, 0, 255)] // negative too
    public void Rgb_from_hsv_follows_the_hue(float hue, int r, int g, int b) =>
        Assert.Equal(new Rgb((byte)r, (byte)g, (byte)b), Rgb.FromHsv(hue, 1, 1));

    [Fact]
    public void Rgb_from_hsv_without_saturation_is_grey()
    {
        Assert.Equal(new Rgb(128, 128, 128), Rgb.FromHsv(200, 0, 0.5f));
        Assert.Equal(Rgb.Black, Rgb.FromHsv(30, 1, 0));
    }

    [Fact]
    public void Rgb_lerp_and_scale()
    {
        Assert.Equal(Rgb.White, Rgb.Lerp(Rgb.White, Rgb.Black, 0));
        Assert.Equal(Rgb.Black, Rgb.Lerp(Rgb.White, Rgb.Black, 1));
        Assert.Equal(new Rgb(128, 128, 128), Rgb.Lerp(Rgb.White, Rgb.Black, 0.5f));
        Assert.Equal(Rgb.Black, Rgb.Lerp(Rgb.White, Rgb.Black, 7)); // held to 1

        Assert.Equal(new Rgb(128, 128, 128), Rgb.White * 0.5f);
        Assert.Equal(Rgb.White, new Rgb(200, 200, 200) * 2); // held to 255
    }

    [Fact]
    public void Scalar_constructors_set_every_part()
    {
        Assert.Equal(new Rgb(128, 128, 128), new Rgb(128));
        Assert.Equal(Rgba.Transparent, new Rgba(0));
        Assert.Equal(Rgba.White, new Rgba(255));
        Assert.Equal(new Rgba(128, 128, 128, 255), new Rgba(new Rgb(128)));
    }

    [Fact]
    public void Tuples_and_rgb_convert()
    {
        Rgb color = (255, 128, 0);
        Assert.Equal(Rgb.Orange, color);

        Rgba opaque = Rgb.Red;
        Assert.Equal(new Rgba(255, 0, 0, 255), opaque);
        Rgba half = (255, 255, 255, 128);
        Assert.Equal(Rgba.White.WithAlpha(128), half);
        Assert.Equal(Rgb.White, half.Rgb);
        Assert.Equal(new Rgba(0, 0, 255, 64), Rgb.Blue.WithAlpha(64));
    }

    [Theory]
    [InlineData("#ff000080", 255, 0, 0, 128)]
    [InlineData("#ff0000", 255, 0, 0, 255)]
    [InlineData("#f008", 255, 0, 0, 136)]
    [InlineData("f00", 255, 0, 0, 255)]
    public void Rgba_parses_hex(string text, int r, int g, int b, int a) =>
        Assert.Equal(new Rgba((byte)r, (byte)g, (byte)b, (byte)a), Rgba.Parse(text));

    [Fact]
    public void Rgba_hex_is_rrggbbaa_and_the_engine_packing_is_unchanged()
    {
        var color = new Rgba(0x11, 0x22, 0x33, 0x44);
        Assert.Equal(color, Rgba.FromHex(0x11223344));
        Assert.Equal(0x11223344u, color.ToHex());
        Assert.Equal("#11223344", color.ToString());
        Assert.Equal(0x44112233u, color.ToArgb());
        Assert.Equal(color, Rgba.FromArgb(0x44112233));
        Assert.Equal(new Rgba(128, 128, 128, 128), Rgba.Lerp(Rgba.White, Rgba.Transparent, 0.5f));
    }

    [Fact]
    public void Rect_edges_and_points()
    {
        var rect = new RectF(10, 20, 100, 50);
        Assert.Equal((10f, 20f, 110f, 70f), (rect.Left, rect.Top, rect.Right, rect.Bottom));
        Assert.Equal(new Vector2(60, 45), rect.Center);
        Assert.Equal(new Vector2(10, 20), rect.Position);
        Assert.Equal(new Vector2(100, 50), rect.Size);
        Assert.Equal(rect, RectF.FromLTRB(10, 20, 110, 70));

        Assert.True(rect.Contains(10, 20));
        Assert.False(rect.Contains(110, 70)); // right and bottom edges are outside
        Assert.True(rect.Contains(new Vector2(60, 45)));
    }

    [Fact]
    public void Rect_builders()
    {
        Assert.Equal(new RectF(0, 0, 640, 480), RectF.FromSize(640, 480));
        Assert.Equal(new RectF(-32, -16, 64, 32), RectF.Centered(64, 32));
        Assert.Equal(new RectF(68, 84, 64, 32), RectF.FromCenter(new Vector2(100, 100), 64, 32));
    }

    [Fact]
    public void Rect_moves_grows_and_overlaps()
    {
        var rect = RectF.FromSize(10, 10);
        Assert.Equal(new RectF(5, 7, 10, 10), rect.Offset(5, 7));
        Assert.Equal(new RectF(5, 7, 10, 10), rect.Offset(new Vector2(5, 7)));
        Assert.Equal(new RectF(-2, -2, 14, 14), rect.Inflate(2));
        Assert.Equal(new RectF(-1, -3, 12, 16), rect.Inflate(1, 3));
        Assert.Equal(new RectF(0, 0, 20, 20), rect.Scale(2));

        Assert.True(rect.Intersects(new RectF(5, 5, 10, 10)));
        Assert.False(rect.Intersects(new RectF(10, 0, 10, 10))); // touching is not overlapping
    }

    [Fact]
    public void Default_layer_names_are_the_built_in_ones()
    {
        var names = typeof(Layers.Default).GetFields().Select(f => (string)f.GetRawConstantValue()!).ToList();
        Assert.Equal(18, names.Count);
        foreach (string name in names) Assert.True(Layers.Has(name), name);
        Assert.Equal(LayerSpace.Screen, Layers.Describe(Layers.Default.Overlay).Space);
        Assert.Equal(LayerSpace.Background, Layers.Describe(Layers.Default.Backdrop).Space);
        Assert.Equal(LayerSpace.Frame, Layers.Describe(Layers.Default.Bullets).Space);
    }
}
