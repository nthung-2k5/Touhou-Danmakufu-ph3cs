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
