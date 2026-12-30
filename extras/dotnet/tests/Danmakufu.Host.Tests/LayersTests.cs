using System.Text.RegularExpressions;

namespace Danmakufu.Host.Tests;

public partial class LayersTests
{
    [GeneratedRegex("""builtin\("([^"]+)", "([^"]+)", (\d+)\)""")]
    private static partial Regex BuiltinLine();

    // The Luau backend's built-in names (data/game/script/stdlib/draw/layers.lua): both backends draw the engine's things in the same places
    private static List<(string Name, LayerSpace Space, int Order)> LuauBuiltins()
    {
        var dir = new DirectoryInfo(AppContext.BaseDirectory);
        while (dir is not null && !File.Exists(Path.Combine(dir.FullName, "data", "game", "script", "stdlib", "draw", "layers.lua"))) dir = dir.Parent;
        Assert.NotNull(dir);
        string source = File.ReadAllText(Path.Combine(dir.FullName, "data", "game", "script", "stdlib", "draw", "layers.lua"));
        var list = BuiltinLine().Matches(source)
            .Select(m => (m.Groups[1].Value, Enum.Parse<LayerSpace>(m.Groups[2].Value, ignoreCase: true), int.Parse(m.Groups[3].Value)))
            .ToList();
        Assert.NotEmpty(list);
        return list;
    }

    [Fact]
    public void The_built_in_names_match_the_luau_backend()
    {
        foreach (var (name, space, order) in LuauBuiltins())
        {
            Assert.True(Layers.Has(name), name);
            Assert.Equal(space, Layers.Describe(name).Space);
            Assert.Equal(space == LayerSpace.Frame && order <= 69, Layers.Describe(name).Camera);
            Assert.Equal(order, Layers.Place(name).Id);
        }
    }

    [Fact]
    public void The_hud_stays_put_and_the_rest_of_the_frame_follows_the_camera()
    {
        Assert.Equal((LayerSpace.Frame, true), Layers.Describe("bullets"));
        Assert.Equal((LayerSpace.Frame, false), Layers.Describe("hud"));
        Assert.Equal((LayerSpace.Screen, false), Layers.Describe("menu"));
        Assert.True(Layers.IsBelow("bullets", "effects"));
        Assert.False(Layers.IsBelow("enemies", "items"));
        Assert.False(Layers.IsBelow("items", "enemies"));
        Assert.Throws<ArgumentException>(() => Layers.IsBelow("backdrop", "bullets"));
    }

    [Fact]
    public void A_game_defines_its_own_names_between_others()
    {
        Layers.Define("test.bomb", above: "bullets");
        Assert.True(Layers.Has("test.bomb"));
        Assert.True(Layers.IsBelow("bullets", "test.bomb"));
        Assert.True(Layers.IsBelow("test.bomb", "effects"));
        Assert.Equal((LayerSpace.Frame, true), Layers.Describe("test.bomb"));

        Layers.Define("test.cutin", below: "hud", camera: false);
        Assert.Equal((LayerSpace.Frame, false), Layers.Describe("test.cutin"));

        Layers.Define("test.under", below: "backdrop");
        Assert.Equal(LayerSpace.Background, Layers.Describe("test.under").Space);
    }

    [Fact]
    public void Defining_again_the_same_way_does_nothing_and_another_way_is_refused()
    {
        Layers.Define("test.again", below: "items");
        Layers.Define("test.again", below: "items");
        Assert.Throws<InvalidOperationException>(() => Layers.Define("test.again", above: "items"));
        Assert.Throws<InvalidOperationException>(() => Layers.Define("hud", above: "bullets"));
    }

    [Fact]
    public void Names_scripts_defined_go_when_the_last_script_is_unloaded()
    {
        var engineNames = LuauBuiltins().Select(builtin => builtin.Name).Append(IceMountainBackground.SpellLayer).ToList();
        var places = engineNames.Select(name => Layers.Resolve(name)).ToList();

        Layers.Define("test.moved", above: "bullets");
        HostEntry.ForgetScripts(); // what the engine calls then
        Assert.False(Layers.Has("test.moved"));

        // The next run may place the name another way (an edited script, another game)
        Layers.Define("test.moved", above: "effects", camera: false);
        Assert.True(Layers.IsBelow("effects", "test.moved"));
        Assert.Equal((LayerSpace.Frame, false), Layers.Describe("test.moved"));

        HostEntry.ForgetScripts();
        Assert.Equal(places, engineNames.Select(name => Layers.Resolve(name)));
    }

    [Fact]
    public void There_is_always_room_next_to_a_name()
    {
        for (int i = 0; i < 300; i++) Layers.Define($"test.many{i}", above: "bullets");
        Assert.True(Layers.IsBelow("bullets", "test.many299"));
        for (int i = 1; i < 300; i++) Assert.True(Layers.IsBelow($"test.many{i}", $"test.many{i - 1}"));
        Assert.True(Layers.IsBelow("test.many0", "effects"));

        // Right after one another, and above the top
        Layers.Define("test.squeezed", above: "menu");
        Assert.True(Layers.IsBelow("menu", "test.squeezed"));
        Assert.True(Layers.IsBelow("test.squeezed", "menu.highlight"));
        Layers.Define("test.top", above: "transition");
        Assert.True(Layers.IsBelow("transition", "test.top"));
        HostEntry.ForgetScripts();
    }

    [Fact]
    public void The_ice_mountain_spell_layer_is_there_before_the_background_runs()
    {
        Layers.Define(IceMountainBackground.SpellLayer, above: "background"); // as the Luau one does: nothing new
        Layers.Define("test.shadow", above: IceMountainBackground.SpellLayer);
        Assert.True(Layers.IsBelow("background", IceMountainBackground.SpellLayer));
        Assert.True(Layers.IsBelow(IceMountainBackground.SpellLayer, "test.shadow"));
        Assert.True(Layers.IsBelow("test.shadow", "background.top"));
        HostEntry.ForgetScripts();
    }

    [Fact]
    public void Bad_definitions_are_refused()
    {
        Assert.Throws<ArgumentException>(() => Layers.Describe("nowhere"));
        Assert.Throws<ArgumentException>(() => Layers.Define("test.both", above: "bullets", below: "effects"));
        Assert.Throws<ArgumentException>(() => Layers.Define("test.neither"));
        Assert.Throws<ArgumentException>(() => Layers.Define("test.screencam", above: "menu", camera: true));
    }

    [Fact]
    public void Ranges_cover_names_spans_and_spaces()
    {
        Assert.Equal((RenderLayer.World, 50, 50), Layers.Resolve("bullets"));
        Assert.Equal((RenderLayer.World, 20, 28), Layers.Resolve(LayerRange.Between("background", "background.top")));
        Assert.Equal((RenderLayer.World, 30, Layers.OpenEnd), Layers.Resolve(LayerRange.Between("player", null)));
        Assert.Equal((RenderLayer.Stage, 0, Layers.OpenEnd), Layers.Resolve(LayerRange.All(LayerSpace.Screen)));
        Assert.Throws<ArgumentException>(() => Layers.Resolve(LayerRange.Between("effects", "bullets")));
        Assert.Throws<ArgumentException>(() => Layers.Resolve(LayerRange.Between("backdrop", "bullets")));
    }
}
