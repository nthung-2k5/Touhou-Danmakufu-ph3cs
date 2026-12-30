namespace Danmakufu.Host;

/// <summary>
/// A task started with <see cref="DanmakufuScript.AddTask(IEnumerable{Yield}, ITaskOwner?)"/> (or <see cref="TaskManager.Add(IEnumerable{Yield}, ITaskOwner?)"/>): ask whether it has ended, or stop it
/// without stopping the whole script.
/// <code>
/// TaskHandle aim = AddTask(AimAtPlayer());
/// yield return Wait.Frames(120);
/// aim.Stop();
/// </code>
/// A task is also an owner (<see cref="ITaskOwner"/>): a task that belongs to it ends once it has ended. <see cref="Current"/> is the
/// running task, so a task can start helpers that end with it:
/// <code>
/// AddTask(Aim(), owner: TaskHandle.Current);   // ends at its next wait once this task has ended, however it ended
/// </code>
/// </summary>
public sealed class TaskHandle : ITaskOwner
{
    private readonly TaskManager.Routine _task;

    internal TaskHandle(TaskManager.Routine task) => _task = task;

    /// <summary>
    /// The task running now (inside <c>Wait.All</c> or <c>Wait.Any</c>, the branch running now, which ends with the
    /// wait). Throws outside a task.
    /// </summary>
    /// <exception cref="InvalidOperationException">No task is running.</exception>
    public static TaskHandle Current => new(TaskManager.Running ??
        throw new InvalidOperationException("TaskHandle.Current can only be used inside a task"));

    /// <summary>
    /// Asks the task to stop, the way C++'s <c>std::jthread::request_stop</c> does: nothing is cut off. The task reads
    /// <see cref="StopRequested"/> (or waits for <see cref="WhenStopRequested"/>) and ends in its own way, finishing a volley or fading
    /// out first; a task that never looks goes on. <see cref="Stop"/> is the stop that does not ask. Tasks that belong to this one are
    /// not asked; they end when it ends. A repeating tween finishes the round it is on and ends.
    /// <code>
    /// attack.RequestStop();
    /// yield return Wait.Until(() => attack.IsDone);
    /// </code>
    /// </summary>
    public void RequestStop() => _task.RequestStop();

    /// <summary>
    /// True once <see cref="RequestStop"/> was called (it stays true); for a branch of <c>Wait.All</c> or <c>Wait.Any</c>, also once the
    /// task it is part of was asked. Inside the task:
    /// <c>TaskHandle self = TaskHandle.Current; while (!self.StopRequested) { ... }</c>.
    /// </summary>
    public bool StopRequested => _task.StopRequested;

    /// <summary>
    /// A wait that ends once the task is asked to stop, or has ended: <c>await Wait.Any(Wait.Frames(30), self.WhenStopRequested);</c>
    /// sleeps until the next shot or the request, whichever comes first.
    /// </summary>
    public Yield WhenStopRequested => Wait.Until(() => _task.StopRequested || _task.IsDone);

    /// <summary>The same as <see cref="IsDone"/>: as an owner, a task is gone once it has ended.</summary>
    bool ITaskOwner.IsDeleted => _task.IsDone;

    /// <summary>
    /// True once the task has ended: it ran to its end, was stopped, or threw. To wait for it:
    /// <c>yield return Wait.Until(() => handle.IsDone);</c>
    /// </summary>
    public bool IsDone => _task.IsDone;

    /// <summary>
    /// Ends the task, running its pending <c>using</c> and <c>finally</c> blocks. Another task is ended at once and never runs again. A
    /// task that stops itself goes on to its next <c>yield</c> and ends there. Does nothing if the task has already ended. Tasks it
    /// added with <c>AddTask</c> are tasks of their own and carry on, unless they belong to it (<c>owner: TaskHandle.Current</c>).
    /// </summary>
    public void Stop() => _task.Stop();
}
