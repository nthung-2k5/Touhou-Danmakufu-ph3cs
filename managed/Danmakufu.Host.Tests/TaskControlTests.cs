using Danmakufu.Host;

namespace Danmakufu.Host.Tests;

/// <summary>Task handles, <see cref="Result{T}"/>, <c>Wait.All</c> and <c>Wait.Any</c>.</summary>
public class TaskControlTests
{
    private readonly List<string> _log = [];
    private int _frame; // the frame being run, for the log

    private void Run(TaskManager tasks, int frames)
    {
        for (int i = 0; i < frames; i++)
        {
            _frame++;
            tasks.Tick();
        }
    }

    private void Note(string text) => _log.Add($"{_frame} {text}");

    // Works for `frames` frames; notes its start, its normal end, and its cleanup however it ended
    private IEnumerable<Yield> Work(string name, int frames)
    {
        Note($"start {name}");
        try
        {
            for (int i = 0; i < frames; i++) yield return Wait.Frame;
            Note($"end {name}");
        }
        finally
        {
            Note($"cleanup {name}");
        }
    }

    private IEnumerable<Yield> Ticker(string name)
    {
        while (true)
        {
            Note(name);
            yield return Wait.Frame;
        }
    }

    private IEnumerable<Yield> Then(Yield wait, string note)
    {
        yield return wait;
        Note(note);
    }

    private static void Quietly(Action action)
    {
        var stderr = Console.Error;
        Console.SetError(TextWriter.Null); // the manager reports exceptions there
        try
        {
            action();
        }
        finally
        {
            Console.SetError(stderr);
        }
    }

    // ---- handles ----

    [Fact]
    public void A_handle_is_done_once_its_task_has_ended()
    {
        var tasks = new TaskManager();
        TaskHandle handle = tasks.Add(Work("a", 2));
        Assert.False(handle.IsDone);
        Run(tasks, 2);
        Assert.False(handle.IsDone);
        Run(tasks, 1);
        Assert.True(handle.IsDone);
    }

    [Fact]
    public void Stopping_a_task_cleans_it_up_at_once_and_it_never_runs_again()
    {
        var tasks = new TaskManager();
        TaskHandle handle = tasks.Add(Work("a", 10));
        tasks.Add(Work("b", 10));
        Run(tasks, 1);
        _log.Clear();

        handle.Stop();
        Assert.Equal(["1 cleanup a"], _log);
        Assert.True(handle.IsDone);
        Assert.Equal(1, tasks.Count);

        handle.Stop(); // again: nothing
        Run(tasks, 3);
        Assert.Equal(["1 cleanup a"], _log);
    }

    [Fact]
    public void A_task_stopped_before_it_started_never_runs()
    {
        var tasks = new TaskManager();
        tasks.Add(Work("a", 10)).Stop();
        Assert.Equal(0, tasks.Count);
        Run(tasks, 2);
        Assert.Empty(_log);
    }

    [Fact]
    public void Stopping_the_next_task_in_line_does_not_skip_the_ones_after_it()
    {
        var tasks = new TaskManager();
        TaskHandle? victim = null;
        IEnumerable<Yield> Killer()
        {
            yield return Wait.Frame;
            victim!.Stop();
        }
        tasks.Add(Killer());
        victim = tasks.Add(Ticker("victim"));
        tasks.Add(Ticker("last"));

        Run(tasks, 3);
        Assert.Equal(["1 victim", "1 last", "2 last", "3 last"], _log);
        Assert.Equal(1, tasks.Count);
    }

    [Fact]
    public void A_later_task_can_stop_an_earlier_one_and_the_count_is_right_at_once()
    {
        var tasks = new TaskManager();
        TaskHandle first = tasks.Add(Ticker("first"));
        IEnumerable<Yield> Killer()
        {
            first.Stop();
            Assert.Equal(1, tasks.Count); // only this task is left
            yield break;
        }
        tasks.Add(Killer());

        Run(tasks, 2);
        Assert.Equal(["1 first"], _log);
        Assert.Equal(0, tasks.Count);
    }

    [Fact]
    public void A_task_that_stops_itself_runs_on_to_its_next_yield()
    {
        var tasks = new TaskManager();
        TaskHandle? self = null;
        IEnumerable<Yield> Quitter()
        {
            try
            {
                self!.Stop();
                Note($"still here, done: {self.IsDone}");
                yield return Work("never entered", 3); // what it yields no longer matters
                Note("never");
            }
            finally
            {
                Note("cleanup");
            }
        }
        self = tasks.Add(Quitter());

        Run(tasks, 3);
        Assert.Equal(["1 still here, done: False", "1 cleanup"], _log);
        Assert.True(self.IsDone);
    }

    [Fact]
    public void A_condition_that_stops_its_own_task_ends_it()
    {
        var tasks = new TaskManager();
        TaskHandle? self = null;
        int checks = 0;
        bool Condition()
        {
            if (++checks == 2) self!.Stop();
            return false;
        }
        self = tasks.Add(Then(Wait.Until(Condition), "never"));

        Run(tasks, 5);
        Assert.Equal(2, checks);
        Assert.Empty(_log);
        Assert.True(self.IsDone);
    }

    [Fact]
    public void A_task_that_throws_is_done()
    {
        var tasks = new TaskManager();
        IEnumerable<Yield> Bad()
        {
            yield return Wait.Frame;
            throw new InvalidOperationException("boom");
        }
        TaskHandle handle = tasks.Add(Bad());
        Quietly(() => Run(tasks, 2));
        Assert.True(handle.IsDone);
        Assert.Equal(0, tasks.Count);
    }

    [Fact]
    public void Clearing_from_inside_a_task_ends_that_task_at_its_next_yield()
    {
        var tasks = new TaskManager();
        IEnumerable<Yield> Clears()
        {
            try
            {
                tasks.Clear();
                Note("after clear");
                yield return Wait.Frame;
                Note("never");
            }
            finally
            {
                Note("cleanup clears");
            }
        }
        tasks.Add(Clears());
        tasks.Add(Ticker("other"));

        Run(tasks, 3);
        Assert.Equal(["1 after clear", "1 cleanup clears"], _log);
        Assert.Equal(0, tasks.Count);
    }

    private sealed class Spawner(Action<TaskHandle> take, IEnumerable<Yield> child) : DanmakufuScript
    {
        public override IEnumerable<Yield> MainLoop()
        {
            take(AddTask(child));
            yield break;
        }
    }

    [Fact]
    public void AddTask_hands_back_the_handle()
    {
        var tasks = new TaskManager();
        TaskHandle? handle = null;
        var script = new Spawner(h => handle = h, Ticker("child"));
        script.Attach(tasks, "");
        tasks.Add(script.MainLoop());

        Run(tasks, 2);
        handle!.Stop();
        Run(tasks, 2);
        Assert.Equal(["1 child", "2 child"], _log); // the child starts at once, in the main loop's first frame
        Assert.Equal(0, tasks.Count);
    }

    // ---- results ----

    private static IEnumerable<Yield> Answers(Result<int> result)
    {
        yield return Wait.Frames(2);
        result.Set(42);
    }

    [Fact]
    public void A_routine_leaves_its_answer_in_the_result()
    {
        var tasks = new TaskManager();
        IEnumerable<Yield> Caller()
        {
            var answer = new Result<int>();
            yield return Answers(answer);
            Note($"got {answer.Value}");
        }
        tasks.Add(Caller());
        Run(tasks, 3);
        Assert.Equal(["3 got 42"], _log);
    }

    [Fact]
    public void An_unset_result_says_so_instead_of_giving_a_default()
    {
        var result = new Result<int>();
        Assert.False(result.HasValue);
        Assert.Throws<InvalidOperationException>(() => result.Value);
        Assert.Equal(7, result.ValueOr(7));

        result.Set(0);
        Assert.True(result.HasValue);
        Assert.Equal(0, result.Value);
        Assert.Equal(0, result.ValueOr(7));
    }

    // ---- All and Any ----

    [Fact]
    public void All_runs_the_branches_together_and_resumes_in_the_frame_the_last_one_ends()
    {
        var tasks = new TaskManager();
        tasks.Add(Then(Wait.All(Work("short", 1), Work("long", 3)), "all done"));

        Run(tasks, 5);
        Assert.Equal(
            ["1 start short", "1 start long", "2 end short", "2 cleanup short", "4 end long", "4 cleanup long", "4 all done"],
            _log);
    }

    [Fact]
    public void Any_resumes_when_the_first_branch_ends_and_stops_the_others_right_then()
    {
        var tasks = new TaskManager();
        var winner = new Result<int>();
        tasks.Add(Then(Wait.Any(winner, Work("slow", 10), Work("fast", 2), Work("other", 10)), "resumed"));

        Run(tasks, 6);
        // "slow" is listed before the winner, so it ran this frame; "other" comes after it and did not get to
        Assert.Equal(
            [
                "1 start slow", "1 start fast", "1 start other",
                "3 end fast", "3 cleanup fast", "3 cleanup slow", "3 cleanup other", "3 resumed",
            ],
            _log);
        Assert.Equal(1, winner.Value);
    }

    [Fact]
    public void When_two_branches_end_together_the_one_listed_first_wins()
    {
        var tasks = new TaskManager();
        var winner = new Result<int>();
        tasks.Add(Then(Wait.Any(winner, Work("a", 1), Work("b", 1)), "resumed"));

        Run(tasks, 3);
        Assert.Equal(0, winner.Value);
        Assert.Equal(["1 start a", "1 start b", "2 end a", "2 cleanup a", "2 cleanup b", "2 resumed"], _log);
    }

    [Fact]
    public void A_branch_that_ends_at_once_keeps_the_later_ones_from_starting()
    {
        var tasks = new TaskManager();
        tasks.Add(Then(Wait.Any(Wait.Until(() => true), Work("never", 3)), "resumed"));

        Run(tasks, 2);
        Assert.Equal(["1 resumed"], _log);
    }

    [Fact]
    public void Waits_can_be_branches_and_take_as_long_as_when_yielded_alone()
    {
        var tasks = new TaskManager();
        bool go = false;
        tasks.Add(Then(Wait.Frames(3), "alone"));
        tasks.Add(Then(Wait.Any(Wait.Frames(3), Wait.Until(() => false)), "frames won"));
        tasks.Add(Then(Wait.Any(Wait.Frames(100), Wait.Until(() => go)), "condition won"));
        tasks.Add(Then(Wait.All(Wait.Frame, Wait.Frames(0)), "one frame"));

        Run(tasks, 5);
        go = true;
        Run(tasks, 1);
        Assert.Equal(["2 one frame", "4 alone", "4 frames won", "6 condition won"], _log);
    }

    [Fact]
    public void All_of_nothing_does_not_wait_and_Any_of_nothing_is_refused()
    {
        var tasks = new TaskManager();
        tasks.Add(Then(Wait.All(), "at once"));
        Run(tasks, 1);
        Assert.Equal(["1 at once"], _log);

        Assert.Throws<ArgumentException>(() => Wait.Any());
        Assert.Throws<ArgumentException>(() => Wait.Any(new Result<int>()));
    }

    [Fact]
    public void Stopping_the_task_stops_every_branch_nested_ones_included()
    {
        var tasks = new TaskManager();
        TaskHandle handle = tasks.Add(Then(Wait.All(Work("a", 10), Then(Wait.Any(Work("b", 10), Work("c", 10)), "never")), "never"));
        Run(tasks, 2);
        _log.Clear();

        handle.Stop();
        Assert.Equal(["2 cleanup a", "2 cleanup b", "2 cleanup c"], _log);
    }

    [Fact]
    public void A_branch_that_throws_ends_the_task_and_stops_the_other_branches()
    {
        var tasks = new TaskManager();
        IEnumerable<Yield> Bad()
        {
            yield return Wait.Frame;
            throw new InvalidOperationException("boom");
        }
        TaskHandle handle = tasks.Add(Then(Wait.All(Work("a", 10), Bad()), "never"));

        Quietly(() => Run(tasks, 4));
        Assert.Equal(["1 start a", "2 cleanup a"], _log);
        Assert.True(handle.IsDone);
    }

    [Fact]
    public void A_branch_that_stops_its_own_task_ends_it_after_that_frame()
    {
        var tasks = new TaskManager();
        TaskHandle? self = null;
        IEnumerable<Yield> Quits()
        {
            yield return Wait.Frame;
            self!.Stop();
        }
        self = tasks.Add(Then(Wait.All(Quits(), Work("a", 10)), "never"));

        Run(tasks, 4);
        Assert.Equal(["1 start a", "2 cleanup a"], _log);
        Assert.True(self.IsDone);
    }

    [Fact]
    public void A_wait_made_once_can_be_yielded_again()
    {
        var tasks = new TaskManager();
        int count = 0;
        IEnumerable<Yield> Twice()
        {
            Yield once = Wait.All(Wait.Frames(2));
            yield return once;
            Note("first");
            yield return once;
            Note("second");
            count++;
        }
        tasks.Add(Twice());
        Run(tasks, 6);
        Assert.Equal(1, count);
        Assert.Equal(["3 first", "5 second"], _log);
    }
}
