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
        Diagnostic diagnostic = Assert.Single(run.GeneratorDiagnostics); // the name inside the AnimationData
        Assert.Equal("DMK1006", diagnostic.Id);
        Assert.Contains("name is not a key of AnimationData", diagnostic.GetMessage());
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

    private static string[] Reported(Harness.GeneratorRun run) =>
        [.. run.GeneratorDiagnostics.Select(d => $"{d.Id}@{d.Location.GetLineSpan().StartLinePosition.Line + 1} {d.GetMessage()}")];

    [Fact]
    public void KeysTheEngineSkipsAreReportedOnce()
    {
        var run = Harness.Generate([new("s.txt", """
            #UserShotData
            shot_imag = "./shots.png"
            delay_id = 1
            delay_color = (255, 128, 128)
            ShotData {
                id = 1
                colision = (3)
                collision = (2)
                collision_capsule = (1, 0, -4, 0, 4)
                collision_rect = (4, 8)
                delay_id = 2 delay_color = (1, 2, 3) delay_render = ADD
                render = ADD alpha = 128
                angular_velocity = rand(-3, 3)
                fixed_angle = true
            }
            ShotData {
                id = 2
                colision = 3
                AnimationData { animation_data = (4, 0, 0, 8, 8) animation = (4, 0, 0, 8, 8) }
            }
            """)]);
        Assert.Empty(run.Errors);
        Assert.Equal(
        [
            "DMK1006@2 s.txt: shot_imag is not a key of the sheet, so the engine skips it",
            "DMK1006@7 s.txt: colision is not a key of ShotData, so the engine skips it (2 times in this sheet)",
            "DMK1006@19 s.txt: animation is not a key of AnimationData, so the engine skips it",
        ], Reported(run));
    }

    [Fact]
    public void AnItemSheetHasKeysOfItsOwn()
    {
        var run = Harness.Generate([new("i.txt", """
            item_image = "./items.png"
            ItemData { id = 1 name = A rect = (0, 0, 16, 16) out = (16, 0, 32, 16) render = ADD_ARGB alpha = 200 }
            ItemData { id = 2 collision = (3) }
            ItemData {
                id = 3 rect = (0, 0, 16, 16) scale = 0.75 out_color = (255, 0, 0) out_y = 6 out_from = 0 start_move = TO_PLAYER
                add_score = false score_text = false get_event = false on_player_down = award bonus_score = (300, 0.25)
            }
            """)]);
        Assert.Equal(["DMK1006@3 i.txt: collision is not a key of ItemData, so the engine skips it"], Reported(run));
        Assert.Contains("<c>A</c>, id 1: 16 x 16, ADD_ARGB.", run.Source);
    }

    [Fact]
    public void AnItemSheetMayHoldTheBuiltInItems()
    {
        var run = Harness.Generate([new("i.txt", """
            item_image = "./items.png"
            ItemData { id = -65530 name = MyPoint rect = (0, 0, 16, 16) }
            ItemData { id = -65528 name = Digits rect = (0, 0, 16, 16) }
            ItemData { id = -5 name = Nothing rect = (0, 0, 16, 16) }
            """)]);
        Assert.Empty(run.Errors);
        Assert.Contains("-65530", run.Source);
        Assert.Equal(["DMK1008@3", "DMK1008@4"], Reported(run).Select(line => line.Split(' ')[0]));
    }

    [Fact]
    public void AnIdGivenTwiceAndANameWithoutAnIdAreReported()
    {
        var run = Harness.Generate([new("s.txt", """
            ShotData { id = 1 }
            ShotData {
                id = 1
            }
            ShotData { name = Lost rect = (0, 0, 8, 8) }
            ShotData { id = -1 name = Negative }
            ShotData { rect = (0, 0, 8, 8) }
            """)]);
        Assert.Equal(
        [
            "DMK1007@3 s.txt: the id 1 is already that of the graphic at line 1; the engine keeps only the later one",
            "DMK1008@5 s.txt: Lost has no id (a whole number, 0 or more), so the engine skips it and it gets no constant",
            "DMK1008@6 s.txt: Negative has no id (a whole number, 0 or more), so the engine skips it and it gets no constant",
        ], Reported(run));
        Assert.DoesNotContain("Lost", run.Source);
    }

    // The start of a 64 x 32 picture: all that is read of one
    private static readonly byte[] Png =
        [0x89, (byte)'P', (byte)'N', (byte)'G', 13, 10, 26, 10, 0, 0, 0, 13, (byte)'I', (byte)'H', (byte)'D', (byte)'R', 0, 0, 0, 64, 0, 0, 0, 32, 8, 6];
    private static readonly byte[] Bmp =
        [(byte)'B', (byte)'M', 0, 0, 0, 0, 0, 0, 0, 0, 54, 0, 0, 0, 40, 0, 0, 0, 64, 0, 0, 0, 0xE0, 0xFF, 0xFF, 0xFF]; // (height -32)

    [Theory]
    [InlineData("png")]
    [InlineData("bmp")]
    public void PartsOutsideThePictureAreReported(string extension)
    {
        string file = Path.Combine(Path.GetTempPath(), Path.GetRandomFileName() + "." + extension);
        File.WriteAllBytes(file, extension == "png" ? Png : Bmp);
        try
        {
            string sheet = $$"""
                shot_image = "../img/shots.{{extension}}"
                ShotData { id = 1 rect = (0, 0, 64, 32) }
                ShotData { id = 2 rect = (64, 32, 48, 16) }
                ShotData { id = 3 rect = (48, 0, 65, 16) }
                ShotData { id = 4 rect = (-1, 0, 16, 16) }
                ShotData { id = 5 AnimationData {
                    animation_data = (4, 0, 0, 16, 16)
                    animation_data = (4, 0, 17, 16, 33)
                } }
                """;
            var run = Harness.Generate([new($"img/shots.{extension}", null, File: file), new("data/s.txt", sheet)]);
            Assert.Equal(
            [
                $"DMK1009@4 data/s.txt: (48, 0, 65, 16) of id 3 goes outside ../img/shots.{extension}, which is 64 x 32",
                $"DMK1009@5 data/s.txt: (-1, 0, 16, 16) of id 4 goes outside ../img/shots.{extension}, which is 64 x 32",
                $"DMK1009@8 data/s.txt: (0, 17, 16, 33) of id 5 goes outside ../img/shots.{extension}, which is 64 x 32",
            ], Reported(run));

            // a picture from the game folder, or one that is not an asset, is not known: nothing is said
            Assert.Empty(Harness.Generate([new($"img/shots.{extension}", null, File: file), new("data/s.txt", sheet.Replace("../img", "img"))]).GeneratorDiagnostics);
            Assert.Empty(Harness.Generate([new("data/s.txt", sheet)]).GeneratorDiagnostics);
        }
        finally
        {
            File.Delete(file);
        }
    }

    [Theory]
    [InlineData("rect = (0, 0, 16, 32) render = ADD collision = (3)", "16 x 32, ADD_RGB, hit circle of radius 3")]
    [InlineData("rect = (0, 0, 30, 30)", "30 x 30, ALPHA, default hit circle of radius 7")]
    [InlineData("rect = (0, 0, 16, 16) collision = (2, 0, -4) collision = 5", "16 x 16, ALPHA, hit circle of radius 2 at (0, -4), hit circle of radius 5")]
    [InlineData("rect = (0, 0, 8, 40) collision_capsule = (2, 0, -16, 0, 16) collision_rect = (4, 30)",
        "8 x 40, ALPHA, hit capsule of radius 2, hit rectangle of 4 x 30")]
    [InlineData("AnimationData { animation_data = (4, 0, 0, 24, 24) animation_data = (4, 24, 0, 48, 24) } render = SUBTRACT",
        "24 x 24, 2 frames, SUBTRACT, default hit circle of radius 5")]
    public void AConstantSaysWhatTheGraphicIsLike(string keys, string look)
    {
        var run = Harness.Generate([new("s.txt", "ShotData { id = 4 name = A " + keys + " }")]);
        Assert.Empty(run.GeneratorDiagnostics);
        Assert.Contains($"<c>A</c>, id 4: {look}.", run.Source);
    }

    [Theory]
    [InlineData("ShotData {")]
    [InlineData("ShotData { id =")]
    [InlineData("ShotData { id = }")]
    [InlineData("ShotData { rect = (0, 0")]
    [InlineData("ShotData { id = 1 AnimationData { animation_data = (1, 2 } }")]
    [InlineData("ShotData { = = ( ) } shot_image =")]
    public void AnUnfinishedSheetIsRead(string sheet) => Assert.Empty(Harness.Generate([new("s.txt", sheet)]).Errors);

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
