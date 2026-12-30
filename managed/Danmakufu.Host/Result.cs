namespace Danmakufu.Host;

/// <summary>
/// Where a routine leaves its answer, since an iterator cannot return one. The caller makes it, hands it to the routine, and reads it
/// when the routine has ended:
/// <code>
/// var choice = new Result&lt;int&gt;();
/// yield return Menu(choice);          // the routine calls choice.Set(2)
/// if (choice.Value == 2) CloseScript();
/// </code>
/// Use a new one for each call: an old one still holds the previous answer.
/// </summary>
public sealed class Result<T>
{
    private T _value = default!;

    /// <summary>True once <see cref="Set"/> has been called. A routine that was stopped early may never have.</summary>
    public bool HasValue { get; private set; }

    /// <summary>The answer. Throws an <see cref="InvalidOperationException"/> if there is none, rather than giving a made-up default.</summary>
    /// <exception cref="InvalidOperationException">No result was set.</exception>
    public T Value => HasValue ? _value : throw new InvalidOperationException($"No result was set (Result<{typeof(T).Name}>).");

    /// <summary>The answer, or <paramref name="fallback"/> if there is none.</summary>
    public T ValueOr(T fallback) => HasValue ? _value : fallback;

    /// <summary>The routine's side: leaves the answer. A later call replaces it.</summary>
    public void Set(T value)
    {
        _value = value;
        HasValue = true;
    }
}
