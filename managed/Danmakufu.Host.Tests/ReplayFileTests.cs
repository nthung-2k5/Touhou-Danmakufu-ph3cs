using System.Text;
using Danmakufu.Host;

namespace Danmakufu.Host.Tests;

public sealed class ReplayFileTests : IDisposable
{
    private readonly string _dir = Directory.CreateTempSubdirectory("dnh_replay").FullName;

    public void Dispose() => Directory.Delete(_dir, recursive: true);

    private string PathIn(string name) => Path.Combine(_dir, name);

    private static StageReplay Stage(uint seed, long score, params uint[] keys) =>
        new() { Seed = seed, Score = score, Keys = keys };

    [Fact]
    public void A_replay_round_trips_through_a_file()
    {
        var original = new ReplayFile
        {
            UserName = "ユーザー",
            PlayerName = "Rumia",
            Comment = "no miss / no bomb",
            Date = new DateTime(2026, 10, 24, 12, 30, 0),
            TotalScore = 1_234_567_890_123,
        };
        original.Stages.Add(Stage(0xDEADBEEF, 100, 1, 2, 3, 0xFFFFFFFF, 0));
        original.Stages.Add(Stage(42, 200, Enumerable.Repeat(0x55u, 5000).ToArray()));

        string path = PathIn("a.rpy");
        original.Save(path);
        ReplayFile? loaded = ReplayFile.Load(path);

        Assert.NotNull(loaded);
        Assert.Equal(original.UserName, loaded.UserName);
        Assert.Equal(original.PlayerName, loaded.PlayerName);
        Assert.Equal(original.Comment, loaded.Comment);
        Assert.Equal(original.Date, loaded.Date);
        Assert.Equal(original.TotalScore, loaded.TotalScore);
        Assert.Equal(path, loaded.Path);

        Assert.Equal(2, loaded.Stages.Count);
        for (int i = 0; i < 2; i++)
        {
            Assert.Equal(original.Stages[i].Seed, loaded.Stages[i].Seed);
            Assert.Equal(original.Stages[i].Score, loaded.Stages[i].Score);
            Assert.Equal(original.Stages[i].Keys, loaded.Stages[i].Keys);
        }
    }

    [Fact]
    public void Repetitive_key_streams_are_stored_compressed()
    {
        var file = new ReplayFile();
        file.Stages.Add(Stage(1, 0, new uint[20_000])); // 80000 bytes of zeros
        string path = PathIn("zeros.rpy");

        file.Save(path);

        Assert.True(new FileInfo(path).Length < 2_000);
        Assert.Equal(20_000, ReplayFile.Load(path)!.Stages[0].Frames);
    }

    [Fact]
    public void A_replay_with_no_stages_or_no_keys_round_trips()
    {
        var empty = new ReplayFile();
        empty.Save(PathIn("none.rpy"));
        Assert.Empty(ReplayFile.Load(PathIn("none.rpy"))!.Stages);

        var noKeys = new ReplayFile();
        noKeys.Stages.Add(Stage(7, 5));
        noKeys.Save(PathIn("nokeys.rpy"));
        StageReplay stage = Assert.Single(ReplayFile.Load(PathIn("nokeys.rpy"))!.Stages);
        Assert.False(stage.IsRecorded);
        Assert.Equal(7u, stage.Seed);
    }

    [Fact]
    public void Save_creates_missing_directories()
    {
        string path = PathIn("deep/er/x.rpy");
        new ReplayFile().Save(path);
        Assert.True(File.Exists(path));
    }

    [Fact]
    public void Missing_files_and_foreign_files_load_as_null()
    {
        Assert.Null(ReplayFile.Load(PathIn("nope.rpy")));

        File.WriteAllText(PathIn("text.rpy"), "this is not a replay at all");
        Assert.Null(ReplayFile.Load(PathIn("text.rpy")));

        File.WriteAllBytes(PathIn("empty.rpy"), []);
        Assert.Null(ReplayFile.Load(PathIn("empty.rpy")));
    }

    [Fact]
    public void A_newer_format_version_is_refused()
    {
        var file = new ReplayFile();
        file.Save(PathIn("v.rpy"));
        byte[] bytes = File.ReadAllBytes(PathIn("v.rpy"));
        bytes[4]++; // the version byte follows the four magic bytes
        File.WriteAllBytes(PathIn("v2.rpy"), bytes);

        Assert.Null(ReplayFile.Load(PathIn("v2.rpy")));
    }

    [Fact]
    public void Every_truncation_of_a_valid_file_loads_as_null_rather_than_throwing()
    {
        var file = new ReplayFile { UserName = "u", PlayerName = "p", Comment = "c" };
        file.Stages.Add(Stage(9, 9, 1, 2, 3, 4, 5, 6, 7, 8));
        file.Save(PathIn("full.rpy"));
        byte[] full = File.ReadAllBytes(PathIn("full.rpy"));

        for (int length = 0; length < full.Length; length++)
        {
            string path = PathIn($"cut{length}.rpy");
            File.WriteAllBytes(path, full[..length]);
            Assert.Null(ReplayFile.Load(path));
        }
    }

    // Hand-built file with the layout ReplayFile.Save writes, so individual length fields can be corrupted.
    private string Craft(int stageCount, Action<BinaryWriter>? stage = null)
    {
        string path = PathIn($"crafted{Guid.NewGuid():N}.rpy");
        using (var w = new BinaryWriter(File.Create(path), Encoding.UTF8))
        {
            w.Write("DNHR".ToCharArray());
            w.Write((byte)1);
            w.Write("u");
            w.Write("p");
            w.Write("c");
            w.Write(DateTime.Now.Ticks);
            w.Write(0L); // total score
            w.Write(stageCount);
            stage?.Invoke(w);
        }
        return path;
    }

    [Theory]
    [InlineData(-1, 0)] // negative key count
    [InlineData(int.MaxValue, 0)] // key count far beyond any real stage
    [InlineData(4, -1)] // negative packed length
    [InlineData(4, int.MaxValue)] // packed length beyond the end of the file
    public void Corrupt_length_fields_load_as_null(int keyCount, int packedLength)
    {
        string path = Craft(1, w =>
        {
            w.Write(123u); // seed
            w.Write(0L); // score
            w.Write(keyCount);
            w.Write(packedLength);
            w.Write(new byte[16]);
        });

        Assert.Null(ReplayFile.Load(path));
    }

    [Fact]
    public void A_corrupt_stage_count_loads_as_null()
    {
        Assert.Null(ReplayFile.Load(Craft(int.MaxValue)));
        Assert.Null(ReplayFile.Load(Craft(-5)));
    }

    [Fact]
    public void Slots_are_named_like_the_original_executors()
    {
        var store = new ReplayStore("ExRumia_Package");
        Assert.Equal("replay/ExRumia_Package_replay01.rpy", store.PathOf(1));
        Assert.Equal("replay/ExRumia_Package_replay99.rpy", store.PathOf(99));
    }
}
