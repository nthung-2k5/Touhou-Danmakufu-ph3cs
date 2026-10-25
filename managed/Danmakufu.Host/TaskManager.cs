namespace Danmakufu.Host;

/// <summary>
/// One script's cooperative multitasking scheduler - the managed equivalent of the old VM's
/// <c>script_machine::threads</c>/<c>environment</c> list and its <c>yield()</c>/<c>resume()</c>
/// pair. Each task is a C# iterator method (<c>IEnumerable&lt;object?&gt;</c>); <see cref="Tick"/> advances
/// every active one exactly once per frame, in FIFO creation order - matching original Danmakufu's running
/// order for concurrently spawned tasks (a script's <c>@MainLoop</c> is task #1; anything it spawns via
/// <see cref="DanmakufuScript.AddTask"/> is appended after, in call order). A bare <c>yield return null;</c>
/// in a task is the direct equivalent of the old language's <c>yield;</c>.
///
/// A task may also <c>yield return</c> another <c>IEnumerable&lt;object?&gt;</c> (e.g.
/// <c>yield return Frames(60);</c> or <c>yield return Shoot();</c>): the sub-routine runs as part of the same task
/// until it finishes, then the task carries on - the equivalent of calling a function that yields.
///
/// A task added mid-tick (typically: a task spawning another one) is queued and only starts running
/// on the NEXT <see cref="Tick"/> - never the one it was added during. This matches the
/// well-known, observable original-Danmakufu behavior that a task/object created this frame
/// doesn't act until next frame, rather than "catching up" instantly.
/// </summary>
public sealed class TaskManager
{
    /// <summary>A running task: the root routine plus any sub-routines it is currently inside of.</summary>
    private sealed class Routine(IEnumerator<object?> root)
    {
        private readonly Stack<IEnumerator<object?>> _stack = new([root]);

        /// <summary>Runs until the next plain <c>yield return</c>; false once the whole routine finished.</summary>
        public bool Advance()
        {
            while (_stack.Count > 0)
            {
                IEnumerator<object?> top = _stack.Peek();
                if (!top.MoveNext())
                {
                    top.Dispose();
                    _stack.Pop();
                    continue;
                }

                if (top.Current is IEnumerable<object?> sub)
                {
                    _stack.Push(sub.GetEnumerator());
                    continue;
                }
                return true;
            }
            return false;
        }

        public void Dispose()
        {
            while (_stack.Count > 0) _stack.Pop().Dispose();
        }
    }

    private readonly LinkedList<Routine> _running = new();
    private readonly List<Routine> _pending = new();
    private bool _stopRequested;

    /// <summary>Every task currently running or queued to start next tick - 0 means this script's whole task tree has finished.</summary>
    public int Count => _running.Count + _pending.Count;

    /// <summary>Queues a new task. It joins the FIFO running order on the next <see cref="Tick"/>, not this one.</summary>
    public void Add(IEnumerable<object?> routine) => _pending.Add(new Routine(routine.GetEnumerator()));

    /// <summary>Ends every task at the end of the current <see cref="Tick"/> (safe to call from inside a task) - the script's CloseScript.</summary>
    public void RequestStop() => _stopRequested = true;

    public void Tick()
    {
        if (_pending.Count > 0)
        {
            // Appended in the order they were queued, preserving creation-order running order
            // even across several Tick()s' worth of spawning before any of them first run.
            foreach (Routine task in _pending) _running.AddLast(task);
            _pending.Clear();
        }

        LinkedListNode<Routine>? node = _running.First;
        while (node is not null)
        {
            // Captured before the body runs: the task's own step may call AddTask(), but
            // never removes an EXISTING node (only Tick()/Clear() do), so this is always safe.
            LinkedListNode<Routine>? next = node.Next;

            bool alive;
            try
            {
                alive = node.Value.Advance();
            }
            catch (Exception ex)
            {
                Console.Error.WriteLine($"Task threw: {ex}");
                alive = false;
            }

            if (!alive)
            {
                node.Value.Dispose();
                _running.Remove(node);
            }

            node = next;
        }

        if (_stopRequested)
        {
            _stopRequested = false;
            Clear();
        }
    }

    /// <summary>Disposes and drops every running and pending task, e.g. when the owning script unloads.</summary>
    public void Clear()
    {
        foreach (Routine task in _running) task.Dispose();
        _running.Clear();

        foreach (Routine task in _pending) task.Dispose();
        _pending.Clear();
    }
}
