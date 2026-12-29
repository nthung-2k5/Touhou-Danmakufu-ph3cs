using Danmakufu.Host;

namespace Danmakufu.Host.Tests;

public class DanmakuTaskTests
{
    private static void TickUntilDone(TaskManager tasks, int limit = 1000)
    {
        for (int i = 0; i < limit && tasks.Count > 0; i++) tasks.Tick();
        Assert.Equal(0, tasks.Count);
    }

    // The same pattern twice: as an iterator, and as an async method. Their logs must match frame for frame.
    private static IEnumerable<Yield> PatternIterator(List<string> log, Func<int> frame)
    {
        log.Add($"start@{frame()}");
        yield return Wait.Frames(3);
        log.Add($"after3@{frame()}");
        yield return Wait.Until(() => frame() >= 7);
        log.Add($"until@{frame()}");
        yield return SubIterator(log, frame);
        log.Add($"sub-done@{frame()}");
        yield return Wait.Frames(0);
        log.Add($"zero@{frame()}");
        yield return Wait.All(SubIterator(log, frame), Wait.Frames(5));
        log.Add($"all@{frame()}");
    }

    private static IEnumerable<Yield> SubIterator(List<string> log, Func<int> frame)
    {
        log.Add($"sub@{frame()}");
        yield return Wait.Frame;
        log.Add($"sub1@{frame()}");
        yield return Wait.Frame;
    }

    private static async DanmakuTask PatternAsync(List<string> log, Func<int> frame)
    {
        log.Add($"start@{frame()}");
        await Wait.Frames(3);
        log.Add($"after3@{frame()}");
        await Wait.Until(() => frame() >= 7);
        log.Add($"until@{frame()}");
        await SubAsync(log, frame);
        log.Add($"sub-done@{frame()}");
        await Wait.Frames(0);
        log.Add($"zero@{frame()}");
        await Wait.All(SubAsync(log, frame), Wait.Frames(5));
        log.Add($"all@{frame()}");
    }

    private static async DanmakuTask SubAsync(List<string> log, Func<int> frame)
    {
        log.Add($"sub@{frame()}");
        await Wait.Frame;
        log.Add($"sub1@{frame()}");
        await Wait.Frame;
    }

    private static List<string> Play(Func<List<string>, Func<int>, IEnumerable<Yield>> pattern)
    {
        var log = new List<string>();
        int frame = 0;
        var tasks = new TaskManager();
        tasks.Add(pattern(log, () => frame));
        for (; frame < 40; frame++) tasks.Tick();
        Assert.Equal(0, tasks.Count);
        return log;
    }

    [Fact]
    public void An_async_routine_runs_frame_for_frame_like_the_iterator_it_replaces()
    {
        List<string> iterator = Play(PatternIterator);
        List<string> async = Play((log, frame) => PatternAsync(log, frame));
        Assert.Equal(iterator, async);
        Assert.Equal(10, async.Count);
    }

    [Fact]
    public void Calling_an_async_routine_runs_nothing_until_a_task_runs_it()
    {
        var log = new List<string>();
        DanmakuTask task = SubAsync(log, () => 0);
        Assert.Empty(log);

        var tasks = new TaskManager();
        tasks.Add(task);
        Assert.Empty(log); // added mid-frame: starts at the next tick, like any task
        tasks.Tick();
        Assert.Equal(["sub@0"], log);
    }

    private static async DanmakuTask<int> Count(int frames)
    {
        int counted = 0;
        for (int i = 0; i < frames; i++)
        {
            counted++;
            await Wait.Frame;
        }
        return counted * 10;
    }

    [Fact]
    public void Awaiting_a_task_gives_its_result()
    {
        int result = 0;
        async DanmakuTask Parent()
        {
            result = await Count(3) + await Count(2);
        }

        var tasks = new TaskManager();
        tasks.Add(Parent());
        TickUntilDone(tasks);
        Assert.Equal(50, result);
    }

    [Fact]
    public void A_result_finished_without_waiting_is_given_in_the_same_frame()
    {
        var log = new List<string>();
        async DanmakuTask Parent()
        {
            int zero = await Count(0);
            log.Add($"got {zero}");
        }

        var tasks = new TaskManager();
        tasks.Add(Parent());
        tasks.Tick();
        Assert.Equal(["got 0"], log);
    }

    [Fact]
    public void An_iterator_can_yield_an_async_routine_and_an_async_one_can_await_an_iterator()
    {
        var log = new List<string>();
        IEnumerable<Yield> Outer()
        {
            yield return SubAsync(log, () => 0);
            log.Add("outer");
        }

        async DanmakuTask OuterAsync()
        {
            await SubIterator(log, () => 0);
            log.Add("outer-async");
        }

        var tasks = new TaskManager();
        tasks.Add(Outer());
        TickUntilDone(tasks);
        tasks.Add(OuterAsync());
        TickUntilDone(tasks);
        Assert.Equal(["sub@0", "sub1@0", "outer", "sub@0", "sub1@0", "outer-async"], log);
    }

    [Fact]
    public void Stopping_the_task_runs_the_finally_blocks_of_every_awaiting_level()
    {
        var log = new List<string>();
        async DanmakuTask Inner()
        {
            try
            {
                await Wait.Frames(100);
                log.Add("inner never");
            }
            finally
            {
                log.Add("inner finally");
            }
        }

        async DanmakuTask Outer()
        {
            try
            {
                await Inner();
                log.Add("outer never");
            }
            finally
            {
                log.Add("outer finally");
            }
        }

        var tasks = new TaskManager();
        TaskHandle handle = tasks.Add(Outer());
        tasks.Tick();
        tasks.Tick();
        handle.Stop();
        Assert.Equal(["inner finally", "outer finally"], log);
        Assert.True(handle.IsDone);
        tasks.Tick();
        Assert.Equal(0, tasks.Count);
    }

    [Fact]
    public void A_finally_block_that_awaits_after_a_stop_does_not_wait()
    {
        var log = new List<string>();
        async DanmakuTask Routine()
        {
            try
            {
                await Wait.Frames(100);
            }
            finally
            {
                log.Add("cleanup");
                try
                {
                    await Wait.Frames(10);
                    log.Add("never");
                }
                catch (TaskStoppedException)
                {
                    log.Add("stopped again");
                }
            }
        }

        var tasks = new TaskManager();
        TaskHandle handle = tasks.Add(Routine());
        tasks.Tick();
        handle.Stop();
        Assert.Equal(["cleanup", "stopped again"], log);
    }

    [Fact]
    public void Wait_any_stops_a_losing_async_branch()
    {
        var log = new List<string>();
        async DanmakuTask Loser()
        {
            try
            {
                await Wait.Frames(100);
            }
            finally
            {
                log.Add("loser cleaned up");
            }
        }

        async DanmakuTask Race()
        {
            var winner = new Result<int>();
            await Wait.Any(winner, Loser(), Wait.Frames(3));
            log.Add($"winner {winner.Value}");
        }

        var tasks = new TaskManager();
        tasks.Add(Race());
        TickUntilDone(tasks);
        Assert.Equal(["loser cleaned up", "winner 1"], log);
    }

    [Fact]
    public void An_exception_reaches_the_awaiting_task()
    {
        string? caught = null;
        async DanmakuTask Throws()
        {
            await Wait.Frame;
            throw new InvalidOperationException("boom");
        }

        async DanmakuTask Catches()
        {
            try
            {
                await Throws();
            }
            catch (InvalidOperationException e)
            {
                caught = e.Message;
            }
        }

        var tasks = new TaskManager();
        tasks.Add(Catches());
        TickUntilDone(tasks);
        Assert.Equal("boom", caught);
    }

    [Fact]
    public void An_uncaught_exception_ends_only_its_own_task()
    {
        var log = new List<string>();
        async DanmakuTask Throws()
        {
            await Wait.Frame;
            throw new InvalidOperationException("boom");
        }

        var tasks = new TaskManager();
        tasks.Add(Throws());
        tasks.Add(Record());
        TickUntilDone(tasks);
        Assert.Equal(["0", "1", "2"], log);

        IEnumerable<Yield> Record()
        {
            for (int i = 0; i < 3; i++)
            {
                log.Add(i.ToString());
                yield return Wait.Frame;
            }
        }
    }

    [Fact]
    public void Awaiting_a_thread_pool_task_is_refused()
    {
        Exception? failure = null;
        async DanmakuTask Wrong()
        {
            try
            {
                await Task.Delay(1);
            }
            catch (InvalidOperationException e)
            {
                failure = e;
            }
        }

        var tasks = new TaskManager();
        tasks.Add(Wrong());
        tasks.Tick();
        Assert.NotNull(failure);
    }

    [Fact]
    public void A_task_runs_once()
    {
        DanmakuTask task = SubAsync([], () => 0);
        _ = task.GetEnumerator();
        Assert.Throws<InvalidOperationException>(() => task.GetEnumerator());
    }

    [Fact]
    public void Awaiting_a_task_that_already_runs_on_its_own_waits_for_its_end()
    {
        var log = new List<string>();
        var tasks = new TaskManager();
        DanmakuTask<int> counting = Count(4);
        tasks.Add(counting);

        async DanmakuTask Watcher()
        {
            int result = await counting;
            log.Add($"result {result}");
        }

        tasks.Add(Watcher());
        TickUntilDone(tasks);
        Assert.Equal(["result 40"], log);
    }

    [Fact]
    public void Awaiting_a_signal_gives_the_value_of_its_next_fire()
    {
        var signal = new Signal<int>();
        int? got = null;
        async DanmakuTask Listen()
        {
            got = await signal;
        }

        var tasks = new TaskManager();
        tasks.Add(Listen());
        tasks.Tick();
        tasks.Tick();
        Assert.Null(got);
        signal.Fire(7);
        tasks.Tick();
        Assert.Equal(7, got);
    }

    [Fact]
    public void Awaiting_a_stream_gives_every_fire_and_stopping_the_task_ends_it()
    {
        var signal = new Signal<int>();
        var got = new List<int>();
        async DanmakuTask Listen()
        {
            using var fires = signal.Stream();
            while (true) got.Add(await fires);
        }

        var tasks = new TaskManager();
        TaskHandle loop = tasks.Add(Listen());
        tasks.Tick();
        signal.Fire(1);
        signal.Fire(2);
        tasks.Tick();
        Assert.Equal([1, 2], got);
        loop.Stop();
        Assert.Equal(0, signal.ListenerCount);
    }

    [Fact]
    public void Stopping_a_task_that_awaits_a_signal_ends_its_listener()
    {
        var signal = new Signal<int>();
        async DanmakuTask Listen() => await signal;

        var tasks = new TaskManager();
        TaskHandle waiting = tasks.Add(Listen());
        tasks.Tick();
        Assert.Equal(1, signal.ListenerCount);
        waiting.Stop();
        Assert.Equal(0, signal.ListenerCount);
    }
}
