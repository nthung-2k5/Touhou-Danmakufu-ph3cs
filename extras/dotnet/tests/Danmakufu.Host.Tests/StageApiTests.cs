using System.Text.RegularExpressions;

namespace Danmakufu.Host.Tests;

/// <summary>The parts of the stage API that need no engine. What does is checked in the running game.</summary>
public class StageApiTests
{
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
