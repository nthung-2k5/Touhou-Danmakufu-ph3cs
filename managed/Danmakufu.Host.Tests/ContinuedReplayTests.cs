using Danmakufu.Host;

namespace Danmakufu.Host.Tests;

// A stage continued after its player went out (StageRun.Continue) stopped recording at the game over, so a replay file holding it
// would not play back: it is refused. (Continuing needs the engine; the runner's rules are tested natively, StageRunnerTest.cpp.)
public class ContinuedReplayTests
{
    private static ReplayFile FileWith(params bool[] continued)
    {
        var file = new ReplayFile();
        foreach (bool c in continued) file.Stages.Add(new StageReplay { Keys = [1, 2, 3], IsContinued = c });
        return file;
    }

    [Fact]
    public void A_file_of_stages_played_through_can_be_saved()
    {
        string path = Path.Combine(Path.GetTempPath(), $"dnh-continued-{Guid.NewGuid():N}.rpy");
        try
        {
            ReplayFile file = FileWith(false, false);
            Assert.True(file.CanSave);
            file.Save(path);
            Assert.True(File.Exists(path));
        }
        finally
        {
            File.Delete(path);
        }
    }

    [Fact]
    public void A_file_holding_a_continued_stage_is_refused()
    {
        string path = Path.Combine(Path.GetTempPath(), $"dnh-continued-{Guid.NewGuid():N}.rpy");
        ReplayFile file = FileWith(false, true);

        Assert.False(file.CanSave);
        Assert.Throws<InvalidOperationException>(() => file.Save(path));
        Assert.False(File.Exists(path)); // nothing half-written
    }

    [Fact]
    public void The_save_screen_does_not_come_up_for_it()
    {
        // (it would make sprites first: an engine call, which fails here)
        Assert.Empty(ReplayScenes.Save(new ReplayStore("test"), "", FileWith(true)));
    }

    [Fact]
    public void A_new_stage_replay_is_not_continued() => Assert.False(new StageReplay().IsContinued);
}
