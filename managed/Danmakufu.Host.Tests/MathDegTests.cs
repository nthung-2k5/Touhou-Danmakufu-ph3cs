using Danmakufu.Host;
using Xunit;

namespace Danmakufu.Host.Tests;

public class MathDegTests
{
    private static void Near(float expected, float actual, float tolerance = 1e-5f) =>
        Assert.True(MathF.Abs(expected - actual) <= tolerance, $"expected {expected}, got {actual}");

    [Theory]
    [InlineData(0f, 0f, 1f)]
    [InlineData(90f, 1f, 0f)]
    [InlineData(180f, 0f, -1f)]
    [InlineData(270f, -1f, 0f)]
    [InlineData(360f, 0f, 1f)]
    [InlineData(-90f, -1f, 0f)]
    [InlineData(30f, 0.5f, 0.8660254f)]
    [InlineData(45f, 0.70710677f, 0.70710677f)]
    public void SinAndCosOfKnownAngles(float degrees, float sin, float cos)
    {
        Near(sin, MathDeg.Sin(degrees));
        Near(cos, MathDeg.Cos(degrees));
    }

    [Fact]
    public void QuarterTurnsAreExact()
    {
        // Not 1e-8 off, as MathF.Cos(90 * PI / 180) would be
        Assert.Equal(0f, MathDeg.Cos(90f));
        Assert.Equal(0f, MathDeg.Cos(270f));
        Assert.Equal(0f, MathDeg.Sin(180f));
        Assert.Equal(1f, MathDeg.Sin(90f));
        Assert.Equal(-1f, MathDeg.Cos(180f));
    }

    [Fact]
    public void AgreesWithTheDoubleVersion()
    {
        for (float a = -720f; a <= 720f; a += 7.3f)
        {
            Near((float)Deg.Sin(a), MathDeg.Sin(a), 1e-5f);
            Near((float)Deg.Cos(a), MathDeg.Cos(a), 1e-5f);
        }
    }

    [Theory]
    [InlineData(0f, 1f, 0f)]    // +x
    [InlineData(1f, 0f, 90f)]   // +y (down the screen)
    [InlineData(0f, -1f, 180f)]
    [InlineData(-1f, 0f, -90f)]
    [InlineData(1f, 1f, 45f)]
    public void Atan2IsTheDirectionOfAPoint(float y, float x, float degrees) => Near(degrees, MathDeg.Atan2(y, x), 1e-4f);

    [Theory]
    [InlineData(0f, 1f, 0f)]
    [InlineData(90f, 0f, 1f)]   // down the screen
    [InlineData(180f, -1f, 0f)]
    [InlineData(270f, 0f, -1f)]
    [InlineData(-90f, 0f, -1f)]
    [InlineData(450f, 0f, 1f)]
    public void DirectionIsExactOnQuarterTurns(float degrees, float x, float y) =>
        Assert.Equal(new System.Numerics.Vector2(x, y), MathDeg.Direction(degrees));

    [Fact]
    public void DirectionIsAUnitVectorWithALengthAndAngleIsItsReverse()
    {
        System.Numerics.Vector2 d = MathDeg.Direction(30f);
        Near(MathF.Sqrt(3) / 2, d.X);
        Near(0.5f, d.Y);
        Near(1f, d.Length());
        Assert.Equal(new System.Numerics.Vector2(-5, 0), MathDeg.Direction(180f, 5f));
        Near(-135f, MathDeg.Angle(MathDeg.Direction(-135f, 2f)), 1e-4f);
        Near(90f, MathDeg.Angle(new(0, 3)), 1e-4f);
        Assert.Equal(0f, MathDeg.Angle(System.Numerics.Vector2.Zero));
    }
}
