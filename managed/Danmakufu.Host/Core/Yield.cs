namespace Danmakufu.Host;

/// <summary>Carries on with the next frame: <c>yield return Wait.Frame;</c> (the old language's <c>yield;</c>).</summary>
public sealed class NextFrame
{
    private NextFrame() { }

    /// <summary>The one value: <see cref="Wait.Frame"/> returns it.</summary>
    public static readonly NextFrame Instance = new();
}

/// <summary>Carries on <see cref="Count"/> frames from now. Zero or less does not wait at all.</summary>
/// <param name="count">How many frames to wait.</param>
public sealed class WaitFrames(int count)
{
    /// <summary>How many frames to wait.</summary>
    public int Count { get; } = count;
}

/// <summary>
/// Carries on once <see cref="Condition"/> holds: it is checked right away, then once per frame. Same as
/// <c>while (!condition()) yield return Wait.Frame;</c>.
/// </summary>
/// <param name="condition">What is checked each frame.</param>
public sealed class WaitUntil(Func<bool> condition)
{
    /// <summary>What is checked each frame.</summary>
    public Func<bool> Condition { get; } = condition;
}

/// <summary>
/// What a task hands back to its <see cref="TaskManager"/> with <c>yield return</c>: how it wants to be resumed. A union, so the
/// scheduler's <c>switch</c> over it is checked by the compiler: a new case that is not handled there does not build.
/// <list type="bullet">
/// <item><see cref="NextFrame"/>: next frame (<c>yield return Wait.Frame;</c>)</item>
/// <item><see cref="WaitFrames"/>: after n frames (<c>yield return Wait.Frames(60);</c>)</item>
/// <item><see cref="WaitUntil"/>: when a condition holds (<c>yield return Wait.Until(() => boss.IsDead);</c>)</item>
/// <item>a routine: runs it to its end as part of this task, then carries on (<c>yield return Shoot();</c>). Like calling a
/// function that itself waits.</item>
/// </list>
/// </summary>
public union Yield(NextFrame, WaitFrames, WaitUntil, IEnumerable<Yield>);

/// <summary>A wait that holds on to something from the moment it is made, not only while a task is in it.</summary>
internal interface IDroppableWait
{
    /// <summary>Nobody will wait for it (now): lets go of what it holds, unless a task is still in it.</summary>
    void Drop();
}

/// <summary>The common waits, as ready-made <see cref="Yield"/> values.</summary>
/// <example>
/// <code>
/// yield return Wait.Frame;                                  // until the next frame
/// yield return Wait.Frames(60);                             // 60 frames
/// yield return Wait.Until(() =&gt; Boss.Life &lt; 500);           // until it holds, asked once a frame
/// yield return Wait.Any(Boss.Defeated, Wait.Frames(600));   // whichever comes first
/// </code>
/// </example>
public static class Wait
{
    /// <summary>Resume next frame.</summary>
    public static Yield Frame => NextFrame.Instance;

    /// <summary>Resume <paramref name="count"/> frames from now.</summary>
    public static Yield Frames(int count) => new WaitFrames(count);

    /// <summary>Resume once <paramref name="condition"/> holds.</summary>
    public static Yield Until(Func<bool> condition) => new WaitUntil(condition);

    /// <summary>
    /// Runs the branches side by side and resumes when all of them have ended: <c>yield return Wait.All(MoveIn(), Charge());</c>.
    /// A branch is anything a task can yield, a routine or a wait. They start at once, as part of this task, and each frame run in the
    /// order given. With no branches it does not wait.
    /// </summary>
    public static Yield All(params ReadOnlySpan<Yield> branches) => TaskManager.Together(branches.ToArray(), firstWins: false, winner: null);

    /// <summary>
    /// Runs the branches side by side and resumes as soon as one of them ends; the others are stopped right then, running their
    /// <c>using</c> and <c>finally</c> blocks: <c>yield return Wait.Any(Attack(), Wait.Until(() => boss.Life &lt;= 0), Wait.Frames(600));</c>.
    /// If two would end in the same frame, the one listed first wins, and the branches after the winner do not run that frame (one
    /// that had not started never does). Pass a <see cref="Result{T}"/> first to learn which one won.
    /// </summary>
    /// <exception cref="ArgumentException">There are no branches.</exception>
    public static Yield Any(params ReadOnlySpan<Yield> branches) => FirstOf(branches, null);

    /// <summary>Like Any without it, and leaves the position of the branch that ended (0 is the first) in <paramref name="winner"/>.</summary>
    /// <exception cref="ArgumentException">There are no branches.</exception>
    public static Yield Any(Result<int> winner, params ReadOnlySpan<Yield> branches) => FirstOf(branches, winner);

    private static Yield FirstOf(ReadOnlySpan<Yield> branches, Result<int>? winner)
    {
        if (branches.IsEmpty) throw new ArgumentException("Wait.Any needs at least one branch: with none, nothing could ever end it.", nameof(branches));
        return TaskManager.Together(branches.ToArray(), firstWins: true, winner);
    }
}
