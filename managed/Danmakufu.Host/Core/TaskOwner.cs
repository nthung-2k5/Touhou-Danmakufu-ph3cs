namespace Danmakufu.Host;

/// <summary>
/// Owners made from something else than an object (see <see cref="ITaskOwner"/>):
/// <code>
/// AddTask(Phase1(), owner: TaskOwner.Until(() => Boss.Life &lt; 1000));   // ends once the boss is down to 1000
/// AddTask(Popup(), owner: TaskOwner.None);                               // belongs to nothing, whoever starts it
/// </code>
/// </summary>
public static class TaskOwner
{
    /// <summary>
    /// Nothing: a task added with it belongs to nothing even when the task adding it belongs to something, so it runs until it finishes,
    /// is stopped or the script ends. Without an owner a task takes the owner of the task that adds it (a helper of a boss's attack ends
    /// with the boss); this is the way out, for one that should outlive whoever started it, such as a score popup after an enemy dies.
    /// It is an owner that is never gone, so the tasks it adds in turn (taking it as theirs) belong to nothing either. Connecting a signal
    /// listener with it is the same as with no owner.
    /// </summary>
    public static ITaskOwner None { get; } = new Nobody();

    private sealed class Nobody : ITaskOwner
    {
        public bool IsDeleted => false;
    }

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
