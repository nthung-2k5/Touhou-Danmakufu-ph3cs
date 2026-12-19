using Danmakufu.Host;

namespace Danmakufu.Host.Tests;

/// <summary>
/// Asking a task to stop (<see cref="TaskHandle.RequestStop"/>, like C++'s jthread request_stop): nothing is cut off, the task decides.
/// Frame 1 is the first Tick. tests/native/StdlibTaskOwnerTest.cpp checks the same for Luau's handle:requestStop().
/// </summary>
public class StopRequestTests
{
    private static void Tick(TaskManager tasks, int frames)
    {
        for (int i = 0; i < frames; i++) tasks.Tick();
    }

    [Fact]
    public void A_request_stops_nothing_the_task_reads_it_and_ends_in_its_own_way()
    {
        var log = new List<string>();
        var tasks = new TaskManager();

        IEnumerable<Yield> Attack()
        {
            TaskHandle self = TaskHandle.Current;
            while (!self.StopRequested)
            {
                log.Add("shot");
                yield return Wait.Frame;
            }
            log.Add("wind down");
            yield return Wait.Frames(2);
            log.Add("done");
        }

        TaskHandle attack = tasks.Add(Attack());
        Tick(tasks, 2);
        attack.RequestStop();
        Assert.True(attack.StopRequested);
        Assert.False(attack.IsDone); // asked, not stopped
        Tick(tasks, 4);
        Assert.Equal(["shot", "shot", "wind down", "done"], log);
        Assert.True(attack.IsDone);
    }

    [Fact]
    public void A_task_that_never_looks_goes_on()
    {
        int frames = 0;
        var tasks = new TaskManager();

        IEnumerable<Yield> Forever()
        {
            while (true)
            {
                frames++;
                yield return Wait.Frame;
            }
        }

        TaskHandle task = tasks.Add(Forever());
        tasks.Tick();
        task.RequestStop();
        Tick(tasks, 3);
        Assert.Equal(4, frames);
        Assert.False(task.IsDone);
        task.Stop(); // the stop that does not ask
        Assert.True(task.IsDone);
    }

    [Fact]
    public void WhenStopRequested_wakes_a_sleeping_task_and_ends_if_the_task_ends_unasked()
    {
        var log = new List<string>();
        var tasks = new TaskManager();
        int frame = 0;

        async DanmakuTask Sleeper()
        {
            TaskHandle self = TaskHandle.Current;
            await Wait.Any(Wait.Frames(100), self.WhenStopRequested);
            log.Add($"woke {frame}");
        }

        TaskHandle sleeper = tasks.Add(Sleeper());
        TaskHandle brief = tasks.Add(async () => await Wait.Frames(2));
        tasks.Add(async () =>
        {
            await brief.WhenStopRequested; // never asked: done once it has ended
            log.Add($"brief over {frame}");
        });

        for (int i = 0; i < 6; i++)
        {
            frame++;
            if (frame == 4) sleeper.RequestStop();
            tasks.Tick();
        }
        Assert.Equal(["brief over 3", "woke 4"], log);
    }

    [Fact]
    public void The_branches_of_its_waits_are_asked_with_it_the_tasks_that_belong_to_it_are_not()
    {
        var tasks = new TaskManager();
        bool branchSaw = false;
        TaskHandle? child = null;

        IEnumerable<Yield> Branch()
        {
            TaskHandle self = TaskHandle.Current;
            while (!self.StopRequested) yield return Wait.Frame;
            branchSaw = true;
        }

        IEnumerable<Yield> Parent()
        {
            child = tasks.Add(Forever(), owner: TaskHandle.Current);
            yield return Wait.All(Branch());
        }

        static IEnumerable<Yield> Forever()
        {
            while (true) yield return Wait.Frame;
        }

        TaskHandle parent = tasks.Add(Parent());
        Tick(tasks, 3);
        parent.RequestStop();
        Tick(tasks, 3);
        Assert.True(branchSaw);
        Assert.False(child!.StopRequested); // not asked ...
        Assert.True(child.IsDone);          // ... but it ended with the parent
        Assert.True(parent.IsDone);
    }

    [Fact]
    public void A_repeating_tween_asked_to_stop_finishes_the_round_it_is_on()
    {
        var values = new List<float>();
        var tasks = new TaskManager();
        TaskHandle? pulse = null;

        IEnumerable<Yield> Body()
        {
            pulse = Tween.Value(0f, 10f, 4, values.Add).Repeat(-1).Yoyo().Start();
            yield return Wait.Frames(6); // the pulse runs on frames 2 .. 6: 2.5 5 7.5 10, then 7.5
            pulse.RequestStop();
        }

        tasks.Add(Body());
        Tick(tasks, 20);
        // asked on frame 7, in its backward round: it plays that round out (5, 2.5, 0) and ends
        Assert.Equal([2.5f, 5f, 7.5f, 10f, 7.5f, 5f, 2.5f, 0f], values);
        Assert.True(pulse!.IsDone);
    }
}
