using Danmakufu.Host;

namespace Danmakufu.Host.Tests;

public class AssetLoadTests
{
    // PreloadState (Assets/PreloadList.hpp)
    private const int None = 0, Loading = 1, Ready = 2, Failed = 3;

    [Fact]
    public void The_outcome_follows_the_engine_and_then_stays()
    {
        int state = Loading;
        var load = new AssetLoad("a.png", path => path == "a.png" ? state : Failed);
        Assert.Equal("a.png", load.Path);
        Assert.False(load.IsDone);
        Assert.False(load.Succeeded);

        state = Ready;
        Assert.True(load.Succeeded);

        state = None; // let go of since
        Assert.True(load.IsDone);
        Assert.True(load.Succeeded);
    }

    [Theory]
    [InlineData(Failed)]
    [InlineData(None)]
    public void A_load_that_failed_or_was_let_go_of_is_done_without_success(int state)
    {
        var load = new AssetLoad("a.png", _ => state);
        Assert.True(load.IsDone);
        Assert.False(load.Succeeded);
    }

    [Fact]
    public void Awaiting_gives_whether_it_loaded()
    {
        int good = Loading, bad = Loading;
        var log = new List<string>();
        var tasks = new TaskManager();
        tasks.Add(Body());
        tasks.Tick();
        Assert.Empty(log);
        good = Ready;
        tasks.Tick();
        Assert.Equal(["good True"], log);
        bad = Failed;
        tasks.Tick();
        Assert.Equal(["good True", "bad False"], log);
        return;

        async DanmakuTask Body()
        {
            log.Add($"good {await new AssetLoad("good", _ => good)}");
            log.Add($"bad {await new AssetLoad("bad", _ => bad)}");
        }
    }

    [Fact]
    public void All_waits_for_every_load_however_it_ends()
    {
        int a = Loading, b = Loading;
        bool done = false;
        var tasks = new TaskManager();
        tasks.Add(Body());
        tasks.Tick();
        a = Failed;
        tasks.Tick();
        Assert.False(done);
        b = Ready;
        tasks.Tick();
        Assert.True(done);
        return;

        IEnumerable<Yield> Body()
        {
            yield return AssetLoad.All(new AssetLoad("a", _ => a), new AssetLoad("b", _ => b));
            done = true;
        }
    }
}
