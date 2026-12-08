using Danmakufu.Host;

namespace Danmakufu.Host.Tests;

public class LayersTests
{
    [Fact]
    public void The_engine_names_the_original_priorities()
    {
        Assert.Equal((RenderLayer.World, 30), Layers.Get("player"));
        Assert.Equal((RenderLayer.World, 50), Layers.Get("bullets"));
        Assert.Equal((RenderLayer.World, 60), Layers.Get("effects"));
    }

    [Fact]
    public void A_game_defines_its_own_names()
    {
        Layers.Define("test.bomb", RenderLayer.Background, 25);
        Assert.True(Layers.Has("test.bomb"));
        Assert.Equal((RenderLayer.Background, 25), Layers.Get("test.bomb"));
    }

    [Fact]
    public void Unknown_names_and_bad_priorities_are_refused()
    {
        Assert.Throws<ArgumentException>(() => Layers.Get("nowhere"));
        Assert.Throws<ArgumentOutOfRangeException>(() => Layers.Define("x", RenderLayer.World, 101));
    }
}
