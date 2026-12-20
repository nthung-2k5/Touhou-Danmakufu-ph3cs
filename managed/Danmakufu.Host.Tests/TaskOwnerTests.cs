using Danmakufu.Host;

namespace Danmakufu.Host.Tests;

/// <summary>
/// A task as the owner of other tasks (<see cref="TaskHandle.Current"/>): what belongs to it ends once it has ended, however it ended.
/// Frame 1 is the first Tick. tests/native/StdlibTaskOwnerTest.cpp checks the same for Luau's task.current().
/// </summary>
public class TaskOwnerTests
{
    private sealed class Thing : ITaskOwner
    {
        public bool IsDeleted { get; set; }
    }

    private static IEnumerable<Yield> Count(List<string> log, string name)
    {
        for (int i = 1; ; i++)
        {
            log.Add($"{name} {i}");
            yield return Wait.Frame;
        }
    }

    private static void Tick(TaskManager tasks, int frames)
    {
        for (int i = 0; i < frames; i++) tasks.Tick();
    }

    [Fact]
    public void A_task_that_belongs_to_the_running_task_ends_once_that_one_has_run_to_its_end()
    {
        var log = new List<string>();
        var tasks = new TaskManager();
        TaskHandle? child = null;

        IEnumerable<Yield> Parent()
        {
            child = tasks.Add(Count(log, "child"), owner: TaskHandle.Current);
            yield return Wait.Frames(3);
            log.Add("parent done");
        }

        tasks.Add(Parent());
        Tick(tasks, 8);
        // the child runs at once, on frame 1, then on 2 and 3; the parent ends on frame 4, before the child comes up that frame
        Assert.Equal(["child 1", "child 2", "child 3", "parent done"], log);
        Assert.True(child!.IsDone);
    }

    [Fact]
    public void It_also_ends_when_the_running_task_is_stopped_or_its_own_owner_is_deleted()
    {
        var log = new List<string>();
        var tasks = new TaskManager();
        var boss = new Thing();

        IEnumerable<Yield> Parent(string name)
        {
            tasks.Add(Count(log, name), owner: TaskHandle.Current);
            while (true) yield return Wait.Frame;
        }

        TaskHandle stopped = tasks.Add(Parent("a"));
        tasks.Add(Parent("b"), owner: boss);
        Tick(tasks, 3); // the children ran on frames 1 (at once) to 3
        stopped.Stop();
        boss.IsDeleted = true;
        Tick(tasks, 3);
        Assert.Equal(["a 1", "b 1", "a 2", "b 2", "a 3", "b 3"], log);
        Assert.Equal(0, tasks.Count);
    }

    [Fact]
    public void What_a_task_that_belongs_to_it_adds_belongs_to_it_too()
    {
        var log = new List<string>();
        var tasks = new TaskManager();

        IEnumerable<Yield> Child()
        {
            tasks.Add(Count(log, "grandchild")); // no owner given: the child's, the parent
            yield break;                         // the child ends at once; the grandchild goes on until the parent ends
        }

        IEnumerable<Yield> Parent()
        {
            tasks.Add(Child(), owner: TaskHandle.Current);
            yield return Wait.Frames(4);
        }

        tasks.Add(Parent());
        Tick(tasks, 8);
        Assert.Equal(["grandchild 1", "grandchild 2", "grandchild 3", "grandchild 4"], log); // frames 1 to 4; the parent ends on frame 5
    }

    [Fact]
    public void None_is_nothing_even_inside_a_task_that_belongs_to_something_and_so_is_what_it_adds()
    {
        var log = new List<string>();
        var tasks = new TaskManager();
        var boss = new Thing();
        TaskHandle? inherited = null, free = null;

        IEnumerable<Yield> Popup()
        {
            tasks.Add(Count(log, "grandchild")); // no owner given: the popup's, which is nothing
            foreach (Yield wait in Count(log, "free")) yield return wait;
        }

        IEnumerable<Yield> Attack()
        {
            inherited = tasks.Add(Count(log, "inherited"));          // the boss's, like the attack
            free = tasks.Add(Popup(), owner: TaskOwner.None);        // nothing's
            while (true) yield return Wait.Frame;
        }

        tasks.Add(Attack(), owner: boss);
        Tick(tasks, 3);
        boss.IsDeleted = true;
        Tick(tasks, 2);
        // the attack and its tasks all start on frame 1 (the grandchild inside the popup's first step, before "free 1"); from frame 2
        // they run in the order they were started; the boss goes after frame 3
        Assert.Equal(
            ["inherited 1", "grandchild 1", "free 1", "inherited 2", "free 2", "grandchild 2", "inherited 3", "free 3", "grandchild 3",
             "free 4", "grandchild 4", "free 5", "grandchild 5"],
            log);
        Assert.True(inherited!.IsDone);
        Assert.False(free!.IsDone);
        Assert.False(TaskOwner.None.IsDeleted);
    }

    [Fact]
    public void Inside_Wait_Any_the_running_task_is_the_branch()
    {
        var log = new List<string>();
        var tasks = new TaskManager();

        IEnumerable<Yield> Branch()
        {
            tasks.Add(Count(log, "helper"), owner: TaskHandle.Current);
            yield return Wait.Frames(2);
        }

        IEnumerable<Yield> Parent()
        {
            yield return Wait.Any(Branch(), Wait.Frames(100));
            log.Add("branch over");
            yield return Wait.Frames(5);
        }

        tasks.Add(Parent());
        Tick(tasks, 10);
        // the helper runs on frames 1 (at once) and 2; the branch ends on frame 3, before the helper comes up, which never runs again
        Assert.Equal(["helper 1", "helper 2", "branch over"], log);
    }

    [Fact]
    public void A_listener_can_belong_to_a_task()
    {
        var tasks = new TaskManager();
        var hit = new Signal();
        int calls = 0;

        IEnumerable<Yield> Listening()
        {
            hit.Connect(() => calls++, owner: TaskHandle.Current);
            yield return Wait.Frames(2);
        }

        tasks.Add(Listening());
        tasks.Tick();
        hit.Fire();
        Tick(tasks, 3);
        hit.Fire();
        Assert.Equal(1, calls);
        Assert.Equal(0, hit.ListenerCount);
    }

    [Fact]
    public void An_async_lambda_is_a_task_from_the_next_frame()
    {
        var log = new List<string>();
        var tasks = new TaskManager();
        var title = new Thing();
        int frame = 0;

        TaskHandle plain = tasks.Add(async () =>
        {
            log.Add($"start {frame}");
            await Wait.Frames(2);
            log.Add($"end {frame}");
        });
        tasks.Add(async () =>
        {
            while (true)
            {
                log.Add($"owned {frame}");
                await Wait.Frame;
            }
        }, owner: title);

        for (int i = 0; i < 5; i++)
        {
            frame++;
            if (frame == 3) title.IsDeleted = true;
            tasks.Tick();
        }
        Assert.Equal(["start 1", "owned 1", "owned 2", "end 3"], log);
        Assert.True(plain.IsDone);
    }

    [Fact]
    public void Until_is_an_owner_that_is_gone_once_its_condition_holds_and_stays_gone()
    {
        var log = new List<string>();
        var tasks = new TaskManager();
        int life = 3;
        int asked = 0;
        ITaskOwner phase = TaskOwner.Until(() => { asked++; return life <= 1; });
        var hit = new Signal();
        int calls = 0;
        hit.Connect(() => calls++, owner: phase);

        tasks.Add(Count(log, "phase"), owner: phase);
        Tick(tasks, 2);  // life 3: runs on frames 1 and 2
        life = 1;        // the condition holds from now on
        hit.Fire();
        Tick(tasks, 2);
        life = 3;        // and the owner stays gone though it no longer does
        Assert.True(phase.IsDeleted);
        Assert.Equal(["phase 1", "phase 2"], log);
        Assert.Equal(0, calls);
        int seen = asked;
        Assert.True(phase.IsDeleted);
        Assert.Equal(seen, asked); // once gone, the condition is not asked again
    }

    [Fact]
    public void Current_outside_a_task_is_an_error()
    {
        var e = Assert.Throws<InvalidOperationException>(() => TaskHandle.Current);
        Assert.Contains("inside a task", e.Message);
    }
}
