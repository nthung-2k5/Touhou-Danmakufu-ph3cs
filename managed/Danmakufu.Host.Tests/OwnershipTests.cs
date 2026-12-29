using System.Reflection;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;
using Danmakufu.Host;

namespace Danmakufu.Host.Tests;

/// <summary>
/// Tasks that belong to an object, and signals. Whether an object is deleted is the engine's to say, so these tests put stand-ins for
/// Stg_Object_IsDeleted and Dnh_Object_IsDeleted in place: a stage object is deleted once its handle is in <see cref="Deleted"/>, a
/// drawn one once its handle is in <see cref="DrawnDeleted"/> (the two are numbered apart, so the same number may be both).
/// </summary>
public unsafe class OwnershipTests
{
    private static readonly HashSet<int> Deleted = [];
    private static readonly HashSet<int> DrawnDeleted = [];
    private static int s_nextHandle = 1000;

    [UnmanagedCallersOnly(CallConvs = [typeof(CallConvCdecl)])]
    private static int IsDeleted(int handle)
    {
        lock (Deleted) return Deleted.Contains(handle) ? 1 : 0;
    }

    [UnmanagedCallersOnly(CallConvs = [typeof(CallConvCdecl)])]
    private static int IsDrawnDeleted(int handle)
    {
        lock (Deleted) return DrawnDeleted.Contains(handle) ? 1 : 0;
    }

    static OwnershipTests()
    {
        Type native = typeof(StgObject).Assembly.GetType("Danmakufu.Host.Native")!;
        delegate* unmanaged[Cdecl]<int, int> stage = &IsDeleted, drawn = &IsDrawnDeleted;
        native.GetField("Fn_Stg_Object_IsDeleted", BindingFlags.NonPublic | BindingFlags.Static)!.SetValue(null, (nint)stage);
        native.GetField("Fn_Dnh_Object_IsDeleted", BindingFlags.NonPublic | BindingFlags.Static)!.SetValue(null, (nint)drawn);
    }

    // A sprite or text, as far as owning goes: only its handle is used
    private sealed class Drawn() : DanmakufuObject(Interlocked.Increment(ref s_nextHandle))
    {
        public void MarkDeleted()
        {
            lock (OwnershipTests.Deleted) DrawnDeleted.Add(Handle);
        }
    }

    // An owner of a script's own
    private sealed class Phase : ITaskOwner
    {
        public bool IsDeleted { get; set; }
    }

    private sealed class Thing() : StgObject(Interlocked.Increment(ref s_nextHandle))
    {
        public void MarkDeleted()
        {
            lock (OwnershipTests.Deleted) OwnershipTests.Deleted.Add(Handle);
        }
    }

    private static IEnumerable<Yield> Forever(List<string> log, string name)
    {
        for (int i = 0; ; i++)
        {
            log.Add($"{name}{i}");
            yield return Wait.Frame;
        }
    }

    [Fact]
    public void A_task_that_belongs_to_an_object_ends_at_its_next_wait_once_the_object_is_deleted()
    {
        var log = new List<string>();
        var tasks = new TaskManager();
        var boss = new Thing();
        TaskHandle handle = tasks.Add(Forever(log, "a"), owner: boss);

        tasks.Tick();
        tasks.Tick();
        boss.MarkDeleted();
        tasks.Tick();
        tasks.Tick();

        Assert.Equal(["a0", "a1"], log);
        Assert.True(handle.IsDone);
        Assert.Equal(0, tasks.Count);
    }

    [Fact]
    public void A_task_added_by_an_owned_task_belongs_to_the_same_object()
    {
        var log = new List<string>();
        var tasks = new TaskManager();
        var boss = new Thing();

        IEnumerable<Yield> Parent()
        {
            tasks.Add(Forever(log, "child"));
            while (true) yield return Wait.Frame;
        }

        tasks.Add(Parent(), owner: boss);
        tasks.Add(Forever(log, "free"));
        tasks.Tick(); // the parent adds the child, which runs at once
        tasks.Tick(); // the child runs again, after the free task (added before it)
        boss.MarkDeleted();
        tasks.Tick();

        Assert.Equal(["child0", "free0", "free1", "child1", "free2"], log);
        Assert.Equal(1, tasks.Count); // only the free task is left
    }

    [Fact]
    public void OwnTask_hands_the_running_task_to_an_object_and_carries_on_in_the_same_frame()
    {
        var log = new List<string>();
        var tasks = new TaskManager();
        var ball = new Thing();

        IEnumerable<Yield> Body()
        {
            log.Add("before");
            yield return ball.OwnTask();
            for (int i = 0; ; i++)
            {
                log.Add($"tick{i}");
                yield return Wait.Frame;
            }
        }

        tasks.Add(Body());
        tasks.Tick();
        Assert.Equal(["before", "tick0"], log);
        tasks.Tick();
        ball.MarkDeleted();
        tasks.Tick();
        tasks.Tick();
        Assert.Equal(["before", "tick0", "tick1"], log);
        Assert.Equal(0, tasks.Count);
    }

    [Fact]
    public void OwnTask_of_an_object_already_gone_ends_the_task_there()
    {
        var log = new List<string>();
        var tasks = new TaskManager();
        var ball = new Thing();
        ball.MarkDeleted();

        IEnumerable<Yield> Body()
        {
            yield return ball.OwnTask();
            log.Add("never");
        }

        tasks.Add(Body());
        tasks.Tick();
        tasks.Tick();
        tasks.Tick();
        Assert.Empty(log);
        Assert.Equal(0, tasks.Count);
    }

    [Fact]
    public void OwnTask_outside_a_task_is_an_error() =>
        Assert.Throws<InvalidOperationException>(() => new Thing().OwnTask());

    [Fact]
    public void A_signal_calls_its_listeners_in_order_until_they_disconnect()
    {
        var signal = new Signal<int>();
        var log = new List<string>();
        var first = signal.Connect(v => log.Add($"a{v}"));
        using var second = signal.Connect(v => log.Add($"b{v}"));

        signal.Fire(1);
        first.Disconnect();
        signal.Fire(2);

        Assert.Equal(["a1", "b1", "b2"], log);
        Assert.Equal(1, signal.ListenerCount);
    }

    [Fact]
    public void A_listener_that_belongs_to_a_deleted_object_is_dropped()
    {
        var signal = new Signal();
        var boss = new Thing();
        int calls = 0;
        signal.Connect(() => calls++, owner: boss);

        signal.Fire();
        boss.MarkDeleted();
        signal.Fire();

        Assert.Equal(1, calls);
        Assert.Equal(0, signal.ListenerCount);
    }

    [Fact]
    public void A_listener_that_throws_does_not_stop_the_others()
    {
        var signal = new Signal<int>();
        int seen = 0;
        signal.Connect(_ => throw new InvalidOperationException("listener failed"));
        signal.Connect(v => seen = v);

        signal.Fire(7);

        Assert.Equal(7, seen);
    }

    [Fact]
    public void A_listener_connected_during_a_fire_waits_for_the_next_one()
    {
        var signal = new Signal();
        int late = 0;
        signal.Connect(() => signal.Connect(() => late++));

        signal.Fire();
        Assert.Equal(0, late);
        signal.Fire();
        Assert.Equal(1, late);
    }

    [Fact]
    public void A_task_can_wait_for_the_next_fire_and_take_its_value()
    {
        var signal = new Signal<string>();
        var tasks = new TaskManager();
        var log = new List<string>();

        IEnumerable<Yield> Waiter()
        {
            var by = new Result<string>();
            yield return signal.Next(by);
            log.Add($"got {by.Value}");
        }

        tasks.Add(Waiter());
        tasks.Tick();
        tasks.Tick();
        Assert.Empty(log);

        signal.Fire("hit");
        tasks.Tick();
        Assert.Equal(["got hit"], log);
        Assert.Equal(0, signal.ListenerCount);
    }

    [Fact]
    public void A_wait_for_a_signal_that_is_given_up_stops_listening()
    {
        var signal = new Signal();
        var tasks = new TaskManager();
        int passes = 0;

        IEnumerable<Yield> Loop()
        {
            while (true)
            {
                yield return Wait.Any(signal.Next(), Wait.Frames(2)); // loses while running
                yield return Wait.Any(Wait.Frames(0), signal.Next()); // never starts
                passes++;
            }
        }

        TaskHandle loop = tasks.Add(Loop());
        for (int i = 0; i < 20; i++) tasks.Tick();
        Assert.True(passes > 5);
        Assert.Equal(1, signal.ListenerCount);
        loop.Stop();
        Assert.Equal(0, signal.ListenerCount);

        IEnumerable<Yield> StopsItself()
        {
            TaskHandle.Current!.Stop();
            yield return signal.Next();
        }

        tasks.Add(StopsItself());
        tasks.Tick();
        Assert.Equal(0, signal.ListenerCount);
    }

    [Fact]
    public void One_wait_for_a_signal_can_be_raced_again_and_again()
    {
        var signal = new Signal<int>();
        var tasks = new TaskManager();
        var by = new Result<int>();
        var winner = new Result<int>();

        IEnumerable<Yield> Loop()
        {
            Yield hit = signal.Next(by);
            do yield return Wait.Any(winner, hit, Wait.Frames(2));
            while (winner.Value != 0);
        }

        TaskHandle loop = tasks.Add(Loop());
        for (int i = 0; i < 7; i++) tasks.Tick();
        signal.Fire(5);
        tasks.Tick();
        Assert.True(loop.IsDone);
        Assert.Equal(5, by.Value);
        Assert.Equal(0, signal.ListenerCount);
    }

    [Fact]
    public void A_stream_gives_every_fire_of_a_frame_in_order()
    {
        var signal = new Signal<int>();
        var tasks = new TaskManager();
        var log = new List<string>();
        int frame = 0;

        IEnumerable<Yield> Iterator()
        {
            using var fires = signal.Stream();
            var value = new Result<int>();
            while (true)
            {
                yield return fires.Next(value);
                log.Add($"i{value.Value}@{frame}");
            }
        }

        TaskHandle loop = tasks.Add(Iterator());
        tasks.Tick();
        for (frame = 1; frame <= 2; frame++)
        {
            signal.Fire(frame * 10);
            signal.Fire(frame * 10 + 1);
            tasks.Tick();
        }

        Assert.Equal(["i10@1", "i11@1", "i20@2", "i21@2"], log);
        loop.Stop();
        Assert.Equal(0, signal.ListenerCount);
    }

    [Fact]
    public void A_drawn_object_owns_tasks_and_the_tasks_they_add()
    {
        var log = new List<string>();
        var tasks = new TaskManager();
        var title = new Drawn();

        IEnumerable<Yield> Parent()
        {
            tasks.Add(Forever(log, "child"));
            while (true) yield return Wait.Frame;
        }

        TaskHandle pulse = tasks.Add(Forever(log, "pulse"), owner: title);
        tasks.Add(Parent(), owner: title);
        tasks.Tick();
        tasks.Tick();
        title.MarkDeleted();
        tasks.Tick();

        Assert.Equal(["pulse0", "child0", "pulse1", "child1"], log);
        Assert.True(pulse.IsDone);
        Assert.Equal(0, tasks.Count);
    }

    [Fact]
    public void A_stage_object_and_a_drawn_object_with_the_same_number_are_owners_apart()
    {
        var log = new List<string>();
        var tasks = new TaskManager();
        var drawn = new Drawn();
        var stage = new Thing();
        lock (Deleted) DrawnDeleted.Add(stage.GetHashCode()); // the drawn object numbered like the shot is gone, not the shot

        tasks.Add(Forever(log, "shot"), owner: stage);
        tasks.Add(Forever(log, "sprite"), owner: drawn);
        tasks.Tick();
        drawn.MarkDeleted();
        tasks.Tick();

        Assert.Equal(["shot0", "sprite0", "shot1"], log);
    }

    [Fact]
    public void OwnTask_of_a_drawn_object_ends_the_task_with_it()
    {
        var log = new List<string>();
        var tasks = new TaskManager();
        var title = new Drawn();

        IEnumerable<Yield> Fade()
        {
            yield return title.OwnTask();
            for (int i = 0; ; i++)
            {
                log.Add($"fade{i}");
                yield return Wait.Frame;
            }
        }

        tasks.Add(Fade());
        tasks.Tick();
        Assert.False(title.IsDeleted);
        title.MarkDeleted();
        Assert.True(title.IsDeleted);
        tasks.Tick();

        Assert.Equal(["fade0"], log);
        Assert.Equal(0, tasks.Count);
    }

    [Fact]
    public void A_task_waits_for_a_drawn_object_to_be_deleted()
    {
        var log = new List<string>();
        var tasks = new TaskManager();
        var title = new Drawn();

        IEnumerable<Yield> Watcher()
        {
            yield return title.Deleted;
            log.Add("gone");
        }

        tasks.Add(Watcher());
        tasks.Tick();
        tasks.Tick();
        Assert.Empty(log);
        title.MarkDeleted();
        tasks.Tick();
        Assert.Equal(["gone"], log);
    }

    [Fact]
    public void Tasks_and_listeners_can_belong_to_an_owner_of_the_scripts_own()
    {
        var log = new List<string>();
        var tasks = new TaskManager();
        var phase = new Phase();
        var signal = new Signal();
        var sprite = new Drawn();
        signal.Connect(() => log.Add("phase listener"), owner: phase);
        signal.Connect(() => log.Add("sprite listener"), owner: sprite);

        tasks.Add(Forever(log, "a"), owner: phase);
        tasks.Tick();
        signal.Fire();
        phase.IsDeleted = true;
        sprite.MarkDeleted();
        tasks.Tick();
        signal.Fire();
        phase.IsDeleted = false; // what was dropped stays dropped
        tasks.Tick();
        signal.Fire();

        Assert.Equal(["a0", "phase listener", "sprite listener"], log);
        Assert.Equal(0, signal.ListenerCount);
        Assert.Equal(0, tasks.Count);
    }
}
