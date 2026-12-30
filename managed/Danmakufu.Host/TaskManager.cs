namespace Danmakufu.Host;

/// <summary>
/// One script's cooperative multitasking scheduler - the managed equivalent of the old VM's thread list and its
/// <c>yield()</c>/<c>resume()</c> pair. Each task is a C# iterator method (<c>IEnumerable&lt;Yield&gt;</c>); <see cref="Tick"/>
/// advances every active one once per frame, in FIFO creation order - the running order of original Danmakufu for
/// concurrently spawned tasks (a script's <c>MainLoop</c> is task #1; whatever it spawns with
/// <see cref="DanmakufuScript.AddTask(IEnumerable{Yield}, ITaskOwner?)"/> is appended after, in call order).
///
/// What a task yields says when it wants to run again (see <see cref="Yield"/>). A routine it yields runs as part of the
/// same task until it ends, then the task carries on.
///
/// A task added by script code starts at once, as every task call of original Danmakufu did: it runs up to its first wait inside the
/// call, then the code that added it carries on, the same frame; from the next frame on it takes its place in the running order after
/// the tasks that were there before. Script code is any task (of any scheduler, so an event listener too) and a script's
/// <c>Initialize</c> (or a player's <c>Create</c> and <c>Run</c>). A task the engine adds (a main loop, a started script or scene) is
/// queued and first runs at the next <see cref="Tick"/>.
/// </summary>
/// <example>
/// <code>
/// var tasks = new TaskManager();
/// tasks.Add(BigBall(0, 135));
/// while (tasks.Count &gt; 0)
/// {
///     tasks.Tick();   // one step of each task, in the order they were added
///     yield return Wait.Frame;
/// }
/// </code>
/// </example>
/// <remarks>Not thread-safe: a task, and everything it calls, runs on the engine's thread. Two tasks never run at the same moment, so what they share needs no lock.</remarks>
public sealed class TaskManager
{
    /// <summary>What a task does after one of its yields has been taken in.</summary>
    private enum Step
    {
        /// <summary>Stop for this frame.</summary>
        Suspend,

        /// <summary>Nothing to wait for: run the task on right away.</summary>
        Continue,
    }

    /// <summary>
    /// The task whose code is running right now (innermost, for the branches of Wait.All/Any), on this thread; null between tasks.
    /// <see cref="StgObject.OwnTask"/> and <see cref="Add(IEnumerable{Yield}, ITaskOwner?)"/> read it.
    /// </summary>
    [ThreadStatic] private static Routine? s_advancing;

    /// <summary>The scheduler of the task running now, if any (what <see cref="StgObject.Emit"/> adds its watcher to).</summary>
    internal static TaskManager? Current => s_advancing?.Manager;

    /// <summary>The task running now, innermost (a branch of Wait.All/Any), if any: <see cref="TaskHandle.Current"/>.</summary>
    internal static Routine? Running => s_advancing;

    /// <summary>How deep this thread is in script code outside any task (an Initialize): tasks added there start at once.</summary>
    [ThreadStatic] private static int s_scriptCode;

    /// <summary>Runs <paramref name="code"/> - a script's Initialize, say - as script code: the tasks it adds start at once.</summary>
    internal static void RunScriptCode(Action code)
    {
        s_scriptCode++;
        try
        {
            code();
        }
        finally
        {
            s_scriptCode--;
        }
    }

    /// <summary>A running task: the root routine, plus the routines it is currently inside of.</summary>
    internal sealed class Routine(IEnumerator<Yield> root, TaskManager? manager = null, ITaskOwner? owner = null, Routine? partOf = null)
    {
        private readonly Stack<IEnumerator<Yield>> _stack = new([root]);

        /// <summary>The scheduler it was added to (null for a branch of Wait.All/Any).</summary>
        public TaskManager? Manager { get; } = manager;

        /// <summary>The object it belongs to: once that is deleted the task ends at its next resume, without running again.</summary>
        public ITaskOwner? Owner { get; set; } = owner;
        private int _skip; // frames still to sit out
        private Func<bool>? _until; // condition still to wait for
        private bool _advancing; // its code is on the call stack right now
        private bool _stopPending; // stopped while advancing: it ends at its next yield

        private bool _stopAsked;

        /// <summary>
        /// Asked to stop (<see cref="TaskHandle.RequestStop"/>): the task decides when, by reading this. A branch of Wait.All/Any is
        /// part of the task that waits, so it is asked when that task is.
        /// </summary>
        public bool StopRequested => _stopAsked || partOf is { StopRequested: true };

        /// <summary>Asks the task to stop; it is not stopped by this.</summary>
        public void RequestStop() => _stopAsked = true;

        /// <summary>Finished, stopped or failed: it never runs again.</summary>
        public bool IsDone { get; private set; }

        /// <summary>Runs until the task next has to wait; false once the whole task has ended.</summary>
        public bool Advance()
        {
            if (IsDone) return false;
            if (Owner is { IsDeleted: true })
            {
                Stop(); // at the wait it stopped in: it never runs again
                return false;
            }

            bool alive;
            _advancing = true;
            Routine? outer = s_advancing;
            s_advancing = this;
            try
            {
                alive = Run();
            }
            finally
            {
                s_advancing = outer;
                _advancing = false;
            }

            if (alive && !_stopPending) return true;
            Stop();
            return false;
        }

        private bool Run()
        {
            if (_skip > 0)
            {
                _skip--;
                return true;
            }

            if (_until is not null)
            {
                if (!_until()) return true;
                _until = null;
            }

            while (!_stopPending && _stack.Count > 0)
            {
                IEnumerator<Yield> top = _stack.Peek();
                if (!top.MoveNext())
                {
                    top.Dispose();
                    _stack.Pop();
                    continue;
                }
                if (_stopPending)
                {
                    (top.Current.Value as IDroppableWait)?.Drop(); // what it asked to wait for no longer matters
                    break;
                }

                // A switch EXPRESSION: forgetting a case of the union is then a compile error (CS8509, see the csproj).
                Step step = top.Current switch
                {
                    NextFrame => Step.Suspend,
                    WaitFrames frames => Skip(frames.Count),
                    WaitUntil until => Until(until.Condition),
                    IEnumerable<Yield> routine => Enter(routine),
                };
                if (step == Step.Suspend) return true;
            }
            return false;
        }

        private Step Skip(int frames)
        {
            if (frames <= 0) return Step.Continue;
            _skip = frames - 1; // this frame counts as the first
            return Step.Suspend;
        }

        private Step Until(Func<bool> condition)
        {
            if (condition()) return Step.Continue;
            _until = condition;
            return Step.Suspend;
        }

        private Step Enter(IEnumerable<Yield> routine)
        {
            _stack.Push(routine.GetEnumerator());
            return Step.Continue;
        }

        /// <summary>Ends the task, running the pending using and finally blocks; at its next yield if it is running right now.</summary>
        public void Stop()
        {
            if (IsDone) return;
            if (_advancing)
            {
                _stopPending = true; // an iterator cannot be disposed while it runs
                return;
            }

            IsDone = true;
            _until = null;
            while (_stack.Count > 0)
            {
                try
                {
                    _stack.Pop().Dispose(); // runs the pending using and finally blocks
                }
                catch (Exception ex)
                {
                    ScriptLog.Error("Cleaning up a stopped task", ex);
                }
            }
        }
    }

    /// <summary>
    /// What <see cref="Wait.All"/> and Wait.Any yield: a routine that runs the branches side by side, advancing each once a frame in
    /// the order given. With <paramref name="firstWins"/> it ends as soon as one branch does. Whichever way it ends (a branch threw, the
    /// task was stopped), the branches still running are stopped with it.
    /// </summary>
    internal static IEnumerable<Yield> Together(Yield[] branches, bool firstWins, Result<int>? winner)
    {
        // (runs inside the task that yielded it, so the branches belong where it does: what they add inherits its owner)
        Routine? parent = s_advancing;
        Routine[] routines = Array.ConvertAll(branches, branch => new Routine(Alone(branch).GetEnumerator(), parent?.Manager, parent?.Owner, parent));
        try
        {
            while (true)
            {
                bool anyLeft = false;
                for (int i = 0; i < routines.Length; i++)
                {
                    if (routines[i].IsDone) continue;
                    if (routines[i].Advance())
                    {
                        anyLeft = true;
                    }
                    else if (firstWins)
                    {
                        winner?.Set(i);
                        yield break;
                    }
                }
                if (!anyLeft) yield break;
                yield return Wait.Frame;
            }
        }
        finally
        {
            foreach (Routine routine in routines) routine.Stop();
            foreach (Yield branch in branches) (branch.Value as IDroppableWait)?.Drop(); // one that never started has no finally to run
        }
    }

    private static IEnumerable<Yield> Alone(Yield branch)
    {
        yield return branch;
    }

    private readonly LinkedList<Routine> _running = new();
    private readonly List<Routine> _pending = [];
    private bool _stopAllPending;
    private bool _ticking;

    /// <summary>Every task running or queued to start next tick. 0 means the script's whole task tree has finished.</summary>
    public int Count
    {
        get
        {
            int count = 0;
            foreach (Routine task in _running) if (!task.IsDone) count++;
            foreach (Routine task in _pending) if (!task.IsDone) count++;
            return count;
        }
    }

    /// <summary>
    /// Adds a new task. Added by script code (a running task of any scheduler, or a script's Initialize) it starts at once, running
    /// up to its first wait before this returns (as a task call of original Danmakufu did); added from anywhere else it first runs at
    /// the next <see cref="Tick"/>. Either way it joins the FIFO running order from the next <see cref="Tick"/>.
    /// With an <paramref name="owner"/> the task belongs to that object: it ends at its next wait once the object is deleted. Without
    /// one, a task added by a task of this scheduler that belongs to an object belongs to that object too; <see cref="TaskOwner.None"/>
    /// makes it belong to nothing all the same.
    /// </summary>
    public TaskHandle Add(IEnumerable<Yield> routine, ITaskOwner? owner = null) => Add(routine, owner, startNow: true);

    /// <summary>
    /// <see cref="Add(IEnumerable{Yield}, ITaskOwner?)"/> that never starts the task at once: it first runs at the next <see cref="Tick"/>.
    /// The engine uses it for what it adds itself (main loops, framework tasks, what ticks another script or a scene), so that starting
    /// one (StartScript, StartScene) takes effect the next frame, as a started script did in the original.
    /// </summary>
    internal TaskHandle AddNextFrame(IEnumerable<Yield> routine, ITaskOwner? owner = null) => Add(routine, owner, startNow: false);

    private TaskHandle Add(IEnumerable<Yield> routine, ITaskOwner? owner, bool startNow)
    {
        Routine? adder = s_advancing;
        bool fromHere = adder is not null && adder.Manager == this;
        owner ??= fromHere ? adder!.Owner : null;
        var task = new Routine(routine.GetEnumerator(), this, owner);
        // Queued first, so it keeps its place before the tasks its first step adds; queued tasks join at the next tick, so this tick
        // does not step it again. One that ends in its first step is dropped there.
        _pending.Add(task);
        if (startNow && (adder is not null || s_scriptCode > 0))
        {
            try
            {
                task.Advance(); // its first step is this frame's
            }
            catch (Exception ex)
            {
                ScriptLog.Error("Task", ex); // its failure is its own: the code that added it carries on
                task.Stop();
            }
        }
        return new TaskHandle(task);
    }

    /// <summary><see cref="Add(IEnumerable{Yield}, ITaskOwner?)"/> for an async lambda (a <see cref="DanmakuTask"/>), called once, here.</summary>
    public TaskHandle Add(Func<DanmakuTask> body, ITaskOwner? owner = null)
    {
        ArgumentNullException.ThrowIfNull(body);
        return Add(body(), owner);
    }

    /// <summary>
    /// What <see cref="StgObject.OwnTask"/> and <see cref="DanmakufuObject.OwnTask"/> yield: the task running now belongs to
    /// <paramref name="owner"/> from here on. Carries on at
    /// once, or, if the object is already gone, stops here for good.
    /// </summary>
    internal static Yield TakeOwnership(ITaskOwner owner)
    {
        Routine task = s_advancing ?? throw new InvalidOperationException("OwnTask can only be used inside a task: yield return obj.OwnTask();");
        task.Owner = owner;
        return owner.IsDeleted ? Wait.Frame : Wait.Frames(0);
    }

    /// <summary>
    /// Ends every task at the end of the current <see cref="Tick"/> (safe to call from inside a task): CloseScript. This is a stop, not
    /// a request (for that, see <see cref="TaskHandle.RequestStop"/>).
    /// </summary>
    public void StopAllAtEndOfTick() => _stopAllPending = true;

    /// <summary>Ends every task now, so none of them runs again; from inside its own <see cref="Tick"/>, at the end of it.</summary>
    public void Close()
    {
        if (_ticking) StopAllAtEndOfTick();
        else Clear();
    }

    /// <summary>
    /// Runs one frame: every task that is due, in the order they were added. A task added meanwhile by one of them has already made this
    /// frame's step (see <see cref="Add(IEnumerable{Yield}, ITaskOwner?)"/>) and is stepped again from the next call.
    /// </summary>
    public void Tick()
    {
        if (_pending.Count > 0)
        {
            // In the order they were queued, so creation order holds even when several were queued before any of them ran
            foreach (Routine task in _pending) _running.AddLast(task);
            _pending.Clear();
        }

        // No node is removed while the tasks run: one task may stop any other, which only marks it ended
        _ticking = true;
        try
        {
            for (LinkedListNode<Routine>? node = _running.First; node is not null; node = node.Next)
            {
                try
                {
                    node.Value.Advance();
                }
                catch (Exception ex)
                {
                    ScriptLog.Error("Task", ex);
                    node.Value.Stop();
                }
            }
        }
        finally
        {
            _ticking = false;
        }
        RemoveEnded();

        if (_stopAllPending)
        {
            _stopAllPending = false;
            Clear();
        }
    }

    /// <summary>
    /// Disposes and drops every running and pending task, e.g. when the owning script unloads. That runs the tasks' pending <c>using</c> and
    /// <c>finally</c> blocks; one that throws is logged and the others still run.
    /// </summary>
    public void Clear()
    {
        Routine[] ending = [.. _running, .. _pending];
        _running.Clear();
        _pending.Clear();
        foreach (Routine task in ending) task.Stop();
        _pending.Clear(); // a task added by that cleanup never starts
    }

    private void RemoveEnded()
    {
        LinkedListNode<Routine>? node = _running.First;
        while (node is not null)
        {
            LinkedListNode<Routine>? next = node.Next;
            if (node.Value.IsDone) _running.Remove(node);
            node = next;
        }
    }
}
