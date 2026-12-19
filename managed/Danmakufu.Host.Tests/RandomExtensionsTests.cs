using Danmakufu.Host;

namespace Danmakufu.Host.Tests;

public class RandomExtensionsTests
{
    /// <summary>A generator that always gives its lowest (or highest) possible number, to show which ends a method can reach.</summary>
    private sealed class Extreme(bool high) : Random
    {
        public override int Next(int minValue, int maxValue) => high ? maxValue - 1 : minValue;
        public override long NextInt64(long minValue, long maxValue) => high ? maxValue - 1 : minValue;

        public override void NextBytes(Span<byte> buffer) => buffer.Fill(high ? (byte)0xFF : (byte)0);
    }

    private static readonly Random Low = new Extreme(high: false), High = new Extreme(high: true);

    [Fact]
    public void Whole_numbers_include_the_maximum()
    {
        Assert.Equal(1, Low.NextInc(1, 6));
        Assert.Equal(6, High.NextInc(1, 6));
        Assert.Equal(10, High.NextInc(10));
        Assert.Equal(int.MaxValue, High.NextInc(int.MaxValue - 1, int.MaxValue));
        Assert.Equal(int.MinValue, Low.NextInc(int.MinValue, int.MaxValue));
        Assert.Equal(int.MaxValue, High.NextInc(int.MinValue, int.MaxValue));
        Assert.Equal(long.MaxValue, High.NextInc(0L, long.MaxValue));
        Assert.Equal(long.MinValue + 1, Low.NextInc(long.MinValue + 1, long.MaxValue));
        Assert.Equal(-1L, High.NextInc(long.MinValue, long.MaxValue)); // all 64 bits set
        Assert.Equal(5, High.NextInc(5, 5));
    }

    [Fact]
    public void A_range_leaves_its_end_out_unless_asked_and_counts_from_the_start()
    {
        Assert.Equal(0, Low.Next(0..4));
        Assert.Equal(3, High.Next(0..4));
        Assert.Equal(4, High.NextInc(0..4));
        Assert.Equal(7, High.NextInc(7..7));
        Assert.Throws<ArgumentException>(() => High.Next(3..3));    // empty
        Assert.Throws<ArgumentException>(() => High.Next(0..^1));   // from the end
        Assert.Throws<ArgumentException>(() => High.NextInc(^2..5));
    }

    [Fact]
    public void Real_numbers_leave_the_maximum_out_or_include_it()
    {
        Assert.Equal(0.5f, Low.NextSingle(0.5f, 1.5f));
        float below = High.NextSingle(0.5f, 1.5f);
        Assert.True(below < 1.5f && below > 1.4999f, $"{below}");
        Assert.Equal(1.5f, High.NextSingleInc(0.5f, 1.5f));
        Assert.Equal(0.5f, Low.NextSingleInc(0.5f, 1.5f));

        Assert.Equal(-2.0, Low.NextDouble(-2, 2));
        double belowD = High.NextDouble(-2, 2);
        Assert.True(belowD < 2 && belowD > 1.999999999, $"{belowD}");
        Assert.Equal(2.0, High.NextDoubleInc(-2, 2));

        // on [0, 1] the step just below the top is a number of its own, so only an inclusive draw gives exactly 1
        Assert.Equal(1f, High.NextSingleInc(0f, 1f));
        Assert.True(High.NextSingle(0f, 1f) < 1f);
        Assert.Equal(1.0, High.NextDoubleInc(0, 1));
        Assert.True(High.NextDouble(0, 1) < 1);

        Assert.Equal(3f, High.NextSingle(3f, 3f)); // an empty span gives its one number
        Assert.Equal(3.0, High.NextDoubleInc(3, 3));
    }

    [Fact]
    public void Draws_stay_within_their_ends()
    {
        var random = new Random(1234);
        var seen = new HashSet<int>();
        for (int i = 0; i < 2000; i++)
        {
            int die = random.NextInc(1, 6);
            Assert.InRange(die, 1, 6);
            seen.Add(die);
            Assert.InRange(random.Next(2..5), 2, 4);
            float f = random.NextSingle(-1f, 1f);
            Assert.True(f >= -1f && f < 1f, $"{f}");
            double d = random.NextDoubleInc(10, 20);
            Assert.InRange(d, 10, 20);
        }
        Assert.Equal(6, seen.Count); // every face comes up, 6 included
    }

    [Fact]
    public void Bad_ends_are_errors()
    {
        var random = new Random(1);
        Assert.Throws<ArgumentOutOfRangeException>(() => random.NextInc(5, 4));
        Assert.Throws<ArgumentOutOfRangeException>(() => random.NextInc(-1));
        Assert.Throws<ArgumentOutOfRangeException>(() => random.NextSingle(2f, 1f));
        Assert.Throws<ArgumentOutOfRangeException>(() => random.NextDouble(0, double.PositiveInfinity));
        Assert.Throws<ArgumentOutOfRangeException>(() => random.NextSingleInc(float.NaN, 1f));
        Assert.Throws<ArgumentNullException>(() => ((Random)null!).NextInc(1, 2));
    }
}
