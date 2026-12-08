using System.Reflection;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;
using Danmakufu.Host;

namespace Danmakufu.Host.Tests;

/// <summary>
/// Tasks that belong to an object, and signals. Whether an object is deleted is the engine's to say, so these tests put a stand-in for
/// Stg_Object_IsDeleted in place: an object is deleted once its handle is in <see cref="Deleted"/>.
/// </summary>
public unsafe class OwnershipTests
{
    private static readonly HashSet<int> Deleted = [];
    private static int s_nextHandle = 1000;

    [UnmanagedCallersOnly(CallConvs = [typeof(CallConvCdecl)])]
    private static int IsDeleted(int handle)
    {
        lock (Deleted) return Deleted.Contains(handle) ? 1 : 0;
    }

    static OwnershipTests()
    {
        FieldInfo field = typeof(StgObject).Assembly.GetType("Danmakufu.Host.Native")!
            .GetField("Fn_Stg_Object_IsDeleted", BindingFlags.NonPublic | BindingFlags.Static)!;
        delegate* unmanaged[Cdecl]<int, int> fake = &IsDeleted;
        field.SetValue(null, (nint)fake);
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
        tasks.Tick(); // the parent adds the child
        tasks.Tick(); // the child runs once
        boss.MarkDeleted();
        tasks.Tick();

        Assert.Equal(["free0", "free1", "child0", "free2"], log);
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
}
