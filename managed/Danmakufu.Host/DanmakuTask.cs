using System.Runtime.CompilerServices;
using System.Runtime.ExceptionServices;

namespace Danmakufu.Host;

/// <summary>
/// A routine written as an <c>async</c> method: <c>await</c> in place of <c>yield return</c>, and a real return value with
/// <see cref="DanmakuTask{T}"/>. It runs on the script's <see cref="TaskManager"/> like any routine, one frame at a time, on the
/// engine's thread; no thread pool and no SynchronizationContext are involved.
/// <code>
/// protected override async DanmakuTask Work()
/// {
///     await Boss.MoveTo(cx, 60, 60);
///     while (true)
///     {
///         await Wait.Frames(90);
///         AddTask(BigBall(0, 135));                // a task of its own
///         int fired = await Volley(12);            // part of this one, with its result
///     }
/// }
/// </code>
/// It is cold: calling the method runs nothing. Its code starts when a task runs it: passed to <c>AddTask</c>, awaited, or yielded
/// from an iterator routine (<c>yield return Volley(12);</c>) - which makes it the same, frame for frame, as the iterator it replaces.
/// <para>
/// What can be awaited: every <see cref="Yield"/> (<see cref="Wait.Frame"/>, <see cref="Wait.Frames"/>, <see cref="Wait.Until"/>,
/// <c>Wait.All</c>, <c>Wait.Any</c>, <c>obj.MoveTo(...)</c>, a signal's <c>Next()</c> ...), an iterator routine, another
/// DanmakuTask, and a signal (for its value). Awaiting anything else (a <see cref="System.Threading.Tasks.Task"/>) throws: it would
/// carry on on another thread.
/// </para>
/// <para>
/// A task that is stopped (its owner deleted, <see cref="TaskHandle.Stop"/>, its script closed) is stopped at the await it waits in:
/// that await throws a <see cref="TaskStoppedException"/>, so its <c>finally</c> and <c>using</c> blocks run. Do not catch it.
/// </para>
/// A DanmakuTask runs once: running it a second time throws.
/// </summary>
/// <remarks>Only for the engine's own waits: a <c>DanmakuTask</c> cannot await a <see cref="System.Threading.Tasks.Task"/>, and must not be used from another thread.</remarks>
[AsyncMethodBuilder(typeof(DanmakuTaskBuilder))]
public class DanmakuTask : IEnumerable<Yield>
{
    /// <summary>The task whose code is running right now on this thread (innermost), so that an await can see it is being stopped.</summary>
    [ThreadStatic] private static DanmakuTask? s_running;

    private IAsyncStateMachine? _machine;
    private Yield _waitingFor;
    private bool _started;
    private bool _stopping;
    private ExceptionDispatchInfo? _failure;

    /// <summary>True once its code has run to the end, thrown, or been stopped.</summary>
    public bool IsCompleted { get; private set; }

    /// <summary>True if it ended by throwing (stopping included).</summary>
    public bool IsFaulted => _failure is not null;

    /// <summary>Set when a DanmakuTask awaits it: it then leaves its exception to the awaiting one instead of throwing it itself.</summary>
    internal bool IsAwaited { get; set; }

    internal void Begin(IAsyncStateMachine machine) => _machine = machine;

    internal void WaitFor(Yield what) => _waitingFor = what;

    internal void Complete() => IsCompleted = true;

    internal void Fail(Exception exception)
    {
        _failure = ExceptionDispatchInfo.Capture(exception);
        IsCompleted = true;
    }

    /// <summary>What an await inside its code checks: true once the running task is being stopped.</summary>
    internal static bool RunningIsStopping => s_running is { _stopping: true };

    /// <summary>Throws what it ended with, if anything (the awaiting side).</summary>
    internal void ThrowIfFailed() => _failure?.Throw();

    /// <summary>Runs its code on to its next await (or its end).</summary>
    private void Resume()
    {
        DanmakuTask? outer = s_running;
        s_running = this;
        try
        {
            _machine!.MoveNext(); // the builder catches what the code throws: it never escapes here
        }
        finally
        {
            s_running = outer;
        }
    }

    /// <summary>The routine a task runs: the code a frame at a time, handing each await's wait to the scheduler.</summary>
    private IEnumerable<Yield> Run()
    {
        if (_machine is null) throw new InvalidOperationException("A DanmakuTask comes from an async method.");
        try
        {
            Resume();
            while (!IsCompleted)
            {
                yield return _waitingFor;
                Resume();
            }
        }
        finally
        {
            if (!IsCompleted) Stop();
        }

        // Nothing waits for it: what it threw ends its task (and is logged) as an iterator's exception would. Being stopped is not a failure.
        if (_failure is not null && !IsAwaited && _failure.SourceException is not TaskStoppedException) _failure.Throw();
    }

    /// <summary>Stops it where it waits: that await throws, so its cleanup runs, to the end of its code.</summary>
    private void Stop()
    {
        _stopping = true;
        Resume();
        if (!IsCompleted) Fail(new InvalidOperationException("A stopped DanmakuTask kept running."));
        if (_failure is { SourceException: not TaskStoppedException }) _failure.Throw(); // its cleanup threw: reported by the scheduler
    }

    /// <summary>Runs it as an iterator routine (what <c>AddTask</c> and <c>yield return</c> do with it). Throws if it already ran.</summary>
    /// <exception cref="InvalidOperationException">The task has run before: it runs once.</exception>
    public IEnumerator<Yield> GetEnumerator()
    {
        if (_started) throw new InvalidOperationException("A DanmakuTask runs once: call its method again for another run.");
        _started = true;
        return Run().GetEnumerator();
    }

    System.Collections.IEnumerator System.Collections.IEnumerable.GetEnumerator() => GetEnumerator();

    /// <summary>Lets an <c>async DanmakuTask</c> await it: as part of the awaiting task, which then carries on with its result.</summary>
    public DanmakuTaskAwaiter GetAwaiter() => new(this);

    /// <summary>A routine to run as a task of its own or in Wait.All / Wait.Any: the same as passing the task.</summary>
    public static implicit operator Yield(DanmakuTask task) => (IEnumerable<Yield>)task;

    /// <summary>Has it already started (run by a task, or awaited)?</summary>
    internal bool HasStarted => _started;
}

/// <summary>A <see cref="DanmakuTask"/> with a result: <c>int hits = await CountHits();</c>.</summary>
[AsyncMethodBuilder(typeof(DanmakuTaskBuilder<>))]
public sealed class DanmakuTask<T> : DanmakuTask
{
    private T _result = default!;

    /// <summary>What it returned. Throws what it threw, or an <see cref="InvalidOperationException"/> before it has ended.</summary>
    public T Result
    {
        get
        {
            if (!IsCompleted) throw new InvalidOperationException("The DanmakuTask has not ended yet.");
            ThrowIfFailed();
            return _result;
        }
    }

    internal void Complete(T result)
    {
        _result = result;
        Complete();
    }

    /// <summary>Lets an <c>async DanmakuTask</c> await it for its result.</summary>
    public new DanmakuTaskAwaiter<T> GetAwaiter() => new(this);
}

/// <summary>Thrown at the await a <see cref="DanmakuTask"/> waits in when its task is stopped. Do not catch it.</summary>
public sealed class TaskStoppedException() : Exception("The task was stopped.");

/// <summary>Something an await inside a DanmakuTask hands to the scheduler: what to wait for.</summary>
internal interface IDanmakuAwaiter
{
    Yield WaitingFor { get; }
}

/// <summary>Awaits a <see cref="Yield"/>: <c>await Wait.Frames(60);</c>.</summary>
public readonly struct YieldAwaiter(Yield what) : ICriticalNotifyCompletion, IDanmakuAwaiter
{
    Yield IDanmakuAwaiter.WaitingFor => what;

    /// <summary>Only once its task is being stopped (the await then throws right away); the scheduler decides the rest.</summary>
    public bool IsCompleted => DanmakuTask.RunningIsStopping;

    /// <summary>Ends the await (called by the compiler): throws <see cref="TaskStoppedException"/> if the task is being stopped, or what the awaited code threw.</summary>
    public void GetResult()
    {
        if (DanmakuTask.RunningIsStopping) throw new TaskStoppedException();
    }

    /// <summary>Throws: this can only be awaited inside an <c>async DanmakuTask</c> method, which hands the wait to the scheduler instead.</summary>
    public void OnCompleted(Action continuation) => throw DanmakuTaskBuilder.OnlyInDanmakuTask();

    /// <summary>Throws: this can only be awaited inside an <c>async DanmakuTask</c> method, which hands the wait to the scheduler instead.</summary>
    public void UnsafeOnCompleted(Action continuation) => throw DanmakuTaskBuilder.OnlyInDanmakuTask();
}

/// <summary>Awaits another <see cref="DanmakuTask"/>.</summary>
public readonly struct DanmakuTaskAwaiter : ICriticalNotifyCompletion, IDanmakuAwaiter
{
    private readonly DanmakuTask _task;

    internal DanmakuTaskAwaiter(DanmakuTask task)
    {
        _task = task;
        if (!task.HasStarted) task.IsAwaited = true;
    }

    /// <summary>
    /// Not started yet: runs as part of the awaiting task. Already running elsewhere (as a task of its own): waits until it has ended.
    /// </summary>
    Yield IDanmakuAwaiter.WaitingFor
    {
        get
        {
            DanmakuTask task = _task;
            return task.HasStarted ? Wait.Until(() => task.IsCompleted) : task;
        }
    }

    /// <summary>Whether the await can carry on at once (asked by the compiler): when the awaited task has ended, or the awaiting one is being stopped.</summary>
    public bool IsCompleted => DanmakuTask.RunningIsStopping || _task.IsCompleted;

    /// <summary>Ends the await (called by the compiler): throws <see cref="TaskStoppedException"/> if the task is being stopped, or what the awaited code threw.</summary>
    public void GetResult()
    {
        if (DanmakuTask.RunningIsStopping) throw new TaskStoppedException();
        _task.ThrowIfFailed();
    }

    /// <summary>Throws: this can only be awaited inside an <c>async DanmakuTask</c> method, which hands the wait to the scheduler instead.</summary>
    public void OnCompleted(Action continuation) => throw DanmakuTaskBuilder.OnlyInDanmakuTask();

    /// <summary>Throws: this can only be awaited inside an <c>async DanmakuTask</c> method, which hands the wait to the scheduler instead.</summary>
    public void UnsafeOnCompleted(Action continuation) => throw DanmakuTaskBuilder.OnlyInDanmakuTask();
}

/// <summary>Awaits a <see cref="DanmakuTask{T}"/> for its result.</summary>
public readonly struct DanmakuTaskAwaiter<T> : ICriticalNotifyCompletion, IDanmakuAwaiter
{
    private readonly DanmakuTaskAwaiter _inner;
    private readonly DanmakuTask<T> _task;

    internal DanmakuTaskAwaiter(DanmakuTask<T> task)
    {
        _inner = new DanmakuTaskAwaiter(task);
        _task = task;
    }

    Yield IDanmakuAwaiter.WaitingFor => ((IDanmakuAwaiter)_inner).WaitingFor;

    /// <summary>Whether the await can carry on at once (asked by the compiler): when the awaited task has ended, or the awaiting one is being stopped.</summary>
    public bool IsCompleted => _inner.IsCompleted;

    /// <summary>Ends the await with its value (called by the compiler); throws <see cref="TaskStoppedException"/> if the task is being stopped, or what the awaited code threw.</summary>
    public T GetResult()
    {
        _inner.GetResult();
        return _task.Result;
    }

    /// <summary>Throws: this can only be awaited inside an <c>async DanmakuTask</c> method, which hands the wait to the scheduler instead.</summary>
    public void OnCompleted(Action continuation) => throw DanmakuTaskBuilder.OnlyInDanmakuTask();

    /// <summary>Throws: this can only be awaited inside an <c>async DanmakuTask</c> method, which hands the wait to the scheduler instead.</summary>
    public void UnsafeOnCompleted(Action continuation) => throw DanmakuTaskBuilder.OnlyInDanmakuTask();
}

/// <summary>Awaits a <see cref="Signal{T}"/>'s next fire, for its value.</summary>
public readonly struct SignalAwaiter<T> : ICriticalNotifyCompletion, IDanmakuAwaiter
{
    private readonly Yield _next;
    private readonly Result<T> _value;

    internal SignalAwaiter(Yield next, Result<T> value)
    {
        _next = next;
        _value = value;
    }

    Yield IDanmakuAwaiter.WaitingFor => _next;

    /// <summary>Whether the await can carry on at once (asked by the compiler): when the awaited task has ended, or the awaiting one is being stopped.</summary>
    public bool IsCompleted => DanmakuTask.RunningIsStopping;

    /// <summary>Ends the await with its value (called by the compiler); throws <see cref="TaskStoppedException"/> if the task is being stopped, or what the awaited code threw.</summary>
    public T GetResult()
    {
        if (DanmakuTask.RunningIsStopping) throw new TaskStoppedException();
        return _value.Value;
    }

    /// <summary>Throws: this can only be awaited inside an <c>async DanmakuTask</c> method, which hands the wait to the scheduler instead.</summary>
    public void OnCompleted(Action continuation) => throw DanmakuTaskBuilder.OnlyInDanmakuTask();

    /// <summary>Throws: this can only be awaited inside an <c>async DanmakuTask</c> method, which hands the wait to the scheduler instead.</summary>
    public void UnsafeOnCompleted(Action continuation) => throw DanmakuTaskBuilder.OnlyInDanmakuTask();
}

/// <summary>Awaits something that ends with a value (a scene, a stage): waits with a <see cref="Yield"/>, then reads the value.</summary>
public readonly struct ResultAwaiter<T> : ICriticalNotifyCompletion, IDanmakuAwaiter
{
    private readonly Yield _wait;
    private readonly Func<T> _result;

    internal ResultAwaiter(Yield wait, Func<T> result)
    {
        _wait = wait;
        _result = result;
    }

    Yield IDanmakuAwaiter.WaitingFor => _wait;

    /// <summary>Whether the await can carry on at once (asked by the compiler): when the awaited task has ended, or the awaiting one is being stopped.</summary>
    public bool IsCompleted => DanmakuTask.RunningIsStopping;

    /// <summary>Ends the await with its value (called by the compiler); throws <see cref="TaskStoppedException"/> if the task is being stopped, or what the awaited code threw.</summary>
    public T GetResult()
    {
        if (DanmakuTask.RunningIsStopping) throw new TaskStoppedException();
        return _result();
    }

    /// <summary>Throws: this can only be awaited inside an <c>async DanmakuTask</c> method, which hands the wait to the scheduler instead.</summary>
    public void OnCompleted(Action continuation) => throw DanmakuTaskBuilder.OnlyInDanmakuTask();

    /// <summary>Throws: this can only be awaited inside an <c>async DanmakuTask</c> method, which hands the wait to the scheduler instead.</summary>
    public void UnsafeOnCompleted(Action continuation) => throw DanmakuTaskBuilder.OnlyInDanmakuTask();
}

/// <summary>What makes <c>await</c> work on the waits inside a DanmakuTask.</summary>
public static class DanmakuAwaitExtensions
{
    /// <summary><c>await Wait.Frames(60);</c> and every other <see cref="Yield"/>.</summary>
    public static YieldAwaiter GetAwaiter(this Yield what) => new(what);

    /// <summary><c>await Transition.FadeOut();</c>: an iterator routine, run as part of the awaiting task.</summary>
    public static YieldAwaiter GetAwaiter(this IEnumerable<Yield> routine) => new(routine);
}

/// <summary>The async method builder of <see cref="DanmakuTask"/> (used by the compiler, not by scripts).</summary>
public struct DanmakuTaskBuilder
{
    private DanmakuTask? _task;

    /// <summary>Makes the builder of one call (called by the compiler).</summary>
    public static DanmakuTaskBuilder Create() => default;

    /// <summary>The task the <c>async</c> method returns.</summary>
    public DanmakuTask Task => _task ??= new DanmakuTask();

    /// <summary>Does not run the code: a DanmakuTask starts when a task runs it.</summary>
    public void Start<TStateMachine>(ref TStateMachine stateMachine) where TStateMachine : IAsyncStateMachine
    {
        DanmakuTask task = Task; // before the copy below, so that the copy's builder holds the same task
        task.Begin(stateMachine);
    }

    /// <summary>Not used (part of the builder pattern).</summary>
    public void SetStateMachine(IAsyncStateMachine stateMachine) { }

    /// <summary>Called by the compiler when the method returns: the task has ended.</summary>
    public void SetResult() => Task.Complete();

    /// <summary>Called by the compiler when the method throws: the task has failed with <paramref name="exception"/>.</summary>
    public void SetException(Exception exception) => Task.Fail(exception);

    /// <summary>Called by the compiler at an await: hands what is awaited to the scheduler. Throws for anything that is not a wait of this engine (a <see cref="System.Threading.Tasks.Task"/>, for one).</summary>
    public void AwaitOnCompleted<TAwaiter, TStateMachine>(ref TAwaiter awaiter, ref TStateMachine stateMachine)
        where TAwaiter : INotifyCompletion where TStateMachine : IAsyncStateMachine
        => Task.WaitFor(WaitOf(awaiter));

    /// <summary>Called by the compiler at an await: hands what is awaited to the scheduler. Throws for anything that is not a wait of this engine (a <see cref="System.Threading.Tasks.Task"/>, for one).</summary>
    public void AwaitUnsafeOnCompleted<TAwaiter, TStateMachine>(ref TAwaiter awaiter, ref TStateMachine stateMachine)
        where TAwaiter : ICriticalNotifyCompletion where TStateMachine : IAsyncStateMachine
        => Task.WaitFor(WaitOf(awaiter));

    internal static Yield WaitOf<TAwaiter>(TAwaiter awaiter) =>
        awaiter is IDanmakuAwaiter danmaku ? danmaku.WaitingFor : throw OnlyDanmakuWaits(typeof(TAwaiter));

    internal static Exception OnlyDanmakuWaits(Type awaiter) => new InvalidOperationException(
        $"A DanmakuTask can only await frame waits, routines and other DanmakuTasks, not {awaiter.Name}: it runs on the engine's frame, on one thread.");

    internal static Exception OnlyInDanmakuTask() => new InvalidOperationException("This can only be awaited inside an async DanmakuTask method.");
}

/// <summary>The async method builder of <see cref="DanmakuTask{T}"/> (used by the compiler, not by scripts).</summary>
public struct DanmakuTaskBuilder<T>
{
    private DanmakuTask<T>? _task;

    /// <summary>Makes the builder of one call (called by the compiler).</summary>
    public static DanmakuTaskBuilder<T> Create() => default;

    /// <summary>The task the <c>async</c> method returns.</summary>
    public DanmakuTask<T> Task => _task ??= new DanmakuTask<T>();

    /// <summary>Does not run the code: a DanmakuTask starts when a task runs it.</summary>
    public void Start<TStateMachine>(ref TStateMachine stateMachine) where TStateMachine : IAsyncStateMachine
    {
        DanmakuTask<T> task = Task;
        task.Begin(stateMachine);
    }

    /// <summary>Not used (part of the builder pattern).</summary>
    public void SetStateMachine(IAsyncStateMachine stateMachine) { }

    /// <summary>Called by the compiler when the method returns: the task has ended.</summary>
    public void SetResult(T result) => Task.Complete(result);

    /// <summary>Called by the compiler when the method throws: the task has failed with <paramref name="exception"/>.</summary>
    public void SetException(Exception exception) => Task.Fail(exception);

    /// <summary>Called by the compiler at an await: hands what is awaited to the scheduler. Throws for anything that is not a wait of this engine (a <see cref="System.Threading.Tasks.Task"/>, for one).</summary>
    public void AwaitOnCompleted<TAwaiter, TStateMachine>(ref TAwaiter awaiter, ref TStateMachine stateMachine)
        where TAwaiter : INotifyCompletion where TStateMachine : IAsyncStateMachine
        => Task.WaitFor(DanmakuTaskBuilder.WaitOf(awaiter));

    /// <summary>Called by the compiler at an await: hands what is awaited to the scheduler. Throws for anything that is not a wait of this engine (a <see cref="System.Threading.Tasks.Task"/>, for one).</summary>
    public void AwaitUnsafeOnCompleted<TAwaiter, TStateMachine>(ref TAwaiter awaiter, ref TStateMachine stateMachine)
        where TAwaiter : ICriticalNotifyCompletion where TStateMachine : IAsyncStateMachine
        => Task.WaitFor(DanmakuTaskBuilder.WaitOf(awaiter));
}
