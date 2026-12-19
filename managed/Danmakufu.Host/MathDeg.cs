using System.Numerics;

namespace Danmakufu.Host;

/// <summary>
/// Trigonometry in degrees, on <see cref="float"/>: what the engine itself works in (<c>Position</c>, <c>AngleZ</c>, speeds), so
/// there is nothing to cast. Like the old script language's <c>sin</c>/<c>cos</c>/<c>atan2</c>, angles are degrees and a full
/// turn is 360. <c>MathDeg.Cos(90)</c> is exactly 0 and <c>MathDeg.Sin(180)</c> exactly 0 (they are computed in half-turns, not
/// through an inexact radian value).
/// <code>
/// sprite.Position = new Vector3(cx + MathDeg.Cos(angle) * radius, cy + MathDeg.Sin(angle) * radius, 0);
/// float toPlayer = MathDeg.Atan2(player.Y - Boss.Y, player.X - Boss.X);
/// </code>
/// <see cref="Deg"/> is the same on <see cref="double"/>, for code that wants the old language's exact precision.
/// </summary>
public static class MathDeg
{
    private const float ToRad = MathF.PI / 180f;
    private const float ToDeg = 180f / MathF.PI;

    /// <summary>The sine of an angle in degrees.</summary>
    public static float Sin(float degrees) => float.SinPi(degrees / 180f);

    /// <summary>The cosine of an angle in degrees.</summary>
    public static float Cos(float degrees) => float.CosPi(degrees / 180f);

    /// <summary>The tangent of an angle in degrees.</summary>
    public static float Tan(float degrees) => float.TanPi(degrees / 180f);

    /// <summary>Sine and cosine of the same angle, for placing something on a circle: <c>var (s, c) = MathDeg.SinCos(a);</c></summary>
    public static (float Sin, float Cos) SinCos(float degrees) => float.SinCosPi(degrees / 180f);

    /// <summary>The angle, in degrees (-90 to 90), whose sine is <paramref name="value"/>; NaN outside -1..1.</summary>
    public static float Asin(float value) => float.AsinPi(value) * 180f;

    /// <summary>The angle, in degrees (0 to 180), whose cosine is <paramref name="value"/>; NaN outside -1..1.</summary>
    public static float Acos(float value) => float.AcosPi(value) * 180f;

    /// <summary>The angle, in degrees (-90 to 90), whose tangent is <paramref name="value"/>.</summary>
    public static float Atan(float value) => float.AtanPi(value) * 180f;

    /// <summary>The direction of the point (<paramref name="x"/>, <paramref name="y"/>) in degrees, -180 to 180: 0 is +x, 90 is +y (down the screen).</summary>
    public static float Atan2(float y, float x) => float.Atan2Pi(y, x) * 180f;

    /// <summary>
    /// The unit vector pointing at <paramref name="degrees"/>: (cos, sin), length 1. 0 is +x (right), 90 is +y (down the screen), as for
    /// headings everywhere in the engine. Quarter turns are exact: <c>Direction(90)</c> is (0, 1).
    /// <code>Vector2 step = MathDeg.Direction(angle) * speed;</code>
    /// </summary>
    /// <param name="degrees">The heading, in degrees.</param>
    public static Vector2 Direction(float degrees)
    {
        (float sin, float cos) = float.SinCosPi(degrees / 180f);
        return new Vector2(cos, sin);
    }

    /// <summary>The vector <paramref name="length"/> long pointing at <paramref name="degrees"/>: <c>center + MathDeg.Direction(a, radius)</c> is on a circle.</summary>
    /// <param name="degrees">The heading, in degrees.</param>
    /// <param name="length">How long the vector is.</param>
    public static Vector2 Direction(float degrees, float length) => Direction(degrees) * length;

    /// <summary>
    /// The heading of a vector in degrees, -180 to 180, the reverse of <see cref="Direction(float)"/>: <c>MathDeg.Angle(target - from)</c>
    /// aims at the target. 0 for the zero vector.
    /// </summary>
    /// <param name="vector">Any vector; its length does not matter.</param>
    public static float Angle(Vector2 vector) => Atan2(vector.Y, vector.X);

    /// <summary>Degrees to radians, for an API that wants them.</summary>
    public static float ToRadians(float degrees) => degrees * ToRad;

    /// <summary>Radians to degrees.</summary>
    public static float ToDegrees(float radians) => radians * ToDeg;
}
