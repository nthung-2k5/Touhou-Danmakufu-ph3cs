using Danmakufu.Host;

namespace Danmakufu.Host.Tests;

public class TaskManagerTests
{
    private static IEnumerable<object?> Record(List<string> log, string name, int steps)
    {
        for (int i = 0; i < steps; i++)
        {
            log.Add($"{name}{i}");
            yield return null;
        }
    }

    [Fact]
    public void A_task_advances_once_per_tick_and_is_dropped_when_it_finishes()
    {
        var log = new List<string>();
        var tasks = new TaskManager();
        tasks.Add(Record(log, "a", 2));
        Assert.Equal(1, tasks.Count);

        tasks.Tick();
        Assert.Equal(["a0"], log);
        tasks.Tick();
        Assert.Equal(["a0", "a1"], log);
        Assert.Equal(1, tasks.Count); // finished its body but not yet observed as finished

        tasks.Tick();
        Assert.Equal(0, tasks.Count);
    }

    [Fact]
    public void Tasks_run_in_creation_order_every_tick()
    {
        var log = new List<string>();
        var tasks = new TaskManager();
        tasks.Add(Record(log, "a", 2));
        tasks.Add(Record(log, "b", 2));
        tasks.Add(Record(log, "c", 2));

        tasks.Tick();
        tasks.Tick();

        Assert.Equal(["a0", "b0", "c0", "a1", "b1", "c1"], log);
    }

    [Fact]
    public void A_task_added_mid_tick_first_runs_on_the_next_tick()
    {
        var log = new List<string>();
        var tasks = new TaskManager();

        IEnumerable<object?> Spawner()
        {
            log.Add("spawner");
            tasks.Add(Record(log, "child", 1));
            yield return null;
            log.Add("spawner-again");
            yield return null;
        }

        tasks.Add(Spawner());
        tasks.Tick();
        Assert.Equal(["spawner"], log); // the child exists but has not run yet

        tasks.Tick();
        Assert.Equal(["spawner", "spawner-again", "child0"], log);
    }

    [Fact]
    public void Yielding_a_sub_routine_runs_it_inside_the_same_task_and_then_resumes()
    {
        var log = new List<string>();
        var tasks = new TaskManager();

        IEnumerable<object?> Main()
        {
            log.Add("before");
            yield return Record(log, "sub", 2);
            log.Add("after");
            yield return null;
        }

        tasks.Add(Main());
        tasks.Tick();
        Assert.Equal(["before", "sub0"], log);
        tasks.Tick();
        Assert.Equal(["before", "sub0", "sub1"], log);
        tasks.Tick(); // the sub-routine ends and the parent continues within the same tick
        Assert.Equal(["before", "sub0", "sub1", "after"], log);
    }

    [Fact]
    public void A_sub_routine_that_yields_nothing_does_not_cost_a_frame()
    {
        var log = new List<string>();
        var tasks = new TaskManager();

        IEnumerable<object?> Empty() { yield break; }

        IEnumerable<object?> Main()
        {
            yield return Empty();
            log.Add("ran");
            yield return null;
        }

        tasks.Add(Main());
        tasks.Tick();
        Assert.Equal(["ran"], log);
    }

    [Fact]
    public void A_throwing_task_ends_without_stopping_the_others()
    {
        var log = new List<string>();
        var tasks = new TaskManager();

        IEnumerable<object?> Bad()
        {
            yield return null;
            throw new InvalidOperationException("boom");
        }

        tasks.Add(Bad());
        tasks.Add(Record(log, "ok", 3));

        var stderr = Console.Error;
        Console.SetError(TextWriter.Null); // the manager reports task failures on stderr
        try
        {
            tasks.Tick();
            tasks.Tick(); // Bad throws here
            tasks.Tick();
        }
        finally
        {
            Console.SetError(stderr);
        }

        Assert.Equal(["ok0", "ok1", "ok2"], log);
        Assert.Equal(1, tasks.Count);
    }

    [Fact]
    public void RequestStop_ends_everything_at_the_end_of_the_current_tick()
    {
        var log = new List<string>();
        var tasks = new TaskManager();

        IEnumerable<object?> Stopper()
        {
            log.Add("stop");
            tasks.RequestStop();
            yield return null;
            log.Add("never");
        }

        tasks.Add(Stopper());
        tasks.Add(Record(log, "other", 5));

        tasks.Tick();
        Assert.Equal(["stop", "other0"], log); // the rest of the tick still runs
        Assert.Equal(0, tasks.Count);

        tasks.Tick();
        Assert.Equal(["stop", "other0"], log);
    }

    // Never finishes; records whether its enumerator was disposed. (A C# iterator that was never started has
    // no finally block to observe, so a hand-written enumerator is needed to see a pending routine disposed.)
    private sealed class Endless : IEnumerable<object?>, IEnumerator<object?>
    {
        public bool Disposed { get; private set; }
        public object? Current => null;
        public bool MoveNext() => true;
        public void Reset() { }
        public void Dispose() => Disposed = true;
        public IEnumerator<object?> GetEnumerator() => this;
        System.Collections.IEnumerator System.Collections.IEnumerable.GetEnumerator() => this;
    }

    [Fact]
    public void Clear_disposes_running_and_pending_routines()
    {
        var running = new Endless();
        var pending = new Endless();

        var tasks = new TaskManager();
        tasks.Add(running);
        tasks.Tick();
        tasks.Add(pending);
        Assert.Equal(2, tasks.Count);

        tasks.Clear();

        Assert.Equal(0, tasks.Count);
        Assert.True(running.Disposed);
        Assert.True(pending.Disposed);
    }
}
