using Microsoft.CodeAnalysis;

namespace Danmakufu.Analyzers.Tests;

public class AssetsGeneratorTests
{
    private const string ExRumiaAnim = """
        texture ExRumia.png
        frame calm    1 1 64 64
        frame stand   64 1 127 64
        frame left    128 1 191 64
        frame right   192 1 255 64
        clip stand  stand
        clip calm   calm
        clip left   left
        clip right  right
        when speed == 0 and spell and not concentrate -> calm
        when speed == 0 -> stand
        when vx > 0 -> right
        when key.left -> left
        """;

    [Fact]
    public void EveryAssetIsAPathInAClassPerFolder()
    {
        var run = Harness.Generate(
            [new("Title.png", null), new("sfx/shot.wav", null), new("sfx/boss/charge.wav", null), new("ExRumia(星符「ミッドナイトレヴァリエ」).jpg", null)],
            """
            namespace TestScript;
            static class Use
            {
                static string[] All => [Assets.Title_png, Assets.Sfx.Shot_wav, Assets.Sfx.Boss.Charge_wav, Assets.ExRumia_星符_ミッドナイトレヴァリエ_jpg];
            }
            """);

        Assert.Empty(run.Errors);
        Assert.Empty(run.GeneratorDiagnostics);
        Assert.Contains("public static string Shot_wav => folder + \"sfx/shot.wav\";", run.Source);
        Assert.Contains("Scheduler.DirectoryOf(typeof(Assets).Assembly)", run.Source);
        Assert.Contains("internal static partial class Assets", run.Source);
    }

    [Fact]
    public void NoAssetsMeansNoSource()
    {
        var run = Harness.Generate([]);
        Assert.Null(run.Source);
    }

    [Fact]
    public void NamesThatComeOutTheSameAreNumbered()
    {
        var run = Harness.Generate([new("a b.png", null), new("a_b.png", null)],
            "namespace TestScript; static class Use { static string[] All => [Assets.A_b_png, Assets.A_b_png_2]; }");

        Assert.Empty(run.Errors);
        Diagnostic renamed = Assert.Single(run.GeneratorDiagnostics);
        Assert.Equal("DMK1004", renamed.Id);
    }

    [Fact]
    public void AMemberIsNeverCalledLikeItsClass()
    {
        // a folder "img" holding a folder "img": the inner class cannot be called Img too (CS0542)
        var run = Harness.Generate([new("img/img/a.png", null)], "namespace TestScript; static class Use { static string A => Assets.Img.Img_.A_png; }");
        Assert.Empty(run.Errors);
    }

    [Fact]
    public void TheNamespaceIsTheRootNamespace()
    {
        var run = Harness.Generate([new("a.png", null)], "namespace My.Game; static class Use { static string A => Assets.A_png; }", rootNamespace: "My.Game");
        Assert.Empty(run.Errors);

        var global = Harness.Generate([new("a.png", null)], "static class Use { static string A => Assets.A_png; }", rootNamespace: null);
        Assert.Contains(global.Errors, e => e.Id == "CS0103"); // falls back to the assembly name, TestScript
    }

    [Fact]
    public void TheAssetsClassCanBeRenamed()
    {
        var run = Harness.Generate([new("a.png", null)], "namespace TestScript; static class Use { static string A => Files.A_png; }", assetsClass: "Files");
        Assert.Empty(run.Errors);
    }

    [Fact]
    public void AnAnimationGetsItsClipsAndValues()
    {
        var run = Harness.Generate([new("ExRumia.anim", ExRumiaAnim), new("ExRumia.png", null)],
            """
            namespace TestScript;
            static class Use
            {
                const string Calm = ExRumiaAnim.Clips.Calm;
                const string Spell = ExRumiaAnim.Values.Spell;
                const string Concentrate = ExRumiaAnim.Values.Concentrate;
                static string Path => ExRumiaAnim.Path;
            }
            """);

        Assert.Empty(run.Errors);
        Assert.Empty(run.GeneratorDiagnostics);
        Assert.Contains("public const string Calm = \"calm\";", run.Source);
        Assert.Contains("public const string Spell = \"spell\";", run.Source);
        Assert.Contains("public static string Path => global::TestScript.Assets.ExRumia_anim;", run.Source);
        // what the stage gives every object itself is not a value to set
        Assert.DoesNotContain("\"speed\"", run.Source);
        Assert.DoesNotContain("\"vx\"", run.Source);
        Assert.DoesNotContain("\"key.left\"", run.Source);
    }

    [Fact]
    public void AnAnimationWithoutValuesHasNoValuesClass()
    {
        var run = Harness.Generate([new("Rumia.anim", "frame a 0 0 1 1\nclip idle a\nwhen key.left -> idle\n")]);
        Assert.Empty(run.Errors);
        Assert.DoesNotContain("class Values", run.Source);
    }

    [Theory]
    [InlineData("frame a 0 0 1\nclip x a\n", 1, "line 1: frame takes a name and four numbers: left top right bottom")]
    [InlineData("frame a 0 0 1 1\nclip x b\n", 2, "line 2: clip x: no frame named b (frames come before the clips using them)")]
    [InlineData("frame a 0 0 1 1\nclip x a\nwhen speed == fast -> x\n", 3, "line 3: not a number: fast")]
    [InlineData("frame a 0 0 1 1\nclip x a\nwhen spell or vx -> x\n", 3, "line 3: conditions are joined with `and`, not or")]
    [InlineData("frame a 0 0 1 1\nclip x a\nwhen spell -> y\n", 3, "line 3: no clip named y")]
    [InlineData("frame a 0 0 1 1\n", 0, "there must be at least one clip")]
    [InlineData("frame a 0 0 1 1\nclip x a rate 0\n", 2, "line 2: rate takes a whole number, at least 1")]
    [InlineData("sprite a\n", 1, "line 1: unknown entry sprite (texture, frame, clip, when)")]
    public void AnAnimationTheEngineRefusesIsReportedWithItsLine(string text, int line, string message)
    {
        var run = Harness.Generate([new("Boss.anim", text)], "namespace TestScript; static class Use { static string P => BossAnim.Path; }");

        Assert.Empty(run.Errors); // the class is still there, with its path
        Diagnostic diagnostic = Assert.Single(run.GeneratorDiagnostics);
        Assert.Equal("DMK1001", diagnostic.Id);
        Assert.Equal("Boss.anim: " + message, diagnostic.GetMessage());
        Assert.Equal(Math.Max(line - 1, 0), diagnostic.Location.GetLineSpan().StartLinePosition.Line);
        Assert.DoesNotContain("class Clips", run.Source);
    }

    [Fact]
    public void AnAnimationTextureMustBeAnAsset()
    {
        var missing = Harness.Generate([new("boss/Boss.anim", "texture Boss.png\nframe a 0 0 1 1\nclip x a\n")]);
        Assert.Equal("DMK1002", Assert.Single(missing.GeneratorDiagnostics).Id);

        // relative to the .anim file
        var found = Harness.Generate([new("boss/Boss.anim", "texture ../img/Boss.png\nframe a 0 0 1 1\nclip x a\n"), new("img/Boss.png", null)]);
        Assert.Empty(found.GeneratorDiagnostics);

        // a texture outside the assets' folder is not checked
        var outside = Harness.Generate([new("Boss.anim", "texture ../shared/Boss.png\nframe a 0 0 1 1\nclip x a\n")]);
        Assert.Empty(outside.GeneratorDiagnostics);
    }

    [Fact]
    public void AnUnreadableAnimationIsReported()
    {
        var run = Harness.Generate([new("Boss.anim", null)], "namespace TestScript; static class Use { static string P => BossAnim.Path; }");
        Assert.Empty(run.Errors);
        Assert.Equal("DMK1005", Assert.Single(run.GeneratorDiagnostics).Id);
    }

    [Fact]
    public void TheAnimationClassCanBeRenamed()
    {
        var run = Harness.Generate([new("ExRumia.anim", ExRumiaAnim, ClassName: "RumiaPoses"), new("ExRumia.png", null)],
            "namespace TestScript; static class Use { const string C = RumiaPoses.Clips.Calm; }");
        Assert.Empty(run.Errors);
    }

    private const string Sheet = """
        shot_image = "./Default_Player_RumiaShot.png"

        ShotData
        {
            id = 1 // ID
            name = Needle
            rect = (1,1,31,31)
            render = ADD_ARGB
            alpha=64
            collision = 16
        }

        /* a block without a name */
        ShotData
        {
            id = 2
            rect = (1,32,48,80)
        }

        ShotData
        {
            id = 3
            name = "homing amulet"
            AnimationData
            {
                animation_data = (4, 0, 0, 16, 16)
                name = NotThisOne
            }
        }
        """;

    [Fact]
    public void ASheetGetsTheIdsOfItsNamedGraphics()
    {
        var run = Harness.Generate([new("RumiaShotData.txt", Sheet)],
            """
            namespace TestScript;
            static class Use
            {
                const int Needle = RumiaShotData.Needle;
                const int Amulet = RumiaShotData.Homing_amulet;
                static string Path => RumiaShotData.Path;
            }
            """);

        Assert.Empty(run.Errors);
        Assert.Empty(run.GeneratorDiagnostics);
        Assert.Contains("public const int Needle = 1;", run.Source);
        Assert.Contains("public const int Homing_amulet = 3;", run.Source);
        Assert.DoesNotContain("NotThisOne", run.Source); // a name inside a nested block is the nested block's
    }

    [Fact]
    public void ItemSheetsToo()
    {
        var run = Harness.Generate([new("items.txt", "item_image = \"./items.png\"\nItemData { id = 7 name = BigPower rect = (0,0,16,16) }")],
            "namespace TestScript; static class Use { const int P = Items.BigPower; }");
        Assert.Empty(run.Errors);
    }

    [Fact]
    public void ASheetWithoutNamesHasNoClass()
    {
        var run = Harness.Generate([new("ShotData.txt", "ShotData { id = 1 rect = (0,0,1,1) }")]);
        Assert.Empty(run.Errors);
        Assert.DoesNotContain("class ShotData", run.Source);
        Assert.Contains("ShotData_txt", run.Source); // its path is still there
    }

    [Fact]
    public void TextThatIsNotASheetIsJustAFile()
    {
        var run = Harness.Generate([new("readme.txt", "name = Needle\nid = 1\n")]);
        Assert.Empty(run.Errors);
        Assert.DoesNotContain("class Readme", run.Source);
    }

    [Fact]
    public void TwoGraphicsWithOneNameAreReported()
    {
        var run = Harness.Generate([new("s.txt", "ShotData { id = 1 name = A }\nShotData { id = 2 name = A }")],
            "namespace TestScript; static class Use { const int A = S.A; }");
        Assert.Empty(run.Errors);
        Diagnostic diagnostic = Assert.Single(run.GeneratorDiagnostics);
        Assert.Equal("DMK1003", diagnostic.Id);
        Assert.Contains("public const int A = 1;", run.Source);
    }

    [Fact]
    public void TheEngineAcceptsTheBundledAnimations()
    {
        // The bundled scripts' .anim files, through the same rules as the engine: none may be refused
        string root = Path.GetFullPath(Path.Combine(AppContext.BaseDirectory, "../../../../.."));
        string[] files = Directory.GetFiles(Path.Combine(root, "luau", "script"), "*.anim", SearchOption.AllDirectories);
        Assert.NotEmpty(files);
        foreach (string file in files)
        {
            var parsed = Danmakufu.Analyzers.Assets.AnimationFile.Parse(File.ReadAllText(file));
            Assert.True(parsed.Error is null, file + ": " + parsed.Error);
            Assert.NotEmpty(parsed.Clips);
        }
    }
}
