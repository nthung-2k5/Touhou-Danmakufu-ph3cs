using System.Numerics;

namespace Danmakufu.Host;

// The tweens of the properties of drawn objects and of the looks of stage objects (see Tween)

public abstract partial class DanmakufuObject
{
    private Tween<T> TweenOf<T>(string property, Func<T> read, Action<T> write, T to, int frames, Easing? ease,
        Func<T, T, float, T> lerp) where T : struct =>
        Tween.Of(this, Tween.DrawnKind, Handle, property, read, write, to, frames, ease, lerp);

    /// <summary>
    /// A tween of <see cref="Alpha"/> to <paramref name="to"/> over <paramref name="frames"/> frames (each step rounded):
    /// <c>yield return title.TweenAlpha(0, 30);</c> fades it out. It belongs to the object (see <see cref="Tween"/>).
    /// </summary>
    /// <param name="to">The opacity to reach, 0 to 255.</param>
    /// <param name="frames">How many frames it takes.</param>
    /// <param name="ease">The curve; <see cref="Ease.Linear"/> if left out.</param>
    public Tween<int> TweenAlpha(int to, int frames, Easing? ease = null) =>
        TweenOf(nameof(Alpha), () => Alpha, v => Alpha = v, to, frames, ease, Tween.Lerp);

    /// <summary>A tween of <see cref="Color"/> (each part rounded): <c>yield return sprite.TweenColor(Rgb.Red, 20);</c></summary>
    /// <param name="to">The colour to reach.</param>
    /// <param name="frames">How many frames it takes.</param>
    /// <param name="ease">The curve; <see cref="Ease.Linear"/> if left out.</param>
    public Tween<Rgb> TweenColor(Rgb to, int frames, Easing? ease = null) =>
        TweenOf(nameof(Color), () => Color, v => Color = v, to, frames, ease, Tween.Lerp);

    /// <summary>A tween of <see cref="Scale"/>: <c>yield return sprite.TweenScale(new(2, 2, 1), 30, Ease.OutBack);</c></summary>
    /// <param name="to">The size factor to reach along each axis.</param>
    /// <param name="frames">How many frames it takes.</param>
    /// <param name="ease">The curve; <see cref="Ease.Linear"/> if left out.</param>
    public Tween<Vector3> TweenScale(Vector3 to, int frames, Easing? ease = null) =>
        TweenOf(nameof(Scale), () => Scale, v => Scale = v, to, frames, ease, Tween.Lerp);

    /// <summary>A tween of <see cref="Position"/>: <c>yield return sprite.TweenPosition(new(192, 100, 0), 60, Ease.InOutSine);</c></summary>
    /// <param name="to">Where to go.</param>
    /// <param name="frames">How many frames it takes.</param>
    /// <param name="ease">The curve; <see cref="Ease.Linear"/> if left out.</param>
    public Tween<Vector3> TweenPosition(Vector3 to, int frames, Easing? ease = null) =>
        TweenOf(nameof(Position), () => Position, v => Position = v, to, frames, ease, Tween.Lerp);

    /// <summary>
    /// A tween of <see cref="Angle"/>, all three axes, in degrees. It turns the plain way from the start to <paramref name="to"/>: from 350
    /// to 10 is 340 degrees backwards, not 20 forwards (go to 370 for that).
    /// </summary>
    /// <param name="to">The angles to reach, in degrees.</param>
    /// <param name="frames">How many frames it takes.</param>
    /// <param name="ease">The curve; <see cref="Ease.Linear"/> if left out.</param>
    public Tween<Vector3> TweenAngle(Vector3 to, int frames, Easing? ease = null) =>
        TweenOf(nameof(Angle), () => Angle, v => Angle = v, to, frames, ease, Tween.Lerp);

    /// <summary>A tween of <see cref="AngleZ"/>, in degrees (a 2D object's turn on screen): <c>yield return icon.TweenAngleZ(360, 60);</c></summary>
    /// <param name="to">The angle to reach, in degrees.</param>
    /// <param name="frames">How many frames it takes.</param>
    /// <param name="ease">The curve; <see cref="Ease.Linear"/> if left out.</param>
    public Tween<float> TweenAngleZ(float to, int frames, Easing? ease = null) =>
        TweenOf(nameof(AngleZ), () => AngleZ, v => AngleZ = v, to, frames, ease, Tween.Lerp);

    /// <summary>A tween of <see cref="DrawOrder"/>: the object passes the others of its layer on the way.</summary>
    /// <param name="to">The draw order to reach.</param>
    /// <param name="frames">How many frames it takes.</param>
    /// <param name="ease">The curve; <see cref="Ease.Linear"/> if left out.</param>
    public Tween<double> TweenDrawOrder(double to, int frames, Easing? ease = null) =>
        TweenOf(nameof(DrawOrder), () => DrawOrder, v => DrawOrder = v, to, frames, ease, Tween.Lerp);
}

public sealed partial class Text
{
    /// <summary>A tween of <see cref="FontColorTop"/> (each part rounded).</summary>
    /// <param name="to">The colour to reach.</param>
    /// <param name="frames">How many frames it takes.</param>
    /// <param name="ease">The curve; <see cref="Ease.Linear"/> if left out.</param>
    public Tween<Rgb> TweenFontColorTop(Rgb to, int frames, Easing? ease = null) =>
        Tween.Of(this, Tween.DrawnKind, Handle, nameof(FontColorTop), () => FontColorTop, v => FontColorTop = v, to, frames, ease, Tween.Lerp);

    /// <summary>A tween of <see cref="FontColorBottom"/> (each part rounded).</summary>
    /// <param name="to">The colour to reach.</param>
    /// <param name="frames">How many frames it takes.</param>
    /// <param name="ease">The curve; <see cref="Ease.Linear"/> if left out.</param>
    public Tween<Rgb> TweenFontColorBottom(Rgb to, int frames, Easing? ease = null) =>
        Tween.Of(this, Tween.DrawnKind, Handle, nameof(FontColorBottom), () => FontColorBottom, v => FontColorBottom = v, to, frames, ease,
            Tween.Lerp);
}

public abstract partial class StgObject
{
    /// <summary>What <see cref="SetAlpha"/>, <see cref="SetColor"/>, SetScale and <see cref="SetAngleZ"/> left: alpha, r, g, b, scale x, y, angle.</summary>
    private unsafe (int Alpha, Rgb Color, Vector2 Scale, float AngleZ) Looks()
    {
        double* looks = stackalloc double[7];
        if (Stg_Object_GetLooks(Handle, looks) == 0) return (255, new Rgb(255), Vector2.One, 0);
        return ((int)looks[0], new Rgb((byte)looks[1], (byte)looks[2], (byte)looks[3]), new Vector2((float)looks[4], (float)looks[5]),
            (float)looks[6]);
    }

    private Tween<T> TweenOf<T>(string property, Func<T> read, Action<T> write, T to, int frames, Easing? ease,
        Func<T, T, float, T> lerp) where T : struct =>
        Tween.Of(this, Tween.StageKind, Handle, property, read, write, to, frames, ease, lerp);

    /// <summary>
    /// A tween of the opacity <see cref="SetAlpha"/> sets, to <paramref name="to"/> over <paramref name="frames"/> frames (each step
    /// rounded): <c>yield return Boss.TweenAlpha(128, 30);</c>. It belongs to the object (see <see cref="Tween"/>). Stage objects move by
    /// <c>MoveTo</c> and <c>Move</c>, not by tweens.
    /// </summary>
    /// <param name="to">The opacity to reach, 0 to 255.</param>
    /// <param name="frames">How many frames it takes.</param>
    /// <param name="ease">The curve; <see cref="Ease.Linear"/> if left out.</param>
    public Tween<int> TweenAlpha(int to, int frames, Easing? ease = null) =>
        TweenOf("Alpha", () => Looks().Alpha, SetAlpha, to, frames, ease, Tween.Lerp);

    /// <summary>A tween of the colour <see cref="SetColor"/> sets (each part rounded).</summary>
    /// <param name="to">The colour to reach.</param>
    /// <param name="frames">How many frames it takes.</param>
    /// <param name="ease">The curve; <see cref="Ease.Linear"/> if left out.</param>
    public Tween<Rgb> TweenColor(Rgb to, int frames, Easing? ease = null) =>
        TweenOf("Color", () => Looks().Color, SetColor, to, frames, ease, Tween.Lerp);

    /// <summary>A tween of the size SetScale sets, along x and y.</summary>
    /// <param name="to">The size factors to reach.</param>
    /// <param name="frames">How many frames it takes.</param>
    /// <param name="ease">The curve; <see cref="Ease.Linear"/> if left out.</param>
    public Tween<Vector2> TweenScale(Vector2 to, int frames, Easing? ease = null) =>
        TweenOf("Scale", () => Looks().Scale, v => SetScale(v.X, v.Y), to, frames, ease, Tween.Lerp);

    /// <summary>A tween of the size SetScale sets, the same along x and y.</summary>
    /// <param name="to">The size factor to reach.</param>
    /// <param name="frames">How many frames it takes.</param>
    /// <param name="ease">The curve; <see cref="Ease.Linear"/> if left out.</param>
    public Tween<Vector2> TweenScale(float to, int frames, Easing? ease = null) => TweenScale(new Vector2(to), frames, ease);

    /// <summary>A tween of the picture's turn <see cref="SetAngleZ"/> sets, in degrees (not the heading).</summary>
    /// <param name="to">The angle to reach, in degrees.</param>
    /// <param name="frames">How many frames it takes.</param>
    /// <param name="ease">The curve; <see cref="Ease.Linear"/> if left out.</param>
    public Tween<float> TweenAngleZ(float to, int frames, Easing? ease = null) =>
        TweenOf("AngleZ", () => Looks().AngleZ, SetAngleZ, to, frames, ease, Tween.Lerp);
}
