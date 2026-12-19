using System.Reflection;
using Danmakufu.Host;
using Microsoft.CodeAnalysis;

namespace Danmakufu.Analyzers.Tests;

// The generated properties run against the process-wide CommonData: one test at a time
[Collection("CommonData")]
public class CommonDataGeneratorTests : IDisposable
{
    public CommonDataGeneratorTests() => CommonData.ClearAll();

    public void Dispose() => CommonData.ClearAll();

    private const string Score = """
        using System.ComponentModel;
        namespace TestScript;

        [CommonDataArea("Score")]
        public static partial class ScoreData
        {
            /// <summary>Lives left.</summary>
            [DefaultValue(3)] public static partial int Lives { get; set; }
            [CommonDataKey("High_Score")] public static partial long HighScore { get; set; }
            public static partial double Rank { get; private set; }
            public static partial bool Cleared { get; set; }
            public static partial string Player { get; set; }
            public static partial string? Note { get; set; }
            public static partial int? Continues { get; set; }
            public static partial int[] StagesCleared { get; set; }
            public static partial List<string> Spells { get; set; }
            public static partial IReadOnlyList<double> Times { get; set; }
            public static partial int[][] Grid { get; set; }
            public static partial object[] Mixed { get; set; }

            public static void SetRank(double rank) => Rank = rank;
        }
        """;

    private static PropertyInfo Prop(Type type, string name) => type.GetProperty(name, BindingFlags.Public | BindingFlags.Static)!;

    [Fact]
    public void TheClassCompilesWithItsGeneratedHalf()
    {
        var run = Harness.GenerateCommonData(Score);
        Assert.Empty(run.Errors);
        Assert.Empty(run.GeneratorDiagnostics);
        string area = run.Sources.Single(s => s.Contains("partial class ScoreData"));
        Assert.Contains("public static global::Danmakufu.Host.CommonDataArea Area => global::Danmakufu.Host.CommonData.Areas[\"Score\"];", area);
        Assert.Contains("Get<int>(\"Lives\", (int)(3))", area);
        Assert.Contains("Get<long>(\"High_Score\", default)", area);
        Assert.Contains("private set => ", area);
    }

    [Fact]
    public void EachPropertyIsItsKeyOfTheArea()
    {
        Type data = Harness.GenerateCommonData(Score).Load().GetType("TestScript.ScoreData")!;
        CommonDataArea score = CommonData.Areas["Score"];

        // missing: the DefaultValue, else 0 / false / "" / empty / null
        Assert.Equal(3, Prop(data, "Lives").GetValue(null));
        Assert.Equal(0L, Prop(data, "HighScore").GetValue(null));
        Assert.Equal(false, Prop(data, "Cleared").GetValue(null));
        Assert.Equal("", Prop(data, "Player").GetValue(null));
        Assert.Null(Prop(data, "Note").GetValue(null));
        Assert.Null(Prop(data, "Continues").GetValue(null));
        Assert.Equal(Array.Empty<int>(), Prop(data, "StagesCleared").GetValue(null));
        Assert.Equal(new List<string>(), Prop(data, "Spells").GetValue(null));
        Assert.False(score.Exists); // reading makes nothing

        Prop(data, "Lives").SetValue(null, 1);
        Prop(data, "HighScore").SetValue(null, 123456L);
        Prop(data, "Player").SetValue(null, "Reimu");
        Prop(data, "StagesCleared").SetValue(null, new[] { 1, 2 });
        Prop(data, "Spells").SetValue(null, new List<string> { "Moon Sign" });
        Prop(data, "Times").SetValue(null, new List<double> { 61.5 });
        Prop(data, "Grid").SetValue(null, new[] { new[] { 1 }, new[] { 2, 3 } });
        Prop(data, "Mixed").SetValue(null, new object[] { 1, "a" });
        data.GetMethod("SetRank")!.Invoke(null, [0.75]);

        // the area holds them under their keys, as any other script reading it by hand sees them
        Assert.Equal(1, score.Get("Lives", -1));
        Assert.Equal(123456L, score.Get("High_Score", 0L));
        Assert.False(score.Contains("HighScore"));
        Assert.Equal("Reimu", score.Get("Player", ""));
        Assert.Equal([1, 2], score.Get("StagesCleared", Array.Empty<int>()));
        Assert.Equal(0.75, score.Get("Rank", 0.0));

        // and they read back typed
        Assert.Equal(123456L, Prop(data, "HighScore").GetValue(null));
        Assert.Equal(new[] { 1, 2 }, Prop(data, "StagesCleared").GetValue(null));
        Assert.Equal(new List<string> { "Moon Sign" }, Prop(data, "Spells").GetValue(null));
        Assert.Equal(new[] { 61.5 }, Prop(data, "Times").GetValue(null));
        Assert.Equal(new[] { new[] { 1 }, new[] { 2, 3 } }, Prop(data, "Grid").GetValue(null));
        Assert.Equal(new object[] { 1L, "a" }, Prop(data, "Mixed").GetValue(null));

        // setting null removes the key of a nullable one
        Prop(data, "Note").SetValue(null, "hi");
        Prop(data, "Continues").SetValue(null, 2);
        Assert.Equal(2, Prop(data, "Continues").GetValue(null));
        Prop(data, "Note").SetValue(null, null);
        Prop(data, "Continues").SetValue(null, null);
        Assert.False(score.Contains("Note"));
        Assert.False(score.Contains("Continues"));

        // a value of another type, set by hand: the fallback
        score.Set("Lives", "many");
        Assert.Equal(3, Prop(data, "Lives").GetValue(null));

        // Area is the area itself
        Assert.Equal("Score", ((CommonDataArea)Prop(data, "Area").GetValue(null)!).Name);
    }

    [Fact]
    public void WithoutANameItIsTheDefaultArea()
    {
        var run = Harness.GenerateCommonData("""
            namespace TestScript;
            [CommonDataArea] static partial class Settings { public static partial int Difficulty { get; set; } }
            """);
        Type data = run.Load().GetType("TestScript.Settings")!;
        CommonData.SetDefault("Difficulty", 2);
        Assert.Equal(2, Prop(data, "Difficulty").GetValue(null));
    }

    [Fact]
    public void NestedClassesAndAnOwnAreaMember()
    {
        var run = Harness.GenerateCommonData("""
            namespace TestScript;
            public static partial class Game
            {
                [CommonDataArea("Options")]
                public static partial class Options
                {
                    public static partial float Volume { get; set; }
                    public static string Area => "mine"; // the class's own: no generated Area
                }
            }
            """);
        Assert.Empty(run.Errors);
        Type data = run.Load().GetType("TestScript.Game+Options")!;
        Prop(data, "Volume").SetValue(null, 0.5f);
        Assert.Equal(0.5, CommonData.Areas["Options"].Get("Volume", 0.0));
        Assert.Equal("mine", Prop(data, "Area").GetValue(null));
    }

    [Theory]
    [InlineData("[CommonDataArea(\"A\")] static class C { }", "DMK1101")]
    [InlineData("static class Outer { [CommonDataArea(\"A\")] static partial class C { } }", "DMK1101")]
    [InlineData("[CommonDataArea(\"A\")] partial class C { public partial int X { get; set; } }", "DMK1102")]
    [InlineData("[CommonDataArea(\"A\")] static partial class C { public static partial DateTime X { get; set; } }", "DMK1103")]
    [InlineData("[CommonDataArea(\"A\")] static partial class C { public static partial Dictionary<string, int> X { get; set; } }", "DMK1103")]
    [InlineData("[CommonDataArea(\"A\")] static partial class C { public static partial int X { get; set; } [CommonDataKey(\"X\")] public static partial int Y { get; set; } }", "DMK1104")]
    [InlineData("[CommonDataArea(\"A\")] static partial class C { [System.ComponentModel.DefaultValue(\"three\")] public static partial int X { get; set; } }", "DMK1105")]
    [InlineData("[CommonDataArea(\"A\")] static partial class C { [System.ComponentModel.DefaultValue(1)] public static partial int[] X { get; set; } }", "DMK1105")]
    [InlineData("enum E { A } enum F { B } [CommonDataArea(\"A\")] static partial class C { [System.ComponentModel.DefaultValue(F.B)] public static partial E X { get; set; } }", "DMK1105")]
    [InlineData("enum E { A } [CommonDataArea(\"A\")] static partial class C { [System.ComponentModel.DefaultValue(E.A)] public static partial int X { get; set; } }", "DMK1105")]
    public void MistakesAreReported(string source, string id)
    {
        var run = Harness.GenerateCommonData("namespace TestScript;\n" + source);
        Assert.Contains(run.GeneratorDiagnostics, d => d.Id == id);
    }

    [Fact]
    public void EnumsAndDecimalsAreStoredAndComeBackTyped()
    {
        var run = Harness.GenerateCommonData("""
            using System.ComponentModel;
            namespace TestScript;
            public enum Difficulty { Easy, Normal, Hard = 5 }
            [CommonDataArea("Options")]
            public static partial class Options
            {
                [DefaultValue(Difficulty.Normal)] public static partial Difficulty Level { get; set; }
                [DefaultValue(5)] public static partial Difficulty Numbered { get; set; }
                public static partial Difficulty Plain { get; set; }
                public static partial Difficulty? Chosen { get; set; }
                public static partial Difficulty[] History { get; set; }
                public static partial List<Difficulty> Wanted { get; set; }
                [DefaultValue(1.5)] public static partial decimal Price { get; set; }
            }
            """);
        Assert.Empty(run.Errors);
        Assert.Empty(run.GeneratorDiagnostics);
        Type data = run.Load().GetType("TestScript.Options")!;
        Type difficulty = data.Assembly.GetType("TestScript.Difficulty")!;
        object Value(string name) => Enum.ToObject(difficulty, Enum.Parse(difficulty, name));
        CommonDataArea options = CommonData.Areas["Options"];

        Assert.Equal(Value("Normal"), Prop(data, "Level").GetValue(null));
        Assert.Equal(Value("Hard"), Prop(data, "Numbered").GetValue(null));
        Assert.Equal(Value("Easy"), Prop(data, "Plain").GetValue(null));
        Assert.Null(Prop(data, "Chosen").GetValue(null));
        Assert.Equal(1.5m, Prop(data, "Price").GetValue(null));

        Prop(data, "Level").SetValue(null, Value("Hard"));
        Prop(data, "Chosen").SetValue(null, Value("Easy"));
        Array history = Array.CreateInstance(difficulty, 2);
        history.SetValue(Value("Hard"), 0);
        history.SetValue(Value("Normal"), 1);
        Prop(data, "History").SetValue(null, history);
        Prop(data, "Price").SetValue(null, 2.25m);

        Assert.Equal(5L, options.Get<object>("Level", 0)); // stored as its number
        Assert.Equal(Value("Hard"), Prop(data, "Level").GetValue(null));
        Assert.Equal(Value("Easy"), Prop(data, "Chosen").GetValue(null));
        Assert.Equal(new[] { 5L, 1L }, options.Get("History", Array.Empty<long>()));
        Assert.Equal(history, (Array)Prop(data, "History").GetValue(null)!);
        Assert.Equal(2.25m, Prop(data, "Price").GetValue(null));

        Prop(data, "Chosen").SetValue(null, null);
        Assert.False(options.Contains("Chosen"));
    }

    [Fact]
    public void ADefaultOfAnotherNumericTypeIsConverted()
    {
        var run = Harness.GenerateCommonData("""
            namespace TestScript;
            [CommonDataArea("A")] static partial class C { [System.ComponentModel.DefaultValue(2)] public static partial double Speed { get; set; } }
            """);
        Assert.Empty(run.GeneratorDiagnostics);
        Assert.Equal(2.0, Prop(run.Load().GetType("TestScript.C")!, "Speed").GetValue(null));
    }
}
