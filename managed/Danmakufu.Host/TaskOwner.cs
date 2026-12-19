namespace Danmakufu.Host;

/// <summary>
/// Owners made from something else than an object (see <see cref="ITaskOwner"/>):
/// <code>
/// AddTask(Phase1(), owner: TaskOwner.Until(() => Boss.Life &lt; 1000));   // ends once the boss is down to 1000
/// </code>
/// </summary>
public static class TaskOwner
{
    /// <summary>
    /// An owner that is gone once <paramref name="condition"/> holds, and stays gone after that even if the condition no longer holds.
    /// It is asked once a frame for each task that belongs to it (before the task runs) and before each call of a listener that does, so
    /// a task that belongs to it ends at the wait it is in. Keep the condition cheap and free of side effects.
    /// </summary>
    /// <param name="condition">When the owner is gone.</param>
    public static ITaskOwner Until(Func<bool> condition)
    {
        ArgumentNullException.ThrowIfNull(condition);
        return new Condition(condition);
    }

    private sealed class Condition(Func<bool> condition) : ITaskOwner
    {
        private bool _gone;

        public bool IsDeleted => _gone || (_gone = condition());
    }
}
