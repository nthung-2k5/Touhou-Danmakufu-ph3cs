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
    public void Only_numbers_bools_strings_and_arrays_are_accepted()
    {
        Assert.Throws<ArgumentException>(() => CommonData.Areas["a"].Set("k", new object()));
        Assert.Throws<ArgumentException>(() => CommonData.Areas["a"].Set("k", new object[] { 1, new object() }));
        Assert.Throws<ArgumentNullException>(() => CommonData.Areas["a"].Set("k", null!));
        Assert.Throws<ArgumentNullException>(() => CommonData.SetDefault("k", null!));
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
            Assert.Equal(1.0, list[0]);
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
    public void Without_a_path_the_file_is_the_default_path_of_the_area()
    {
        string oldName = CommonData.SaveName;
        CommonData.SaveName = $"test{Guid.NewGuid():N}"; // a name no other file has
        string path = CommonData.DefaultPath("Score");
        try
        {
            Assert.Equal($"data/{CommonData.SaveName}_common_Score.dat", path);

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
            CommonData.SaveName = oldName;
            File.Delete(path);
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
