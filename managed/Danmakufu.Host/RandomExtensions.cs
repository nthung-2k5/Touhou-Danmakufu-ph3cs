namespace Danmakufu.Host;

/// <summary>
/// What <see cref="Random"/> lacks: whole numbers with the maximum included, C# ranges (<c>1..7</c>), and real numbers between two
/// values, with the maximum left out or included.
/// <code>
/// var random = new Random(seed);
/// int die = random.NextInc(1, 6);       // 1 to 6
/// int slot = random.Next(0..slots.Length);    // an index: the end of a range is left out ...
/// int floor = random.NextInc(1..10);    // ... unless you ask for it
/// float size = random.NextSingle(0.5f, 1.5f); // [0.5, 1.5)
/// double t = random.NextDoubleInc(0, 1); // [0, 1]: can be exactly 1
/// </code>
/// In a stage, numbers that change what happens must come from <see cref="Stage.Rand"/> and <see cref="Stage.RandInt"/>, which a replay
/// repeats (they include both ends); the build check DMK2006 reports a <see cref="Random"/> made in a script. These are for everything
/// else: menus, tools, effects a replay does not need to match.
/// </summary>
public static class RandomExtensions
{
    private const int SingleSteps = 1 << 24;  // float has 24 bits of precision: 2^24 evenly spaced fractions
    private const long DoubleSteps = 1L << 53; // double has 53

    /// <summary>A whole number from <paramref name="min"/> to <paramref name="max"/>, both included (Next leaves the maximum out).</summary>
    /// <param name="random">The generator.</param>
    /// <param name="min">The smallest number it can give.</param>
    /// <param name="max">The largest number it can give; not below <paramref name="min"/>.</param>
    /// <exception cref="ArgumentOutOfRangeException"><paramref name="min"/> is greater than <paramref name="max"/>.</exception>
    public static int NextInc(this Random random, int min, int max)
    {
        ArgumentNullException.ThrowIfNull(random);
        ArgumentOutOfRangeException.ThrowIfGreaterThan(min, max);
        return max < int.MaxValue ? random.Next(min, max + 1) : (int)random.NextInt64(min, (long)max + 1);
    }

    /// <summary>A whole number from 0 to <paramref name="max"/>, both included.</summary>
    /// <param name="random">The generator.</param>
    /// <param name="max">The largest number it can give; not negative.</param>
    public static int NextInc(this Random random, int max) => random.NextInc(0, max);

    /// <summary>A whole number from <paramref name="min"/> to <paramref name="max"/>, both included.</summary>
    /// <param name="random">The generator.</param>
    /// <param name="min">The smallest number it can give.</param>
    /// <param name="max">The largest number it can give; not below <paramref name="min"/>.</param>
    /// <exception cref="ArgumentOutOfRangeException"><paramref name="min"/> is greater than <paramref name="max"/>.</exception>
    public static long NextInc(this Random random, long min, long max)
    {
        ArgumentNullException.ThrowIfNull(random);
        ArgumentOutOfRangeException.ThrowIfGreaterThan(min, max);
        if (max < long.MaxValue) return random.NextInt64(min, max + 1);
        if (min > long.MinValue) return random.NextInt64(min - 1, max) + 1;
        // every long: 64 random bits
        Span<byte> bits = stackalloc byte[sizeof(long)];
        random.NextBytes(bits);
        return BitConverter.ToInt64(bits);
    }

    /// <summary>
    /// A whole number in <paramref name="range"/>, its end left out as everywhere in C#: <c>random.Next(0..items.Length)</c> is an index of
    /// <c>items</c>. The range counts from the start (<c>^1</c> has no meaning here) and must not be empty.
    /// </summary>
    /// <param name="random">The generator.</param>
    /// <param name="range">Where the number lies: <c>start..end</c>, end left out.</param>
    /// <exception cref="ArgumentException">The range is empty, or counts from the end (<c>^</c>).</exception>
    public static int Next(this Random random, Range range)
    {
        (int start, int end) = Bounds(range);
        if (end <= start) throw new ArgumentException($"The range {range} has no numbers in it", nameof(range));
        return random.Next(start, end);
    }

    /// <summary>A whole number in <paramref name="range"/>, its end included: <c>random.NextInc(1..6)</c> is a die.</summary>
    /// <param name="random">The generator.</param>
    /// <param name="range">Where the number lies: <c>start..end</c>, end included; it counts from the start.</param>
    /// <exception cref="ArgumentException">The range is empty, or counts from the end (<c>^</c>).</exception>
    public static int NextInc(this Random random, Range range)
    {
        (int start, int end) = Bounds(range);
        if (end < start) throw new ArgumentException($"The range {range} has no numbers in it", nameof(range));
        return random.NextInc(start, end);
    }

    /// <summary>
    /// A real number from <paramref name="min"/> up to <paramref name="max"/>, which it never reaches. With <paramref name="max"/> equal to
    /// <paramref name="min"/>, <paramref name="min"/>.
    /// </summary>
    /// <param name="random">The generator.</param>
    /// <param name="min">The smallest number it can give.</param>
    /// <param name="max">Where the numbers end; not below <paramref name="min"/>.</param>
    public static float NextSingle(this Random random, float min, float max)
    {
        Check(random, min, max);
        if (min == max) return min;
        float value = min + (max - min) * (random.Next(0, SingleSteps) / (float)SingleSteps);
        return value < max ? value : MathF.BitDecrement(max); // (rounding could have reached it)
    }

    /// <summary>A real number from <paramref name="min"/> to <paramref name="max"/>, both included: either end can come out exactly.</summary>
    /// <param name="random">The generator.</param>
    /// <param name="min">The smallest number it can give.</param>
    /// <param name="max">The largest number it can give; not below <paramref name="min"/>.</param>
    public static float NextSingleInc(this Random random, float min, float max)
    {
        Check(random, min, max);
        int step = random.Next(0, SingleSteps + 1);
        if (step == SingleSteps) return max;
        return MathF.Min(min + (max - min) * (step / (float)SingleSteps), max);
    }

    /// <inheritdoc cref="NextSingle(Random, float, float)"/>
    public static double NextDouble(this Random random, double min, double max)
    {
        Check(random, min, max);
        if (min == max) return min;
        double value = min + (max - min) * (random.NextInt64(0, DoubleSteps) / (double)DoubleSteps);
        return value < max ? value : Math.BitDecrement(max);
    }

    /// <inheritdoc cref="NextSingleInc(Random, float, float)"/>
    public static double NextDoubleInc(this Random random, double min, double max)
    {
        Check(random, min, max);
        long step = random.NextInt64(0, DoubleSteps + 1);
        if (step == DoubleSteps) return max;
        return Math.Min(min + (max - min) * (step / (double)DoubleSteps), max);
    }

    private static (int Start, int End) Bounds(Range range)
    {
        if (range.Start.IsFromEnd || range.End.IsFromEnd)
        {
            throw new ArgumentException($"The range {range} counts from the end (^), which has no meaning for a random number", nameof(range));
        }
        return (range.Start.Value, range.End.Value);
    }

    private static void Check(Random random, double min, double max)
    {
        ArgumentNullException.ThrowIfNull(random);
        if (!double.IsFinite(min) || !double.IsFinite(max)) throw new ArgumentOutOfRangeException(nameof(min), "The ends must be finite numbers");
        ArgumentOutOfRangeException.ThrowIfGreaterThan(min, max);
    }
}
