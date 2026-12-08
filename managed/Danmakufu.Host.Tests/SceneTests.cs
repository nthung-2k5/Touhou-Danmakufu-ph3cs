using Danmakufu.Host;

namespace Danmakufu.Host.Tests;

public class SceneTests
{
    private static void Run(TaskManager tasks, int frames)
    {
        for (int i = 0; i < frames; i++) tasks.Tick();
    }

    /// <summary>A script that runs <paramref name="body"/> as its main loop, with access to StartScene / PlayScene.</summary>
    private sealed class Host(Func<Host, DanmakuTask> body) : DanmakufuScript
    {
        public override IEnumerable<Yield> MainLoop() => body(this);

        public SceneRun<T> Start<T>(Scene<T> scene) => StartScene(scene);

        public DanmakuTask<T> PlayIt<T>(Scene<T> scene) => PlayScene(scene);

        public void Add(IEnumerable<Yield> routine) => AddTask(routine);
    }

    private static TaskManager Attach(Host host)
    {
        var tasks = new TaskManager();
        host.Attach(tasks, "");
        tasks.Add(host.MainLoop());
        return tasks;
    }

    private sealed class Answer(int frames, int value, List<string>? log = null, int childFrames = 0) : Scene<int>
    {
        protected override async DanmakuTask<int> Play()
        {
            if (childFrames > 0) AddTask(Child());
            await Wait.Frames(frames);
            log?.Add("play returns");
            return value;
        }

        private async DanmakuTask Child()
        {
            await Wait.Frames(childFrames);
            log?.Add("child ends");
        }
    }

    [Fact]
    public void Playing_a_scene_gives_its_result()
    {
        int got = 0;
        var tasks = Attach(new Host(async host => got = await host.PlayIt(new Answer(3, 42))));
        Run(tasks, 10);
        Assert.Equal(42, got);
        Assert.Equal(0, tasks.Count);
    }

    [Fact]
    public void A_scene_is_done_only_once_its_tasks_have_ended()
    {
        var log = new List<string>();
        var tasks = Attach(new Host(async host =>
        {
            int value = await host.PlayIt(new Answer(2, 7, log, childFrames: 6));
            log.Add($"got {value}");
        }));
        Run(tasks, 15);
        Assert.Equal(["play returns", "child ends", "got 7"], log);
    }

    [Fact]
    public void Closing_a_scene_stops_it_and_its_tasks_at_once()
    {
        var log = new List<string>();
        SceneRun<int>? run = null;
        var tasks = Attach(new Host(async host =>
        {
            run = host.Start(new Answer(100, 1, log, childFrames: 100));
            await Wait.Frames(3);
            run.Close();
            log.Add($"closed, done: {run.IsDone}, result: {run.HasResult}");
        }));
        Run(tasks, 200);
        Assert.Equal(["closed, done: True, result: False"], log);
        Assert.Throws<InvalidOperationException>(() => run!.Result);
    }

    private sealed class Outer : Scene<string>
    {
        protected override async DanmakuTask<string> Play() => $"outer({await PlayScene(new Answer(2, 5))})";
    }

    [Fact]
    public void Scenes_nest_and_results_travel_up_the_tree()
    {
        string? got = null;
        var tasks = Attach(new Host(async host => got = await host.PlayIt(new Outer())));
        Run(tasks, 20);
        Assert.Equal("outer(5)", got);
    }

    [Fact]
    public void A_scene_first_runs_the_frame_after_it_is_started()
    {
        var log = new List<string>();
        int frame = 0;
        var tasks = Attach(new Host(async host =>
        {
            log.Add($"start@{frame}");
            SceneRun<int> run = host.Start(new Probe(log, () => frame));
            await run;
            log.Add($"done@{frame}");
        }));
        for (; frame < 10; frame++) tasks.Tick();
        // the starter runs before the scene in a frame: it sees the scene end at its next run
        Assert.Equal(["start@0", "probe@1", "done@2"], log);
    }

    private sealed class Probe(List<string> log, Func<int> frame) : Scene<int>
    {
        protected override async DanmakuTask<int> Play()
        {
            log.Add($"probe@{frame()}");
            await Wait.Frames(0);
            return 0;
        }
    }

    [Fact]
    public void Stopping_the_starter_stops_the_scene()
    {
        var log = new List<string>();
        var tasks = Attach(new Host(async host =>
        {
            await host.PlayIt(new Answer(100, 1, log, childFrames: 100));
            log.Add("never");
        }));
        Run(tasks, 3);
        tasks.Clear();
        Run(tasks, 200);
        Assert.Empty(log);
    }
}
