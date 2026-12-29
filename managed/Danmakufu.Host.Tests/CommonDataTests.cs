using Danmakufu.Host;

namespace Danmakufu.Host.Tests;

// CommonData is process-wide state, so these tests must not run beside each other
[Collection("CommonData")]
public class CommonDataTests : IDisposable
{
    public CommonDataTests() => CommonData.ClearAll();

    public void Dispose() => CommonData.ClearAll();

    [Fact]
    public void Values_are_kept_per_area_and_missing_ones_fall_back()
    {
        CommonData.Areas["main"].Set("score", 120);
        CommonData.Areas["other"].Set("score", 7);

        Assert.Equal(120, CommonData.Areas["main"].Get("score", -1));
        Assert.Equal(7, CommonData.Areas["other"].Get("score", -1));
        Assert.Equal(-1, CommonData.Areas["main"].Get("missing", -1));
        Assert.Equal(-1, CommonData.Areas["nowhere"].Get("score", -1));
        Assert.Equal("x", CommonData.Areas["main"].Get("score", "x")); // a number is not a string
        Assert.True(CommonData.Areas["main"].Contains("score"));
        Assert.True(CommonData.Areas["main"].Remove("score"));
        Assert.False(CommonData.Areas["main"].Contains("score"));
        Assert.True(CommonData.Areas["other"].Contains("score"));
        Assert.True(CommonData.Areas.Contains("other"));
        Assert.Equal(["main", "other"], CommonData.Areas.Names.Order());

        CommonData.Areas["other"].Clear();
        Assert.False(CommonData.Areas.Contains("other"));
    }

    [Fact]
    public void A_recording_keeps_the_carried_areas_and_playing_it_back_puts_them_back()
    {
        CommonDataArea run = CommonData.Areas["run"], other = CommonData.Areas["other"], fresh = CommonData.Areas["new"];
        run.Set("gauge", 40);
        other.Set("best", 1);
        var replay = new StageReplay();
        StageState.StartAreas(replay, ["run", "new"]);

        run.Set("gauge", 99);
        run.Set("later", true);
        other.Set("best", 2);
        fresh.Set("x", 1);
        replay.Playing = true;
        StageState.StartAreas(replay, null); // nothing named: the recording knows

        Assert.Equal(40, run.Get("gauge", 0));
        Assert.False(run.Contains("later"));
        Assert.False(fresh.Contains("x"));
        Assert.Equal(2, other.Get("best", 0)); // not carried: left alone

        run.Set("gauge", 5);
        StageState.StartAreas(null, ["run"]); // without a replay they are just there
        Assert.Equal(5, run.Get("gauge", 0));
    }

    [Fact]
    public void An_area_view_is_just_a_name_and_sees_every_change()
    {
        CommonDataArea score = CommonData.Areas["Score"]; // not made yet
        Assert.Equal("Score", score.Name);
        Assert.False(score.Exists);
        Assert.Empty(score.Keys);
        Assert.False(score.Contains("x"));
        Assert.Equal(5, score.Get("x", 5));

        CommonData.Areas["Score"].Set("x", 1); // through another copy
        Assert.True(score.Exists);
        Assert.Equal(1, score.Get("x", 5));
        Assert.Equal(["x"], score.Keys);

        score.Clear();
        Assert.False(CommonData.Areas["Score"].Exists);
        Assert.False(CommonData.Areas.Contains("Score"));
    }

    [Fact]
    public void The_default_area_has_its_own_area_less_functions()
    {
        CommonData.SetDefault("score", 120);
        CommonData.Areas["other"].Set("score", 7);

        Assert.Equal(120, CommonData.GetDefault("score", -1));
        Assert.Equal(-1, CommonData.GetDefault("missing", -1));
        Assert.Equal(120, CommonData.Areas[CommonData.DefaultArea].Get("score", -1)); // it is the area called "default"
        Assert.Equal(7, CommonData.Areas["other"].Get("score", -1)); // and not the other one
        Assert.True(CommonData.ContainsDefault("score"));
        Assert.Equal(["score"], CommonData.DefaultKeys());

        Assert.True(CommonData.RemoveDefault("score"));
        Assert.False(CommonData.ContainsDefault("score"));

        CommonData.SetDefault("a", 1);
        CommonData.SetDefault("b", 2);
        CommonData.ClearDefault();
        Assert.Empty(CommonData.DefaultKeys());
        Assert.True(CommonData.Areas["other"].Contains("score")); // other areas are not touched
    }

    [Fact]
    public void Only_numbers_enums_bools_strings_and_arrays_are_accepted()
    {
        Assert.Throws<ArgumentException>(() => CommonData.Areas["a"].Set("k", new object()));
        Assert.Throws<ArgumentException>(() => CommonData.Areas["a"].Set("k", new object[] { 1, new object() }));
        Assert.Throws<ArgumentNullException>(() => CommonData.Areas["a"].Set("k", null!));
        Assert.Throws<ArgumentNullException>(() => CommonData.SetDefault("k", null!));
        Assert.Throws<ArgumentNullException>(() => CommonData.Areas["a"].Set("k", new string?[] { "a", null }));
        Assert.Throws<ArgumentException>(() => CommonData.Areas["a"].Set("k", new Dictionary<string, int> { ["x"] = 1 }));
        Assert.Throws<ArgumentException>(() => CommonData.Areas["a"].Set("k", new List<object> { DateTime.Now }));
        Assert.False(CommonData.Areas["a"].Exists); // nothing half-set
    }

    [Fact]
    public void Arrays_and_lists_of_any_kind_go_in_and_come_back_typed()
    {
        var area = CommonData.Areas["arrays"];
        area.Set("ints", new[] { 1, 2, 3 });
        area.Set("doubles", new List<double> { 0.5, 1.5 });
        area.Set("names", new[] { "Reimu", "Marisa" });
        area.Set("flags", new[] { true, false });
        area.Set("grid", new[] { new[] { 1, 2 }, new[] { 3 } });
        area.Set("mixed", new object[] { 1, "two" });

        Assert.Equal([1, 2, 3], area.Get("ints", Array.Empty<int>()));
        Assert.Equal([1L, 2L, 3L], area.Get("ints", Array.Empty<long>()));
        Assert.Equal([1.0, 2.0, 3.0], area.Get("ints", Array.Empty<double>()));
        Assert.Equal([0.5, 1.5], area.Get("doubles", Array.Empty<double>()));
        Assert.Equal([0, 1], area.Get("doubles", Array.Empty<int>())); // cut toward zero, as a single number is
        Assert.Equal(["Reimu", "Marisa"], area.Get("names", Array.Empty<string>()));
        Assert.Equal([true, false], area.Get("flags", Array.Empty<bool>()));
        Assert.Equal([[1, 2], [3]], area.Get("grid", Array.Empty<int[]>()));

        // the list types: a List<T> (or IList<T>) is a list that can grow, the read-only ones an array
        List<string> list = area.Get("names", new List<string>());
        list.Add("Sakuya");
        Assert.Equal(["Reimu", "Marisa", "Sakuya"], list);
        Assert.IsType<List<int>>(area.Get<IList<int>>("ints", []));
        Assert.Equal([1, 2, 3], area.Get<IReadOnlyList<int>>("ints", []));
        Assert.Equal([1, 2, 3], area.Get<IEnumerable<int>>("ints", []));

        // an item of another kind: the fallback, as for a single value
        int[] none = [-1];
        Assert.Same(none, area.Get("mixed", none));
        Assert.Same(none, area.Get("names", none));
        Assert.Same(none, area.Get("grid", none));
        Assert.Equal(new object[] { 1L, "two" }, area.Get("mixed", Array.Empty<object>())); // a whole number reads back as a long
        Assert.Equal(-1, area.Get("ints", -1)); // an array is not a number
    }

    [Fact]
    public void What_is_stored_is_a_copy_both_ways()
    {
        var area = CommonData.Areas["copies"];
        int[] stages = [1, 2];
        area.Set("stages", stages);
        stages[0] = 99; // the caller's array changes later
        Assert.Equal([1, 2], area.Get("stages", Array.Empty<int>()));

        object[] got = area.Get("stages", Array.Empty<object>());
        got[0] = "changed"; // so does an array handed out
        Assert.Equal([1, 2], area.Get("stages", Array.Empty<int>()));
    }

    [Fact]
    public void Arrays_nest_only_as_deep_as_a_file_can_hold()
    {
        object nested = 1;
        for (int i = 0; i < CommonData.MaxDepth; i++) nested = new[] { nested };
        CommonData.Areas["deep"].Set("ok", nested);

        Assert.Throws<ArgumentException>(() => CommonData.Areas["deep"].Set("too", new[] { nested }));

        var looped = new List<object>();
        looped.Add(looped); // a list that holds itself is no endless loop
        Assert.Throws<ArgumentException>(() => CommonData.Areas["deep"].Set("loop", looped));
    }

    private enum Difficulty { Easy, Normal, Hard = 5 }

    [Flags]
    private enum Unlocks : ulong { None = 0, Extra = 1, Phantasm = 1UL << 63 }

    [Fact]
    public void Enums_are_stored_as_their_number_and_come_back_as_enums()
    {
        var area = CommonData.Areas["options"];
        area.Set("difficulty", Difficulty.Hard);
        area.Set("unlocks", Unlocks.Extra | Unlocks.Phantasm); // past long.MaxValue, and past what a double holds exactly
        area.Set("history", new[] { Difficulty.Easy, Difficulty.Hard });

        Assert.Equal(5.0, area.Get("difficulty", 0.0)); // the number, as a file, a replay and Luau see it
        Assert.Equal(Difficulty.Hard, area.Get("difficulty", Difficulty.Easy));
        Assert.Equal((Difficulty?)Difficulty.Hard, area.Get<Difficulty?>("difficulty", null));
        Assert.Equal(Unlocks.Extra | Unlocks.Phantasm, area.Get("unlocks", Unlocks.None));
        Assert.Equal([Difficulty.Easy, Difficulty.Hard], area.Get("history", Array.Empty<Difficulty>()));
        Assert.Equal([Difficulty.Easy, Difficulty.Hard], area.Get("history", new List<Difficulty>()));

        area.Set("difficulty", 3); // a number that is none of its names comes back as it is, as a cast gives it
        Assert.Equal((Difficulty)3, area.Get("difficulty", Difficulty.Easy));
        area.Set("difficulty", "hard"); // not a number: the fallback
        Assert.Equal(Difficulty.Normal, area.Get("difficulty", Difficulty.Normal));
    }

    [Fact]
    public void Decimals_are_stored_as_numbers()
    {
        CommonData.Areas["a"].Set("price", 2.5m);
        CommonData.Areas["a"].Set("prices", new List<decimal> { 1m, 0.25m });
        Assert.Equal(2.5, CommonData.Areas["a"].Get("price", 0.0));
        Assert.Equal(2.5m, CommonData.Areas["a"].Get("price", 0m));
        Assert.Equal([1m, 0.25m], CommonData.Areas["a"].Get("prices", Array.Empty<decimal>()));
    }

    private enum Small : byte { A = 1 }

    [Fact]
    public void Numbers_are_kept_exactly_through_a_file()
    {
        string path = Path.Combine(Path.GetTempPath(), $"dnh-commondata-{Guid.NewGuid():N}", "exact.dat");
        try
        {
            var area = CommonData.Areas["exact"];
            area.Set("max", long.MaxValue);
            area.Set("min", long.MinValue);
            area.Set("past", (1L << 53) + 1); // the first whole number a double cannot hold
            area.Set("unsigned", ulong.MaxValue);
            area.Set("money", 12345678901234567.89m);
            area.Set("tenth", 0.1m);
            area.Set("ratio", 0.1);
            area.Set("ids", new List<long> { long.MaxValue, -1 });
            area.Save(path);

            CommonData.ClearAll();
            Assert.True(area.Load(path));
            Assert.Equal(long.MaxValue, area.Get("max", 0L));
            Assert.Equal(long.MinValue, area.Get("min", 0L));
            Assert.Equal((1L << 53) + 1, area.Get("past", 0L));
            Assert.Equal(ulong.MaxValue, area.Get("unsigned", 0UL));
            Assert.Equal(12345678901234567.89m, area.Get("money", 0m));
            Assert.Equal(0.1m, area.Get("tenth", 0m));
            Assert.Equal(0.1, area.Get("ratio", 0.0));
            Assert.Equal([long.MaxValue, -1L], area.Get("ids", Array.Empty<long>()));

            // read as object, each in the form it is kept in
            Assert.IsType<long>(area.Get<object>("max", 0));
            Assert.IsType<ulong>(area.Get<object>("unsigned", 0));
            Assert.IsType<decimal>(area.Get<object>("money", 0));
            Assert.IsType<double>(area.Get<object>("ratio", 0));
        }
        finally
        {
            if (Path.GetDirectoryName(path) is { } directory && Directory.Exists(directory)) Directory.Delete(directory, true);
        }
    }

    [Fact]
    public void Equal_whole_numbers_are_kept_the_same_way_whatever_their_type()
    {
        byte[] Bytes(object value) => CommonData.Encode(new Dictionary<string, object> { ["k"] = CommonData.Normalize(value) });
        byte[] five = Bytes(5L);
        Assert.Equal(five, Bytes(5));
        Assert.Equal(five, Bytes((byte)5));
        Assert.Equal(five, Bytes(5UL)); // a ulong is only kept as one past long.MaxValue
        Assert.Equal(five, Bytes((Difficulty)5));
        Assert.NotEqual(five, Bytes(5.0)); // a double stays a double
    }

    [Fact]
    public void A_number_read_as_a_type_that_cannot_hold_it_gives_the_fallback()
    {
        var area = CommonData.Areas["a"];
        area.Set("big", 300);
        area.Set("negative", -1);
        area.Set("fraction", -2.9);
        area.Set("huge", 1e300);
        area.Set("nan", double.NaN);
        area.Set("unsigned", ulong.MaxValue);

        Assert.Equal((byte)7, area.Get("big", (byte)7));
        Assert.Equal(300, area.Get("big", 0));
        Assert.Equal(300.0, area.Get("big", 0.0));
        Assert.Equal(Small.A, area.Get("big", Small.A)); // an enum of byte cannot hold it either
        Assert.Equal(9u, area.Get("negative", 9u));
        Assert.Equal(-2, area.Get("fraction", 0)); // cut toward zero, as a cast
        Assert.Equal(-2.9m, area.Get("fraction", 0m));
        Assert.Equal(4m, area.Get("huge", 4m));
        Assert.Equal(4, area.Get("nan", 4));
        Assert.Equal(6L, area.Get("unsigned", 6L));
        Assert.Equal((double)ulong.MaxValue, area.Get("unsigned", 0.0));
        Assert.False(area.Get("big", false)); // a number is not a bool
    }

    [Fact]
    public void A_file_of_the_first_version_still_loads()
    {
        string path = Path.Combine(Path.GetTempPath(), $"dnh-commondata-{Guid.NewGuid():N}", "old.dat");
        try
        {
            Directory.CreateDirectory(Path.GetDirectoryName(path)!);
            using (var writer = new BinaryWriter(File.Create(path)))
            {
                writer.Write(CommonData.Magic);
                writer.Write(1); // version 1: every number a double
                writer.Write(1);
                writer.Write("lives");
                writer.Write((byte)CommonData.Tag.Number);
                writer.Write(3.0);
            }

            Assert.True(CommonData.Areas["old"].Load(path));
            Assert.Equal(3, CommonData.Areas["old"].Get("lives", 0));
            Assert.Equal(3.0, CommonData.Areas["old"].Get<object>("lives", 0));
        }
        finally
        {
            if (Path.GetDirectoryName(path) is { } directory && Directory.Exists(directory)) Directory.Delete(directory, true);
        }
    }

    [Fact]
    public void Typed_arrays_round_trip_through_a_file()
    {
        string path = Path.Combine(Path.GetTempPath(), $"dnh-commondata-{Guid.NewGuid():N}", "arrays.dat");
        try
        {
            CommonData.Areas["saved"].Set("scores", new List<long> { 1200, 800 });
            CommonData.Areas["saved"].Set("grid", new[] { new[] { "a" }, new[] { "b", "c" } });
            CommonData.Areas["saved"].Save(path);

            CommonData.ClearAll();
            Assert.True(CommonData.Areas["saved"].Load(path));
            Assert.Equal([1200L, 800L], CommonData.Areas["saved"].Get("scores", Array.Empty<long>()));
            Assert.Equal([["a"], ["b", "c"]], CommonData.Areas["saved"].Get("grid", Array.Empty<string[]>()));
        }
        finally
        {
            if (Path.GetDirectoryName(path) is { } directory && Directory.Exists(directory)) Directory.Delete(directory, true);
        }
    }

    [Fact]
    public void An_area_round_trips_through_a_file()
    {
        string path = Path.Combine(Path.GetTempPath(), $"dnh-commondata-{Guid.NewGuid():N}", "area.dat");
        try
        {
            CommonData.Areas["saved"].Set("n", 3.5);
            CommonData.Areas["saved"].Set("b", true);
            CommonData.Areas["saved"].Set("s", "日本語");
            CommonData.Areas["saved"].Set("list", new object[] { 1, "two", new object[] { false } });
            CommonData.Areas["saved"].Save(path); // A2

            CommonData.ClearAll();
            Assert.True(CommonData.Areas["restored"].Load(path));

            Assert.Equal(3.5, CommonData.Areas["restored"].Get("n", 0.0));
            Assert.True(CommonData.Areas["restored"].Get("b", false));
            Assert.Equal("日本語", CommonData.Areas["restored"].Get("s", ""));

            object[] list = CommonData.Areas["restored"].Get("list", Array.Empty<object>());
            Assert.Equal(1L, list[0]);
            Assert.Equal("two", list[1]);
            Assert.Equal(new object[] { false }, (object[])list[2]);
            Assert.Equal(["b", "list", "n", "s"], CommonData.Areas["restored"].Keys.Order());
        }
        finally
        {
            if (Path.GetDirectoryName(path) is { } directory && Directory.Exists(directory)) Directory.Delete(directory, true);
        }
    }

    [Fact]
    public void The_save_name_is_the_games_until_a_script_sets_one_and_again_after_it()
    {
        var gameName = CommonData.GameName;
        CommonData.GameName = () => "MyFolder";
        try
        {
            Assert.Equal("data/MyFolder/Score.dat", CommonData.DefaultPath("Score"));
            CommonData.SaveName = "Mine";
            Assert.Equal("data/Mine/Score.dat", CommonData.DefaultPath("Score"));
            HostEntry.ForgetScripts(); // the last script is gone: the next one may be another game
            Assert.Equal("MyFolder", CommonData.SaveName);
        }
        finally
        {
            CommonData.GameName = gameName;
            CommonData.ForgetSaveName();
        }
    }

    [Fact]
    public void The_data_goes_when_another_game_starts_and_stays_when_the_same_one_does()
    {
        var gameName = CommonData.GameName;
        void Load(string game)
        {
            CommonData.GameName = () => game;
            HostEntry.RememberContext("script-test-common-data", "script/x/");
        }
        try
        {
            Load("First");
            CommonData.Areas["Score"].Set("k", 1);
            CommonData.SetDefault("k", 2);

            HostEntry.ForgetScripts();
            Load("First"); // played again
            Assert.Equal(1, CommonData.Areas["Score"].Get("k", 0));

            HostEntry.ForgetScripts();
            Load("Second");
            Assert.False(CommonData.Areas["Score"].Exists);
            Assert.False(CommonData.ContainsDefault("k"));
        }
        finally
        {
            CommonData.GameName = gameName;
            CommonData.EnterGame();
        }
    }

    [Fact]
    public void A_file_of_an_older_version_is_loaded_until_there_is_a_new_one()
    {
        string area = $"area{Guid.NewGuid():N}", name = $"test{Guid.NewGuid():N}";
        string unnamed = $"data/game_common_{area}.dat", named = $"data/{name}_common_{area}.dat";
        var data = CommonData.Areas[area];
        try
        {
            data.Set("from", "old unnamed");
            data.Save(unnamed);
            Assert.True(data.Load()); // no name set: the old files were called "game"

            CommonData.SaveName = name;
            Assert.False(data.Load()); // a name of its own: the "game" file is not its
            data.Set("from", "old named");
            data.Save(named);
            data.Clear();
            Assert.True(data.Load());
            Assert.Equal("old named", data.Get("from", ""));

            data.Set("from", "new");
            data.Save();
            data.Clear();
            Assert.True(data.Load());
            Assert.Equal("new", data.Get("from", ""));
            Assert.True(File.Exists(named)); // the old one is left alone
        }
        finally
        {
            CommonData.ForgetSaveName();
            File.Delete(unnamed);
            File.Delete(named);
            if (Directory.Exists($"data/{name}")) Directory.Delete($"data/{name}", true);
            if (Directory.Exists("data") && !Directory.EnumerateFileSystemEntries("data").Any()) Directory.Delete("data");
        }
    }

    [Fact]
    public void Without_a_path_the_file_is_the_default_path_of_the_area()
    {
        CommonData.SaveName = $"test{Guid.NewGuid():N}"; // a name no other file has
        string path = CommonData.DefaultPath("Score");
        try
        {
            Assert.Equal($"data/{CommonData.SaveName}/Score.dat", path);

            CommonData.Areas["Score"].Set("High_Score", 123456.0);
            CommonData.Areas["Score"].Save(); // A1
            Assert.True(File.Exists(path));

            CommonData.ClearAll();
            Assert.False(CommonData.Areas["Option"].Load()); // A1 of an area never saved: no file
            Assert.True(CommonData.Areas["Score"].Load()); // A1
            Assert.Equal(123456.0, CommonData.Areas["Score"].Get("High_Score", 0.0));
        }
        finally
        {
            Directory.Delete(Path.GetDirectoryName(path)!, true);
            CommonData.ForgetSaveName();
            if (Directory.Exists("data") && !Directory.EnumerateFileSystemEntries("data").Any()) Directory.Delete("data");
        }
    }

    [Fact]
    public void A_missing_or_damaged_file_leaves_the_area_alone()
    {
        string path = Path.Combine(Path.GetTempPath(), $"dnh-commondata-{Guid.NewGuid():N}.dat");
        try
        {
            CommonData.Areas["keep"].Set("keep", 1);
            Assert.False(CommonData.Areas["keep"].Load(path)); // missing

            File.WriteAllBytes(path, [1, 2, 3, 4, 5, 6, 7, 8]); // not a CommonData file
            Assert.False(CommonData.Areas["keep"].Load(path));

            CommonData.Areas["keep"].Set("n", 1);
            CommonData.Areas["keep"].Save(path);
            byte[] bytes = File.ReadAllBytes(path);
            File.WriteAllBytes(path, bytes[..^3]); // truncated in the middle of a value
            Assert.False(CommonData.Areas["keep"].Load(path));

            Assert.Equal(1, CommonData.Areas["keep"].Get("keep", 0));
        }
        finally
        {
            File.Delete(path);
        }
    }
}
