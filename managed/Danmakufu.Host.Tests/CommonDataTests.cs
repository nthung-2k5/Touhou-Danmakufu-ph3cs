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
        CommonData.Set("score", 120);
        CommonData.Set("score", 7, "other");

        Assert.Equal(120, CommonData.Get("score", -1));
        Assert.Equal(7, CommonData.Get("score", -1, "other"));
        Assert.Equal(-1, CommonData.Get("missing", -1));
        Assert.Equal("x", CommonData.Get("score", "x")); // a number is not a string
        Assert.True(CommonData.Contains("score"));
        Assert.True(CommonData.Remove("score"));
        Assert.False(CommonData.Contains("score"));
    }

    [Fact]
    public void Only_numbers_bools_strings_and_arrays_are_accepted()
    {
        Assert.Throws<ArgumentException>(() => CommonData.Set("k", new object()));
        Assert.Throws<ArgumentException>(() => CommonData.Set("k", new object[] { 1, new object() }));
        Assert.Throws<ArgumentNullException>(() => CommonData.Set("k", null!));
    }

    [Fact]
    public void An_area_round_trips_through_a_file()
    {
        string path = Path.Combine(Path.GetTempPath(), $"dnh-commondata-{Guid.NewGuid():N}", "area.dat");
        try
        {
            CommonData.Set("n", 3.5);
            CommonData.Set("b", true);
            CommonData.Set("s", "日本語");
            CommonData.Set("list", new object[] { 1, "two", new object[] { false } });
            CommonData.Save(path);

            CommonData.ClearAll();
            Assert.True(CommonData.Load(path, "restored"));

            Assert.Equal(3.5, CommonData.Get("n", 0.0, "restored"));
            Assert.True(CommonData.Get("b", false, "restored"));
            Assert.Equal("日本語", CommonData.Get("s", "", "restored"));

            object[] list = CommonData.Get("list", Array.Empty<object>(), "restored");
            Assert.Equal(1.0, list[0]);
            Assert.Equal("two", list[1]);
            Assert.Equal(new object[] { false }, (object[])list[2]);
            Assert.Equal(["b", "list", "n", "s"], CommonData.Keys("restored").Order());
        }
        finally
        {
            if (Path.GetDirectoryName(path) is { } directory && Directory.Exists(directory)) Directory.Delete(directory, true);
        }
    }

    [Fact]
    public void A_missing_or_damaged_file_leaves_the_area_alone()
    {
        string path = Path.Combine(Path.GetTempPath(), $"dnh-commondata-{Guid.NewGuid():N}.dat");
        try
        {
            CommonData.Set("keep", 1);
            Assert.False(CommonData.Load(path)); // missing

            File.WriteAllBytes(path, [1, 2, 3, 4, 5, 6, 7, 8]); // not a CommonData file
            Assert.False(CommonData.Load(path));

            CommonData.Set("n", 1);
            CommonData.Save(path);
            byte[] bytes = File.ReadAllBytes(path);
            File.WriteAllBytes(path, bytes[..^3]); // truncated in the middle of a value
            Assert.False(CommonData.Load(path));

            Assert.Equal(1, CommonData.Get("keep", 0));
        }
        finally
        {
            File.Delete(path);
        }
    }
}
