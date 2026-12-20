using Danmakufu.Host;

namespace Danmakufu.Host.Tests;

public class TaskManagerTests
{
    private static IEnumerable<Yield> Record(List<string> log, string name, int steps)
    {
        for (int i = 0; i < steps; i++)
        {
            log.Add($"{name}{i}");
            yield return Wait.Frame;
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
    public void A_task_added_by_a_task_runs_at_once_up_to_its_first_wait_then_takes_its_turn_from_the_next_tick()
    {
        var log = new List<string>();
        var tasks = new TaskManager();

        IEnumerable<Yield> Spawner()
        {
            log.Add("spawner");
            tasks.Add(Record(log, "child", 3));
            log.Add("spawner after the call"); // the child has run up to its first wait by now, as a task call of the original
            yield return Wait.Frame;
            log.Add("spawner again");
            yield return Wait.Frame;
        }

        tasks.Add(Spawner());
        tasks.Add(Record(log, "older", 3));
        tasks.Tick();
        // the child is not stepped a second time in the frame it started in
        Assert.Equal(["spawner", "child0", "spawner after the call", "older0"], log);

        log.Clear();
        tasks.Tick();
        Assert.Equal(["spawner again", "older1", "child1"], log); // from now on after the tasks that were there before it
    }

    [Fact]
    public void A_task_added_from_outside_any_task_first_runs_at_the_next_tick()
    {
        var log = new List<string>();
        var tasks = new TaskManager();
        tasks.Add(Record(log, "queued", 2));
        Assert.Empty(log);
        tasks.Tick();
        Assert.Equal(["queued0"], log);
    }

    [Fact]
    public void A_task_added_to_another_scheduler_by_a_task_starts_at_once_and_runs_on_with_that_scheduler()
    {
        // an event listener: run by a task of the framework, it adds a task to its own script
        var log = new List<string>();
        var framework = new TaskManager();
        var script = new TaskManager();

        IEnumerable<Yield> Dispatch()
        {
            log.Add("event");
            script.Add(Record(log, "listener task", 3));
            log.Add("after the listener");
            yield return Wait.Frame;
        }

        framework.Add(Dispatch());
        framework.Tick();
        Assert.Equal(["event", "listener task0", "after the listener"], log);

        framework.Tick(); // nothing of the script's runs with the framework
        Assert.Equal(3, log.Count);
        script.Tick();
        Assert.Equal(["event", "listener task0", "after the listener", "listener task1"], log);
    }

    [Fact]
    public void What_the_engine_adds_inside_a_task_waits_for_the_next_tick()
    {
        // a started script's or scene's pump, a main loop: AddNextFrame, even from inside a task
        var log = new List<string>();
        var tasks = new TaskManager();

        IEnumerable<Yield> Starter()
        {
            tasks.AddNextFrame(Record(log, "pump", 2));
            log.Add("started");
            yield return Wait.Frame;
        }

        tasks.Add(Starter());
        tasks.Tick();
        Assert.Equal(["started"], log);
        tasks.Tick();
        Assert.Equal(["started", "pump0"], log);
    }

    [Fact]
    public void A_task_that_fails_at_once_does_not_take_the_one_that_added_it_down()
    {
        var log = new List<string>();
        var tasks = new TaskManager();

        IEnumerable<Yield> Fails()
        {
            log.Add("fails");
            throw new InvalidOperationException("on purpose");
#pragma warning disable CS0162 // (an iterator needs a yield)
            yield break;
#pragma warning restore CS0162
        }

        IEnumerable<Yield> Spawner()
        {
            TaskHandle failed = tasks.Add(Fails());
            log.Add($"spawner goes on, the other done: {failed.IsDone}");
            yield return Wait.Frame;
        }

        tasks.Add(Spawner());
        tasks.Tick();
        Assert.Equal(["fails", "spawner goes on, the other done: True"], log);
    }

    [Fact]
    public void A_task_that_ends_before_its_first_wait_is_done_when_the_call_returns()
    {
        var tasks = new TaskManager();
        bool ran = false, doneAtOnce = false;

        IEnumerable<Yield> Quick()
        {
            ran = true;
            yield break;
        }

        IEnumerable<Yield> Spawner()
        {
            doneAtOnce = tasks.Add(Quick()).IsDone;
            yield return Wait.Frame;
        }

        tasks.Add(Spawner());
        tasks.Tick();
        Assert.True(ran);
        Assert.True(doneAtOnce);
        tasks.Tick();
        Assert.Equal(0, tasks.Count);
    }

    [Fact]
    public void Yielding_a_sub_routine_runs_it_inside_the_same_task_and_then_resumes()
    {
        var log = new List<string>();
        var tasks = new TaskManager();

        IEnumerable<Yield> Main()
        {
            log.Add("before");
            yield return Record(log, "sub", 2); // an IEnumerable<Yield> converts to the union by itself
            log.Add("after");
            yield return Wait.Frame;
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

        IEnumerable<Yield> Empty() { yield break; }

        IEnumerable<Yield> Main()
        {
            yield return Empty();
            log.Add("ran");
            yield return Wait.Frame;
        }

        tasks.Add(Main());
        tasks.Tick();
        Assert.Equal(["ran"], log);
    }

    [Theory]
    [InlineData(1)]
    [InlineData(2)]
    [InlineData(5)]
    public void Frames_resumes_exactly_that_many_ticks_later(int count)
    {
        // Same as the old "loop (count) { yield; }": code after the wait runs `count` ticks after the one that asked
        int tick = 0;
        int resumedAt = -1;
        var tasks = new TaskManager();

        IEnumerable<Yield> Main()
        {
            yield return Wait.Frames(count);
            resumedAt = tick;
            yield return Wait.Frame;
        }

        tasks.Add(Main());
        for (tick = 1; tick <= count + 2 && resumedAt < 0; tick++) tasks.Tick();

        Assert.Equal(count + 1, resumedAt); // tick 1 is the one that yields; it resumes `count` ticks after
    }

    [Theory]
    [InlineData(0)]
    [InlineData(-3)]
    public void Frames_of_zero_or_less_does_not_wait(int count)
    {
        var log = new List<string>();
        var tasks = new TaskManager();

        IEnumerable<Yield> Main()
        {
            yield return Wait.Frames(count);
            log.Add("ran");
            yield return Wait.Frame;
        }

        tasks.Add(Main());
        tasks.Tick();
        Assert.Equal(["ran"], log);
    }

    [Fact]
    public void Until_checks_at_once_then_once_per_tick()
    {
        var log = new List<string>();
        var tasks = new TaskManager();
        bool open = false;
        int checks = 0;

        IEnumerable<Yield> Main()
        {
            yield return Wait.Until(() => { checks++; return open; });
            log.Add("through");
            yield return Wait.Frame;
        }

        tasks.Add(Main());
        tasks.Tick();
        Assert.Equal(1, checks); // asked straight away
        Assert.Empty(log);

        tasks.Tick();
        Assert.Equal(2, checks);
        Assert.Empty(log);

        open = true;
        tasks.Tick(); // true now: the task carries on within this same tick
        Assert.Equal(3, checks);
        Assert.Equal(["through"], log);
    }

    [Fact]
    public void Until_a_condition_that_already_holds_does_not_wait()
    {
        var log = new List<string>();
        var tasks = new TaskManager();

        IEnumerable<Yield> Main()
        {
            yield return Wait.Until(() => true);
            log.Add("ran");
            yield return Wait.Frame;
        }

        tasks.Add(Main());
        tasks.Tick();
        Assert.Equal(["ran"], log);
    }

    [Fact]
    public void A_wait_inside_a_sub_routine_holds_the_whole_task()
    {
        var log = new List<string>();
        var tasks = new TaskManager();

        IEnumerable<Yield> Sub()
        {
            log.Add("sub");
            yield return Wait.Frames(3);
            log.Add("sub-done");
        }

        IEnumerable<Yield> Main()
        {
            yield return Sub();
            log.Add("main");
            yield return Wait.Frame;
        }

        tasks.Add(Main());
        tasks.Tick(); // tick 1: sub starts, waits
        tasks.Tick(); // 2
        tasks.Tick(); // 3
        Assert.Equal(["sub"], log);
        tasks.Tick(); // 4: three ticks after the one that asked
        Assert.Equal(["sub", "sub-done", "main"], log);
    }

    [Fact]
    public void A_throwing_task_ends_without_stopping_the_others()
    {
        var log = new List<string>();
        var tasks = new TaskManager();

        IEnumerable<Yield> Bad()
        {
            yield return Wait.Frame;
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

        IEnumerable<Yield> Stopper()
        {
            log.Add("stop");
            tasks.StopAllAtEndOfTick();
            yield return Wait.Frame;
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
    private sealed class Endless : IEnumerable<Yield>, IEnumerator<Yield>
    {
        public bool Disposed { get; private set; }
        public Yield Current => Wait.Frame;
        object System.Collections.IEnumerator.Current => Current;
        public bool MoveNext() => true;
        public void Reset() { }
        public void Dispose() => Disposed = true;
        public IEnumerator<Yield> GetEnumerator() => this;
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

    // The script base class is a thin wrapper over the manager: Initialize's tasks start at once and run before MainLoop's.
    [Script(ScriptType.Single, Stage = false)] // not a stage: that would need the engine
    private sealed class Probe(List<string> log) : DanmakufuScript
    {
        public override void Initialize()
        {
            log.Add("init");
            AddTask(Record(log, "init-task", 1));
        }

        public override IEnumerable<Yield> MainLoop()
        {
            log.Add("main");
            yield return Wait.Frame;
        }
    }

    [Fact]
    public void A_script_starts_with_Initialize_then_runs_until_its_last_task_is_done()
    {
        var log = new List<string>();
        var script = new Probe(log);

        Assert.Equal(1, script.EngineStart("script/x/", "", ""));
        Assert.Equal(["init", "init-task0"], log); // a task Initialize adds starts at once, as one @Initialize started did

        Assert.Equal(1, script.EngineTick());
        Assert.Equal(["init", "init-task0", "main"], log); // MainLoop first runs on the first tick, after Initialize's tasks

        Assert.Equal(0, script.EngineTick()); // MainLoop had one step: it finishes on the second tick, and the script is over
    }

    // A stand-in for a sprite: what `using var sprite = new Sprite2D();` does in a task is run Dispose when the task goes away
    private sealed class Owned(List<string> log, string name) : IDisposable
    {
        public void Dispose() => log.Add($"dispose {name}");
    }

    private static IEnumerable<Yield> Owner(List<string> log, string name, int steps)
    {
        using var owned = new Owned(log, name);
        for (int i = 0; i < steps; i++) yield return Wait.Frame;
        log.Add($"{name} done");
    }

    private static IEnumerable<Yield> OwnerOfNested(List<string> log)
    {
        using var outer = new Owned(log, "outer");
        yield return Owner(log, "inner", 100); // a called routine, with its own object
    }

    [Fact]
    public void A_using_in_a_task_is_disposed_when_the_task_ends()
    {
        var log = new List<string>();
        var tasks = new TaskManager();
        tasks.Add(Owner(log, "a", 1));
        tasks.Tick();
        Assert.Empty(log);
        tasks.Tick();
        Assert.Equal(["a done", "dispose a"], log);
    }

    [Fact]
    public void A_using_in_a_task_is_disposed_when_the_script_closes()
    {
        var log = new List<string>();
        var tasks = new TaskManager();
        tasks.Add(Owner(log, "a", 100));
        tasks.Tick();
        tasks.StopAllAtEndOfTick(); // CloseScript
        tasks.Tick();
        Assert.Equal(["dispose a"], log);
        Assert.Equal(0, tasks.Count);
    }

    [Fact]
    public void Objects_of_a_routine_it_called_are_disposed_innermost_first()
    {
        var log = new List<string>();
        var tasks = new TaskManager();
        tasks.Add(OwnerOfNested(log));
        tasks.Tick();
        tasks.Clear(); // the owning script unloads
        Assert.Equal(["dispose inner", "dispose outer"], log);
    }

    [Fact]
    public void Tasks_that_never_started_are_cleared_too()
    {
        var log = new List<string>();
        var tasks = new TaskManager();
        tasks.Add(Owner(log, "a", 100)); // queued, not ticked: its body never ran, so there is nothing to dispose
        tasks.Clear();
        Assert.Empty(log);
        Assert.Equal(0, tasks.Count);
    }

    private static IEnumerable<Yield> CleansUpBadly(TaskManager tasks, List<string> log)
    {
        try
        {
            yield return Wait.Frame;
        }
        finally
        {
            log.Add("bad cleanup");
            tasks.Add(Owner(log, "added by the cleanup", 100));
            throw new InvalidOperationException("boom");
        }
    }

    [Fact]
    public void A_bad_cleanup_does_not_stop_the_other_tasks_being_cleared()
    {
        var log = new List<string>();
        var tasks = new TaskManager();
        tasks.Add(CleansUpBadly(tasks, log));
        tasks.Add(Owner(log, "a", 100));
        tasks.Tick();

        var stderr = Console.Error;
        Console.SetError(TextWriter.Null);
        try
        {
            tasks.Clear();
        }
        finally
        {
            Console.SetError(stderr);
        }

        Assert.Equal(["bad cleanup", "dispose a"], log);
        Assert.Equal(0, tasks.Count);
    }

    private sealed class Parent(List<string> log) : DanmakufuScript
    {
        public override IEnumerable<Yield> MainLoop()
        {
            StartScript(new Child(log));
            yield return Wait.Frames(100);
        }
    }

    private sealed class Child(List<string> log) : DanmakufuScript
    {
        public override IEnumerable<Yield> MainLoop() => Owner(log, "child", 100);
    }

    [Fact]
    public void Stopping_a_script_also_stops_the_tasks_of_the_scripts_it_started()
    {
        var log = new List<string>();
        var tasks = new TaskManager();
        var parent = new Parent(log);
        parent.Attach(tasks, "");
        tasks.Add(parent.MainLoop());
        tasks.Tick(); // MainLoop starts the child
        tasks.Tick(); // the child's own task begins
        Assert.Empty(log);

        tasks.Clear();
        Assert.Equal(["dispose child"], log);
    }

    private static IEnumerable<Yield> OwnerThatThrows(List<string> log)
    {
        using var owned = new Owned(log, "a");
        yield return Wait.Frame;
        throw new InvalidOperationException("boom");
    }

    [Fact]
    public void A_using_in_a_task_is_disposed_when_the_task_throws()
    {
        var log = new List<string>();
        var tasks = new TaskManager();
        tasks.Add(OwnerThatThrows(log));
        var stderr = Console.Error;
        Console.SetError(TextWriter.Null); // the manager reports the exception there
        try
        {
            tasks.Tick();
            tasks.Tick();
        }
        finally
        {
            Console.SetError(stderr);
        }
        Assert.Equal(["dispose a"], log);
    }
}
