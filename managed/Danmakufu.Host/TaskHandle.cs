namespace Danmakufu.Host;

/// <summary>
/// A task started with <see cref="DanmakufuScript.AddTask"/> (or <see cref="TaskManager.Add"/>): ask whether it has ended, or stop it
/// without stopping the whole script.
/// <code>
/// TaskHandle aim = AddTask(AimAtPlayer());
/// yield return Wait.Frames(120);
/// aim.Stop();
/// </code>
/// </summary>
public sealed class TaskHandle
{
    private readonly TaskManager.Routine _task;

    internal TaskHandle(TaskManager.Routine task) => _task = task;

    /// <summary>
    /// True once the task has ended: it ran to its end, was stopped, or threw. To wait for it:
    /// <c>yield return Wait.Until(() => handle.IsDone);</c>
    /// </summary>
    public bool IsDone => _task.IsDone;

    /// <summary>
    /// Ends the task, running its pending <c>using</c> and <c>finally</c> blocks. Another task is ended at once and never runs again. A
    /// task that stops itself goes on to its next <c>yield</c> and ends there. Does nothing if the task has already ended. Tasks it
    /// added with <c>AddTask</c> are tasks of their own and carry on.
    /// </summary>
    public void Stop() => _task.Stop();
}
