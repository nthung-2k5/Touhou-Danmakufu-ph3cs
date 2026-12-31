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
        image = "./Default_Player_RumiaShot.png"

        [shot.Needle] # a comment
        id = 1
        rect = [1, 1, 31, 31]
        render = "ADD_ARGB"
        alpha = 64
        collision = [ { circle = 16 } ]

        # a graphic without a name
        [shot.2]
        rect = [1, 32, 48, 80]

        [shot."homing amulet"]
        id = 3
        frames = [
          { time = 4, rect = [0, 0, 16, 16] },
        ]
        """;

    [Fact]
    public void ASheetGetsTheIdsOfItsNamedGraphics()
    {
        var run = Harness.Generate([new("RumiaShotData.toml", Sheet)],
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
        Assert.DoesNotContain("= 2;", run.Source);
    }

    [Fact]
    public void ItemSheetsToo()
    {
        var run = Harness.Generate([new("items.toml", "image = \"./items.png\"\n[item.BigPower]\nid = 7\nrect = [0, 0, 16, 16]\n")],
            "namespace TestScript; static class Use { const int P = Items.BigPower; }");
        Assert.Empty(run.Errors);
        Assert.Empty(run.GeneratorDiagnostics);
    }

    [Fact]
    public void ASheetWithoutNamesHasNoClass()
    {
        var run = Harness.Generate([new("ShotData.toml", "image = \"a.png\"\n[shot.1]\nrect = [0, 0, 1, 1]\n")]);
        Assert.Empty(run.Errors);
        Assert.Empty(run.GeneratorDiagnostics);
        Assert.DoesNotContain("class ShotData", run.Source);
        Assert.Contains("ShotData_toml", run.Source); // its path is still there
    }

    [Fact]
    public void AnyOtherTomlFileIsJustAFile()
    {
        var run = Harness.Generate([new("settings.toml", "shot = 3\ncolision = [\n"), new("readme.txt", "ShotData { is what a sheet held }")]);
        Assert.Empty(run.Errors);
        Assert.Empty(run.GeneratorDiagnostics);
        Assert.DoesNotContain("class Settings", run.Source);
    }

    [Fact]
    public void ASheetInTheOldFormatIsReported()
    {
        var run = Harness.Generate([new("s.txt", "#UserShotData\nshot_image = \"./a.png\"\nShotData { id = 1 name = A rect = (0, 0, 8, 8) }")]);
        Assert.Empty(run.Errors);
        Assert.Equal(
            ["DMK1010@1 s.txt is a sheet in the format of ph3, which the engine does not read: convert it with tools/convert_sheet.py"], Reported(run));
        Assert.DoesNotContain("class S", run.Source);
    }

    [Fact]
    public void NamesThatBecomeOneIdentifierGetTheirOwn()
    {
        var run = Harness.Generate([new("s.toml",
            "image = \"a.png\"\n[shot.big-red]\nid = 1\nrect = [0, 0, 1, 1]\n[shot.big_red]\nid = 2\nrect = [0, 0, 1, 1]\n")],
            "namespace TestScript; static class Use { const int A = S.Big_red + S.Big_red_2; }");
        Assert.Empty(run.Errors);
        Assert.Equal("DMK1004", Assert.Single(run.GeneratorDiagnostics).Id);
    }

    private static string[] Reported(Harness.GeneratorRun run) =>
        [.. run.GeneratorDiagnostics.Select(d => $"{d.Id}@{d.Location.GetLineSpan().StartLinePosition.Line + 1} {d.GetMessage()}")];

    [Fact]
    public void KeysTheEngineDoesNotKnowAreReportedOnce()
    {
        var run = Harness.Generate([new("s.toml", """
            image = "./shots.png"
            delay_id = 1
            [shot.1]
            rect = [0, 0, 8, 8]
            colision = [ { circle = 3 } ]
            [shot.2]
            frames = [ { time = 4, rect = [0, 0, 8, 8], alpha = 3 } ]
            colision = 3
            """)]);
        Assert.Empty(run.Errors);
        Assert.Equal(
        [
            "DMK1006@2 s.toml: delay_id is not a key of a shot sheet, so the engine refuses the sheet",
            "DMK1006@5 s.toml: colision is not a key of a shot, so the engine refuses the sheet (2 times in this sheet)",
            "DMK1006@7 s.toml: alpha is not a key of a frame, so the engine refuses the sheet",
        ], Reported(run));
    }

    [Fact]
    public void AnItemSheetMayHoldTheBuiltInItems()
    {
        var run = Harness.Generate([new("i.toml", """
            image = "./items.png"
            [item.MyPoint]
            id = -65530
            rect = [0, 0, 16, 16]
            [item.Digits]
            id = -65528
            rect = [0, 0, 16, 16]
            [item.-5]
            rect = [0, 0, 16, 16]
            """)]);
        Assert.Empty(run.Errors);
        Assert.Contains("-65530", run.Source);
        Assert.Equal(["DMK1008@5", "DMK1008@8"], Reported(run).Select(line => line.Split(' ')[0]));
    }

    [Fact]
    public void AnIdGivenTwiceAndAGraphicWithoutAnIdAreReported()
    {
        var run = Harness.Generate([new("s.toml", """
            image = "./shots.png"
            [shot.1]
            rect = [0, 0, 8, 8]
            [shot.Again]
            id = 1
            rect = [0, 0, 8, 8]
            [shot.Lost]
            rect = [0, 0, 8, 8]
            """)]);
        Assert.Equal(
        [
            "DMK1007@4 s.toml: the id 1 is already that of the graphic at line 2, so the engine refuses the sheet",
            "DMK1008@7 s.toml: shot.Lost has no id the engine takes (a whole number, 0 or more), so it refuses the sheet",
        ], Reported(run));
        Assert.DoesNotContain("int Lost", run.Source);
    }

    // tests/sheets: the same files go through the engine's reader (tests/native/SheetTest.cpp)
    private static readonly string Root = FindRoot();

    // The repository's folder. How deep the tests are built below it varies: MSVC's build environment sets Platform, which adds a
    // folder to the output path.
    private static string FindRoot()
    {
        for (DirectoryInfo? folder = new(AppContext.BaseDirectory); folder is not null; folder = folder.Parent)
        {
            if (Directory.Exists(Path.Combine(folder.FullName, "tests", "sheets"))) return folder.FullName;
        }
        throw new DirectoryNotFoundException($"no folder above {AppContext.BaseDirectory} has tests/sheets");
    }

    [Fact]
    public void WhatTheEngineLoadsIsNotReported()
    {
        string[] files =
        [
            .. Directory.GetFiles(Path.Combine(Root, "tests", "sheets", "valid"), "*.toml"),
            .. Directory.GetFiles(Path.Combine(Root, "data", "game"), "*.toml", SearchOption.AllDirectories),
        ];
        Assert.NotEmpty(files);
        foreach (string file in files)
        {
            var run = Harness.Generate([new("sheet.toml", File.ReadAllText(file))]);
            Assert.True(run.GeneratorDiagnostics.IsEmpty, file + ": " + string.Join("; ", Reported(run)));
            Assert.Empty(run.Errors);
        }
    }

    [Fact]
    public void WhatTheEngineRefusesIsReportedAtTheSameLine()
    {
        string[] files = Directory.GetFiles(Path.Combine(Root, "tests", "sheets", "refused"), "*.toml");
        Assert.NotEmpty(files);
        foreach (string file in files)
        {
            string text = File.ReadAllText(file);
            string line = text.Split('\n')[0].Replace("# line ", "").Trim(); // the first line of each says where the mistake is
            var run = Harness.Generate([new("sheet.toml", text)]);
            string[] reported = Reported(run);
            Assert.True(reported.Length == 1 && reported[0].Split(' ')[0].EndsWith("@" + line), file + ": " + string.Join("; ", reported));
            Assert.Empty(run.Errors);
        }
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
                image = "../img/shots.{{extension}}"
                [shot.1]
                rect = [0, 0, 64, 32]
                [shot.2]
                rect = [64, 32, 48, 16]
                [shot.3]
                rect = [48, 0, 65, 16]
                [shot.4]
                rect = [-1, 0, 16, 16]
                [shot.5]
                frames = [
                  { time = 4, rect = [0, 0, 16, 16] },
                  { time = 4, rect = [0, 17, 16, 33] },
                ]
                """;
            var run = Harness.Generate([new($"img/shots.{extension}", null, File: file), new("data/s.toml", sheet)]);
            Assert.Equal(
            [
                $"DMK1009@7 data/s.toml: [48, 0, 65, 16] of id 3 goes outside ../img/shots.{extension}, which is 64 x 32",
                $"DMK1009@9 data/s.toml: [-1, 0, 16, 16] of id 4 goes outside ../img/shots.{extension}, which is 64 x 32",
                $"DMK1009@13 data/s.toml: [0, 17, 16, 33] of id 5 goes outside ../img/shots.{extension}, which is 64 x 32",
            ], Reported(run));

            // a picture from the game folder, or one that is not an asset, is not known: nothing is said
            Assert.Empty(Harness.Generate([new($"img/shots.{extension}", null, File: file), new("data/s.toml", sheet.Replace("../img", "img"))]).GeneratorDiagnostics);
            Assert.Empty(Harness.Generate([new("data/s.toml", sheet)]).GeneratorDiagnostics);
        }
        finally
        {
            File.Delete(file);
        }
    }

    [Theory]
    [InlineData("rect = [0, 0, 16, 32]\nrender = \"ADD\"\ncollision = [ { circle = 3 } ]", "16 x 32, ADD_RGB, hit circle of radius 3")]
    [InlineData("rect = [0, 0, 30, 30]", "30 x 30, ALPHA, default hit circle of radius 7")]
    [InlineData("rect = [0, 0, 16, 16]\ncollision = [ { circle = 2, at = [0, -4.5] }, { circle = 5 } ]",
        "16 x 16, ALPHA, hit circle of radius 2 at (0, -4.5), hit circle of radius 5")]
    [InlineData("rect = [0, 0, 8, 40]\ncollision = [ { capsule = 2, from = [0, -16], to = [0, 16] }, { rect = [4, 30] } ]",
        "8 x 40, ALPHA, hit capsule of radius 2, hit rectangle of 4 x 30")]
    [InlineData("frames = [ { time = 4, rect = [0, 0, 24, 24] }, { time = 4, rect = [24, 0, 48, 24] } ]\nrender = \"SUBTRACT\"",
        "24 x 24, 2 frames, SUBTRACT, default hit circle of radius 5")]
    public void AConstantSaysWhatTheGraphicIsLike(string keys, string look)
    {
        var run = Harness.Generate([new("s.toml", "image = \"a.png\"\n[shot.A]\nid = 4\n" + keys + "\n")]);
        Assert.Empty(run.GeneratorDiagnostics);
        Assert.Contains($"<c>A</c>, id 4: {look}.", run.Source);
    }

    [Theory]
    [InlineData("[shot.")]
    [InlineData("[shot.A")]
    [InlineData("[shot.A]\nid =")]
    [InlineData("[shot.A]\nid = 1\nrect = [0, 0")]
    [InlineData("[shot.A]\nid = 1\nframes = [ { time = 1, rect = ")]
    [InlineData("[shot.A]\nid = \"\\")]
    [InlineData("[shot.A]\nid = \"\"\"\\u12")]
    [InlineData("[shot.\"A")]
    public void AnUnfinishedSheetIsReported(string sheet)
    {
        var run = Harness.Generate([new("s.toml", "image = \"a.png\"\n" + sheet)]);
        Assert.Empty(run.Errors);
        Assert.Contains(run.GeneratorDiagnostics, d => d.Id == "DMK1011");
    }

    [Fact]
    public void TheEngineAcceptsTheBundledAnimations()
    {
        // The bundled scripts' .anim files, through the same rules as the engine: none may be refused
        string[] files = Directory.GetFiles(Path.Combine(Root, "data", "game", "script"), "*.anim", SearchOption.AllDirectories);
        Assert.NotEmpty(files);
        foreach (string file in files)
        {
            var parsed = Danmakufu.Analyzers.Assets.AnimationFile.Parse(File.ReadAllText(file));
            Assert.True(parsed.Error is null, file + ": " + parsed.Error);
            Assert.NotEmpty(parsed.Clips);
        }
    }
}
