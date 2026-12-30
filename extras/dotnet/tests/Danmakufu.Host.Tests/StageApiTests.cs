using System.Text.RegularExpressions;

namespace Danmakufu.Host.Tests;

/// <summary>The parts of the stage API that need no engine. What does is checked in the running game.</summary>
public class StageApiTests
{
    private static string Pattern(int fps, int frames)
    {
        var slow = new SlowMotion(fps);
        return string.Concat(Enumerable.Range(0, frames).Select(_ => slow.NextFrameIsSkipped() ? '.' : 'R'));
    }

    [Theory]
    [InlineData(30, ".R.R.R.R")]
    [InlineData(20, "..R..R..R")]
    [InlineData(45, ".RRR.RRR")]
    public void A_slowed_stage_runs_its_share_of_the_frames_evenly(int fps, string pattern) =>
        Assert.Equal(pattern, Pattern(fps, pattern.Length));

    [Theory]
    [InlineData(1)]
    [InlineData(7)]
    [InlineData(59)]
    public void It_runs_exactly_fps_frames_in_every_60(int fps) => Assert.Equal(fps * 3, Pattern(fps, 180).Count(c => c == 'R'));

    // The numbers of the keys and buttons are the engine's, which the Luau library names too: the two must say the same
    [Theory]
    [InlineData(typeof(Key), "Key")]
    [InlineData(typeof(GamepadButton), "GamepadButton")]
    [InlineData(typeof(MouseButton), "MouseButton")]
    [InlineData(typeof(TextureFilter), "TextureFilter")]
    public void An_enum_has_the_numbers_of_the_luau_table(Type type, string table)
    {
        string directory = AppContext.BaseDirectory;
        while (!File.Exists(Path.Combine(directory, "data", "game", "script", "stdlib", "core", "enums.lua")))
            directory = Path.GetDirectoryName(directory) ?? throw new FileNotFoundException("enums.lua is not above the test");

        string lua = File.ReadAllText(Path.Combine(directory, "data", "game", "script", "stdlib", "core", "enums.lua"));
        Match body = Regex.Match(lua, $@"^Enums\.{table} = \{{(.*?)\}}", RegexOptions.Singleline | RegexOptions.Multiline);
        Assert.True(body.Success, table);

        Dictionary<string, int> expected = Regex.Matches(body.Groups[1].Value, @"(\w+) = (-?\d+)")
            .ToDictionary(m => m.Groups[1].Value, m => int.Parse(m.Groups[2].Value));
        Dictionary<string, int> actual = Enum.GetNames(type)
            .ToDictionary(name => name == "Equal" ? "Equals" : name, name => Convert.ToInt32(Enum.Parse(type, name)));
        if (!expected.ContainsKey("None")) actual.Remove("None"); // C#'s own word for "no key"

        Assert.Equal(expected.OrderBy(p => p.Key), actual.OrderBy(p => p.Key));
    }
}
