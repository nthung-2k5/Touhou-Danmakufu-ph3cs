namespace Danmakufu.Host;

/// <summary>
/// One script's cooperative multitasking scheduler - the managed equivalent of the old VM's thread list and its
/// <c>yield()</c>/<c>resume()</c> pair. Each task is a C# iterator method (<c>IEnumerable&lt;Yield&gt;</c>); <see cref="Tick"/>
/// advances every active one once per frame, in FIFO creation order - the running order of original Danmakufu for
/// concurrently spawned tasks (a script's <c>MainLoop</c> is task #1; whatever it spawns with
/// <see cref="DanmakufuScript.AddTask"/> is appended after, in call order).
///
/// What a task yields says when it wants to run again (see <see cref="Yield"/>). A routine it yields runs as part of the
/// same task until it ends, then the task carries on.
///
/// A task added mid-tick (typically a task spawning another one) is queued and first runs on the NEXT <see cref="Tick"/>:
/// the observable behaviour of original Danmakufu, where something created this frame does not act until the next.
/// </summary>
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

    /// <summary>A running task: the root routine, plus the routines it is currently inside of.</summary>
    internal sealed class Routine(IEnumerator<Yield> root)
    {
        private readonly Stack<IEnumerator<Yield>> _stack = new([root]);
        private int _skip; // frames still to sit out
        private Func<bool>? _until; // condition still to wait for
        private bool _advancing; // its code is on the call stack right now
        private bool _stopRequested; // stopped while advancing: it ends at its next yield

        /// <summary>Finished, stopped or failed: it never runs again.</summary>
        public bool IsDone { get; private set; }

        /// <summary>Runs until the task next has to wait; false once the whole task has ended.</summary>
        public bool Advance()
        {
            if (IsDone) return false;

            bool alive;
            _advancing = true;
            try
            {
                alive = Run();
            }
            finally
            {
                _advancing = false;
            }

            if (alive && !_stopRequested) return true;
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

            while (!_stopRequested && _stack.Count > 0)
            {
                IEnumerator<Yield> top = _stack.Peek();
                if (!top.MoveNext())
                {
                    top.Dispose();
                    _stack.Pop();
                    continue;
                }
                if (_stopRequested) break; // what it asked to wait for no longer matters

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
                _stopRequested = true; // an iterator cannot be disposed while it runs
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
        Routine[] routines = Array.ConvertAll(branches, branch => new Routine(Alone(branch).GetEnumerator()));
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
        }
    }

    private static IEnumerable<Yield> Alone(Yield branch)
    {
        yield return branch;
    }

    private readonly LinkedList<Routine> _running = new();
    private readonly List<Routine> _pending = [];
    private bool _stopRequested;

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

    /// <summary>Queues a new task. It joins the FIFO running order on the next <see cref="Tick"/>, not this one.</summary>
    public TaskHandle Add(IEnumerable<Yield> routine)
    {
        var task = new Routine(routine.GetEnumerator());
        _pending.Add(task);
        return new TaskHandle(task);
    }

    /// <summary>Ends every task at the end of the current <see cref="Tick"/> (safe to call from inside a task): CloseScript.</summary>
    public void RequestStop() => _stopRequested = true;

    public void Tick()
    {
        if (_pending.Count > 0)
        {
            // In the order they were queued, so creation order holds even when several were queued before any of them ran
            foreach (Routine task in _pending) _running.AddLast(task);
            _pending.Clear();
        }

        // No node is removed while the tasks run: one task may stop any other, which only marks it ended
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
        RemoveEnded();

        if (_stopRequested)
        {
            _stopRequested = false;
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
