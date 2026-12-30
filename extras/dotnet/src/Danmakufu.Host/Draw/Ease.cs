namespace Danmakufu;

/// <summary>
/// An easing curve: <paramref name="t"/> goes from 0 (the start) to 1 (the end), the result is how far along the change is. Every curve
/// of <see cref="Ease"/> gives 0 at 0 and 1 at 1; any method or lambda of this shape is a curve too: <c>t => t * t</c>.
/// </summary>
/// <param name="t">The fraction of the time gone, 0 to 1.</param>
public delegate float Easing(float t);

/// <summary>
/// Easing curves, for tweens (<see cref="Tween"/>) and anything that blends by a fraction:
/// <code>
/// yield return title.TweenAlpha(0, 30, Ease.OutCubic);
/// float x = startX + (endX - startX) * Ease.InOutSine(frame / 60f);
/// </code>
/// <c>In</c> curves start slowly, <c>Out</c> curves end slowly, <c>InOut</c> do both. Back and Elastic go past 0 and 1 on the way.
/// <see cref="From"/> gives the curve of a <see cref="LerpType"/> (those of <c>MoveTo</c>).
/// The same curves, by the same names, are Luau's <c>@std/draw/ease</c>.
/// </summary>
public static class Ease
{
    private const float Back = 1.70158f;

    /// <summary>No bending: the same speed all the way (<see cref="LerpType.Linear"/>).</summary>
    public static readonly Easing Linear = t => t;

    /// <summary>Speeds up, then slows down (<see cref="LerpType.Smooth"/>).</summary>
    public static readonly Easing Smooth = t => t * t * (3 - 2 * t);

    /// <summary>Like <see cref="Smooth"/>, gentler at both ends (<see cref="LerpType.Smoother"/>).</summary>
    public static readonly Easing Smoother = t => t * t * t * (t * (t * 6 - 15) + 10);

    /// <summary>t squared: starts slow (<see cref="LerpType.Accelerate"/>).</summary>
    public static readonly Easing InQuad = t => t * t;

    /// <summary>Ends slow (<see cref="LerpType.Decelerate"/>).</summary>
    public static readonly Easing OutQuad = Out(InQuad);

    /// <summary>Slow at both ends.</summary>
    public static readonly Easing InOutQuad = InOut(InQuad);

    /// <summary>t cubed: starts slower than <see cref="InQuad"/> (<see cref="LerpType.CubicIn"/>).</summary>
    public static readonly Easing InCubic = t => t * t * t;

    /// <summary>Ends slower than <see cref="OutQuad"/> (<see cref="LerpType.CubicOut"/>).</summary>
    public static readonly Easing OutCubic = Out(InCubic);

    /// <summary>Slow at both ends, more than <see cref="InOutQuad"/>.</summary>
    public static readonly Easing InOutCubic = InOut(InCubic);

    /// <summary>t to the fourth.</summary>
    public static readonly Easing InQuart = t => t * t * t * t;

    /// <summary>The quart curve turned around: ends very slow.</summary>
    public static readonly Easing OutQuart = Out(InQuart);

    /// <summary>Quart at both ends.</summary>
    public static readonly Easing InOutQuart = InOut(InQuart);

    /// <summary>t to the fifth.</summary>
    public static readonly Easing InQuint = t => t * t * t * t * t;

    /// <summary>The quint curve turned around.</summary>
    public static readonly Easing OutQuint = Out(InQuint);

    /// <summary>Quint at both ends.</summary>
    public static readonly Easing InOutQuint = InOut(InQuint);

    /// <summary>A quarter of a cosine wave: starts gently (<see cref="LerpType.SineIn"/>).</summary>
    public static readonly Easing InSine = t => 1 - MathF.Cos(t * MathF.PI / 2);

    /// <summary>Ends gently (<see cref="LerpType.SineOut"/>).</summary>
    public static readonly Easing OutSine = t => MathF.Sin(t * MathF.PI / 2);

    /// <summary>Gentle at both ends.</summary>
    public static readonly Easing InOutSine = InOut(InSine);

    /// <summary>Almost still at first, then very fast.</summary>
    public static readonly Easing InExpo = t => t <= 0 ? 0 : MathF.Pow(2, 10 * t - 10);

    /// <summary>Very fast, then almost still.</summary>
    public static readonly Easing OutExpo = Out(InExpo);

    /// <summary>Almost still at both ends.</summary>
    public static readonly Easing InOutExpo = InOut(InExpo);

    /// <summary>A quarter circle: starts slow, ends steep.</summary>
    public static readonly Easing InCirc = t => 1 - MathF.Sqrt(MathF.Max(0, 1 - t * t));

    /// <summary>Starts steep, ends slow.</summary>
    public static readonly Easing OutCirc = Out(InCirc);

    /// <summary>Circular at both ends.</summary>
    public static readonly Easing InOutCirc = InOut(InCirc);

    /// <summary>Pulls back a little before it goes (below 0 at first).</summary>
    public static readonly Easing InBack = t => (Back + 1) * t * t * t - Back * t * t;

    /// <summary>Goes a little past the end, then settles back (above 1 near the end).</summary>
    public static readonly Easing OutBack = Out(InBack);

    /// <summary>Pulls back, then goes past and settles.</summary>
    public static readonly Easing InOutBack = InOut(InBack);

    /// <summary>A spring wound up before it lets go (swings around 0).</summary>
    public static readonly Easing InElastic = t =>
        t <= 0 ? 0 : t >= 1 ? 1 : -MathF.Pow(2, 10 * t - 10) * MathF.Sin((10 * t - 10.75f) * (2 * MathF.PI / 3));

    /// <summary>A spring that overshoots and settles at the end (swings around 1).</summary>
    public static readonly Easing OutElastic = Out(InElastic);

    /// <summary>Wound up, then overshooting.</summary>
    public static readonly Easing InOutElastic = InOut(InElastic);

    /// <summary>Drops and bounces to rest at the end.</summary>
    public static readonly Easing OutBounce = BounceOut;

    /// <summary>Bounces before it leaves.</summary>
    public static readonly Easing InBounce = t => 1 - BounceOut(1 - t);

    /// <summary>Bounces at both ends.</summary>
    public static readonly Easing InOutBounce = InOut(InBounce);

    /// <summary>The curve of a <see cref="LerpType"/>, the one <c>MoveTo</c> uses; <see cref="Linear"/> for a value that is none.</summary>
    public static Easing From(LerpType type) => type switch
    {
        LerpType.Smooth => Smooth,
        LerpType.Smoother => Smoother,
        LerpType.Accelerate => InQuad,
        LerpType.Decelerate => OutQuad,
        LerpType.CubicIn => InCubic,
        LerpType.CubicOut => OutCubic,
        LerpType.SineIn => InSine,
        LerpType.SineOut => OutSine,
        _ => Linear,
    };

    // A family from its In curve: Out is the In curve turned around, InOut the In curve on the first half and Out on the second
    private static Easing Out(Easing inCurve) => t => 1 - inCurve(1 - t);

    private static Easing InOut(Easing inCurve) => t => t < 0.5f ? inCurve(2 * t) / 2 : 1 - inCurve(2 - 2 * t) / 2;

    private static float BounceOut(float t)
    {
        const float n = 7.5625f, d = 2.75f;
        if (t < 1 / d) return n * t * t;
        if (t < 2 / d)
        {
            t -= 1.5f / d;
            return n * t * t + 0.75f;
        }
        if (t < 2.5f / d)
        {
            t -= 2.25f / d;
            return n * t * t + 0.9375f;
        }
        t -= 2.625f / d;
        return n * t * t + 0.984375f;
    }
}
