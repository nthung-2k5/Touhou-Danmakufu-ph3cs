using System.Collections;
using System.Numerics;

namespace Danmakufu;

/// <summary>
/// Tweens: a value changes from where it is to a target over a number of frames, along an easing curve (<see cref="Ease"/>). A tween
/// is a routine, so it runs the way every routine does:
/// <code>
/// yield return title.TweenAlpha(0, 30, Ease.OutCubic);                    // in this task: carries on once it is done
/// title.TweenScale(new(2, 2), 30).Delay(10).Start();                        // a task of its own, alongside (it belongs to title)
/// yield return Wait.All(title.TweenAlpha(0, 30), title.TweenPosition(new(0, 40), 30));
/// TaskHandle music = Tween.Value(0f, 1f, 60, v => volume = v, Ease.InOutSine).Start();
/// yield return Boss.TweenAlpha(128, 30);                                    // a stage object's looks
/// </code>
/// Over <c>frames</c> frames the value is <c>from + (to - from) * ease(k / frames)</c> for k = 1 .. frames, exactly the target on the
/// last one. The first step is made when the tween starts running: at once, whether yielded or added as a task of its own from a task
/// (as every task). A yielded tween carries on its task in the frame the target is set. 0 frames or fewer set the target at once.
/// <para>
/// The start is read when the tween starts (<see cref="Tween{T}.From"/> gives another), so a tween started while another runs carries
/// on smoothly. A newer tween of the same property of the same object takes it over: the older one stops changing it. A tween of an
/// object ends when the object is deleted. Stopping a tween leaves the value where it is. A repeating tween whose task is asked to stop
/// (<see cref="TaskHandle.RequestStop"/>) finishes the round it is on and ends. Luau's <c>@std/draw/tween</c> does the same, frame for frame.
/// </para>
/// </summary>
public static class Tween
{
    /// <summary>
    /// Calls <paramref name="setter"/> with a value going from <paramref name="from"/> to <paramref name="to"/> over
    /// <paramref name="frames"/> frames: <c>yield return Tween.Value(0f, 1f, 60, v => volume = v);</c>
    /// </summary>
    /// <param name="from">Where it starts.</param>
    /// <param name="to">Where it ends.</param>
    /// <param name="frames">How many frames it takes.</param>
    /// <param name="setter">What is given each value.</param>
    /// <param name="ease">The curve; <see cref="Ease.Linear"/> if left out.</param>
    public static Tween<float> Value(float from, float to, int frames, Action<float> setter, Easing? ease = null) =>
        new(setter, to, frames, ease, Lerp) { Start0 = from };

    /// <inheritdoc cref="Value(float, float, int, Action{float}, Easing?)"/>
    public static Tween<double> Value(double from, double to, int frames, Action<double> setter, Easing? ease = null) =>
        new(setter, to, frames, ease, Lerp) { Start0 = from };

    /// <summary>A whole number going from <paramref name="from"/> to <paramref name="to"/>: each step rounded (half to even).</summary>
    /// <inheritdoc cref="Value(float, float, int, Action{float}, Easing?)"/>
    public static Tween<int> Value(int from, int to, int frames, Action<int> setter, Easing? ease = null) =>
        new(setter, to, frames, ease, Lerp) { Start0 = from };

    /// <inheritdoc cref="Value(float, float, int, Action{float}, Easing?)"/>
    public static Tween<Vector2> Value(Vector2 from, Vector2 to, int frames, Action<Vector2> setter, Easing? ease = null) =>
        new(setter, to, frames, ease, Lerp) { Start0 = from };

    /// <inheritdoc cref="Value(float, float, int, Action{float}, Easing?)"/>
    public static Tween<Vector3> Value(Vector3 from, Vector3 to, int frames, Action<Vector3> setter, Easing? ease = null) =>
        new(setter, to, frames, ease, Lerp) { Start0 = from };

    /// <inheritdoc cref="Value(float, float, int, Action{float}, Easing?)"/>
    public static Tween<Vector4> Value(Vector4 from, Vector4 to, int frames, Action<Vector4> setter, Easing? ease = null) =>
        new(setter, to, frames, ease, Lerp) { Start0 = from };

    /// <summary>A colour going from <paramref name="from"/> to <paramref name="to"/>: each part rounded and held to 0 to 255.</summary>
    /// <inheritdoc cref="Value(float, float, int, Action{float}, Easing?)"/>
    public static Tween<Rgb> Value(Rgb from, Rgb to, int frames, Action<Rgb> setter, Easing? ease = null) =>
        new(setter, to, frames, ease, Lerp) { Start0 = from };

    /// <inheritdoc cref="Value(Rgb, Rgb, int, Action{Rgb}, Easing?)"/>
    public static Tween<Rgba> Value(Rgba from, Rgba to, int frames, Action<Rgba> setter, Easing? ease = null) =>
        new(setter, to, frames, ease, Lerp) { Start0 = from };

    /// <inheritdoc cref="Value(float, float, int, Action{float}, Easing?)"/>
    public static Tween<RectF> Value(RectF from, RectF to, int frames, Action<RectF> setter, Easing? ease = null) =>
        new(setter, to, frames, ease, Lerp) { Start0 = from };

    // ---- blending: t may be below 0 or above 1 (Back, Elastic); colours are rounded and held to bytes

    internal static float Lerp(float a, float b, float t) => a + (b - a) * t;
    internal static double Lerp(double a, double b, float t) => a + (b - a) * t;
    internal static int Lerp(int a, int b, float t) => (int)MathF.Round(a + (b - a) * t); // MathF.Round: half to even
    internal static Vector2 Lerp(Vector2 a, Vector2 b, float t) => a + (b - a) * t;
    internal static Vector3 Lerp(Vector3 a, Vector3 b, float t) => a + (b - a) * t;
    internal static Vector4 Lerp(Vector4 a, Vector4 b, float t) => a + (b - a) * t;
    internal static Rgb Lerp(Rgb a, Rgb b, float t) => new(Mix(a.R, b.R, t), Mix(a.G, b.G, t), Mix(a.B, b.B, t));
    internal static Rgba Lerp(Rgba a, Rgba b, float t) => new(Mix(a.R, b.R, t), Mix(a.G, b.G, t), Mix(a.B, b.B, t), Mix(a.A, b.A, t));

    internal static RectF Lerp(RectF a, RectF b, float t) =>
        new(Lerp(a.X, b.X, t), Lerp(a.Y, b.Y, t), Lerp(a.Width, b.Width, t), Lerp(a.Height, b.Height, t));

    private static byte Mix(byte a, byte b, float t) => Rgb.ToByte(a + (b - a) * t);

    // ---- who changes what: a newer tween of a property of an object takes it over

    /// <summary>The tween that changes each (object, property) now; per thread, as the tasks that run tweens are.</summary>
    [ThreadStatic] private static Dictionary<(object Kind, int Handle, string Property), object>? s_claims;

    internal static void Claim((object, int, string) key, object token) => (s_claims ??= [])[key] = token;

    internal static bool Holds((object, int, string) key, object token) =>
        s_claims is not null && s_claims.TryGetValue(key, out object? holder) && ReferenceEquals(holder, token);

    internal static void Release((object, int, string) key, object token)
    {
        if (Holds(key, token)) s_claims!.Remove(key);
    }

    /// <summary>The kinds of object, as the first part of a claim (a drawn object and a stage object can share a number).</summary>
    internal static readonly object DrawnKind = new(), StageKind = new();

    /// <summary>A tween of a property of an object: read at the start, owned by the object, taken over by a newer one of the same.</summary>
    internal static Tween<T> Of<T>(ITaskOwner target, object kind, int handle, string property, Func<T> read, Action<T> write, T to,
        int frames, Easing? ease, Func<T, T, float, T> lerp) where T : struct =>
        new(write, to, frames, ease, lerp) { Read = read, Target = target, Key = (kind, handle, property) };
}

/// <summary>
/// A tween of a <typeparamref name="T"/> (see <see cref="Tween"/>): a routine to <c>yield return</c>, pass to <c>AddTask</c> or
/// <see cref="Wait.All"/>, or <see cref="Start"/>. <see cref="Delay"/>, <see cref="Repeat"/>, <see cref="Yoyo"/> and <see cref="From"/>
/// give a new tween and leave this one as it is. Each run reads its start afresh, so one tween can be run again.
/// </summary>
/// <typeparam name="T">What changes: a number, vector, colour or rectangle.</typeparam>
public sealed class Tween<T> : IEnumerable<Yield> where T : struct
{
    private readonly Action<T> _setter;
    private readonly T _to;
    private readonly int _frames;
    private readonly Easing _ease;
    private readonly Func<T, T, float, T> _lerp;

    private int _delay;
    private int _repeats;
    private bool _yoyo;

    internal Tween(Action<T> setter, T to, int frames, Easing? ease, Func<T, T, float, T> lerp)
    {
        ArgumentNullException.ThrowIfNull(setter);
        _setter = setter;
        _to = to;
        _frames = frames;
        _ease = ease ?? Ease.Linear;
        _lerp = lerp;
    }

    /// <summary>The fixed start (a value tween's, or <see cref="From"/>'s); null: read it when the tween starts.</summary>
    internal T? Start0 { get; init; }

    /// <summary>How to read the start when there is no fixed one.</summary>
    internal Func<T>? Read { get; init; }

    /// <summary>The object the tween belongs to: it ends when that is deleted, and <see cref="Start"/> adds it as that object's task.</summary>
    internal ITaskOwner? Target { get; init; }

    /// <summary>The (object, property) it claims, so that a newer tween of the same can take it over; null for a value tween.</summary>
    internal (object Kind, int Handle, string Property)? Key { get; init; }

    private Tween<T> Copy(T? start = null) => new(_setter, _to, _frames, _ease, _lerp)
    {
        Start0 = start ?? Start0, Read = Read, Target = Target, Key = Key, _delay = _delay, _repeats = _repeats, _yoyo = _yoyo,
    };

    /// <summary>The same tween, waiting <paramref name="frames"/> frames before its first step.</summary>
    /// <param name="frames">Frames to wait.</param>
    public Tween<T> Delay(int frames)
    {
        Tween<T> copy = Copy();
        copy._delay = frames;
        return copy;
    }

    /// <summary>The same tween, played <paramref name="times"/> more times after the first (-1: for ever, until it is stopped).</summary>
    /// <param name="times">How many more times; -1 for ever.</param>
    public Tween<T> Repeat(int times)
    {
        Tween<T> copy = Copy();
        copy._repeats = times;
        return copy;
    }

    /// <summary>The same tween, played backwards every other time (with <see cref="Repeat"/>: there and back).</summary>
    public Tween<T> Yoyo()
    {
        Tween<T> copy = Copy();
        copy._yoyo = true;
        return copy;
    }

    /// <summary>The same tween, starting from <paramref name="start"/> instead of the value there is when it starts.</summary>
    /// <param name="start">Where to start.</param>
    public Tween<T> From(T start) => Copy(start);

    /// <summary>
    /// Runs the tween as a task of its own in the scheduler of the task running now: its first step is made at once, before this returns. A tween of an object belongs
    /// to that object; a value tween belongs to <paramref name="owner"/>, or else to what the running task belongs to. Returns the
    /// task: <see cref="TaskHandle.Stop"/> leaves the value where it is. Throws outside a task.
    /// </summary>
    /// <param name="owner">For a value tween: the object it belongs to.</param>
    /// <exception cref="InvalidOperationException">No task is running.</exception>
    public TaskHandle Start(ITaskOwner? owner = null)
    {
        TaskManager tasks = TaskManager.Current ??
            throw new InvalidOperationException("A tween can only be started inside a task (or yield return it, or pass it to AddTask)");
        return tasks.Add(this, Target ?? owner);
    }

    /// <summary>The routine: the frames of the tween.</summary>
    public IEnumerator<Yield> GetEnumerator()
    {
        if (_delay > 0) yield return Wait.Frames(_delay);
        if (Gone) yield break;

        T from = Start0 ?? (Read ?? throw new InvalidOperationException("This tween has no start")).Invoke();
        object token = new();
        if (Key is { } key) Tween.Claim(key, token);
        try
        {
            int steps = Math.Max(_frames, 1);
            for (int played = 0; ; played++)
            {
                bool backwards = _yoyo && played % 2 == 1;
                for (int k = 1; k <= steps; k++)
                {
                    if (k > 1)
                    {
                        yield return Wait.Frame;
                        if (Gone) yield break;
                    }
                    if (Key is { } held && !Tween.Holds(held, token)) yield break; // a newer tween took it over

                    int step = backwards ? steps - k : k;
                    T value;
                    if (_frames <= 0) value = backwards ? from : _to;
                    else if (step == 0) value = from;
                    else if (step == _frames) value = _to;
                    else value = _lerp(from, _to, _ease((float)step / _frames));
                    _setter(value);
                }

                if (_repeats >= 0 && played >= _repeats) yield break;
                if (TaskManager.Running is { StopRequested: true }) yield break; // asked to stop: this round was the last
                yield return Wait.Frame;
                if (Gone) yield break;
            }
        }
        finally
        {
            if (Key is { } claimed) Tween.Release(claimed, token);
        }
    }

    IEnumerator IEnumerable.GetEnumerator() => GetEnumerator();

    private bool Gone => Target is { IsDeleted: true };
}
