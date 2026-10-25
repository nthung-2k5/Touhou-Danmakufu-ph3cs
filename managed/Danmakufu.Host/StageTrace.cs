using System.Globalization;
using System.Text;

namespace Danmakufu.Host;

/// <summary>
/// Records what a stage did, frame by frame, so a replay can be played back headless and compared with a known-good
/// report (the engine's regression test: see <c>tests/replays</c>). A stage is deterministic given its seed and keys,
/// so any change in behaviour - a collision, a bullet pattern, the random sequence - changes the rolling hash.
/// </summary>
/// <remarks>Armed by <see cref="Begin"/> before the stage is loaded; it reports and disarms itself when the stage ends.</remarks>
internal sealed class StageTrace
{
    private const ulong FnvOffset = 14695981039346656037UL;
    private const ulong FnvPrime = 1099511628211UL;

    /// <summary>One sample every this many frames goes into the report, to show where two runs start to differ.</summary>
    private const int SampleInterval = 60;

    // Positions are rounded to 1/16 px: far finer than anything visible, coarse enough to ignore float noise.
    private const float PositionScale = 16f;

    public static StageTrace? Active { get; private set; }

    private readonly string _reportPath;
    private readonly int _maxFrames;
    private readonly List<string> _samples = [];
    private ulong _hash = FnvOffset;
    private int _peakShots;
    private int _frames;

    private StageTrace(string reportPath, int maxFrames)
    {
        _reportPath = reportPath;
        _maxFrames = maxFrames;
    }

    /// <summary>True once the frame limit has been reached; the stage is then ended from outside.</summary>
    public bool FrameLimitReached => _maxFrames > 0 && _frames >= _maxFrames;

    public static void Begin(string reportPath, int maxFrames) => Active = new StageTrace(reportPath, maxFrames);

    /// <summary>Called once per stage frame, after the framework and the script have run.</summary>
    public void Sample(int frame)
    {
        _frames = frame;

        long score = Stage.Score, graze = Stage.Graze;
        int shots = Shot.Count;
        Player? player = Player.Current;
        long px = 0, py = 0, life = 0;
        if (player is not null)
        {
            px = (long)MathF.Round(player.X * PositionScale);
            py = (long)MathF.Round(player.Y * PositionScale);
            life = (long)Math.Round(player.Life * 100);
        }

        _peakShots = Math.Max(_peakShots, shots);
        foreach (long value in (ReadOnlySpan<long>)[frame, score, graze, shots, px, py, life]) Mix(value);

        if (frame % SampleInterval == 0)
        {
            _samples.Add(string.Create(CultureInfo.InvariantCulture,
                $"    {{\"frame\": {frame}, \"score\": {score}, \"graze\": {graze}, \"shots\": {shots}, \"life\": {life / 100.0}, \"px\": {px}, \"py\": {py}, \"hash\": \"{_hash:x16}\"}}"));
        }
    }

    // FNV-1a over the eight bytes of each value
    private void Mix(long value)
    {
        for (int i = 0; i < 8; i++)
        {
            _hash ^= (byte)(value >> (i * 8));
            _hash *= FnvPrime;
        }
    }

    /// <summary>Writes the report and disarms the trace.</summary>
    public void Complete(StageResult result)
    {
        if (Active != this) return;
        Active = null;

        var json = new StringBuilder();
        json.Append(CultureInfo.InvariantCulture, $"{{\n  \"result\": \"{result}\",\n  \"frames\": {_frames},\n");
        json.Append(CultureInfo.InvariantCulture, $"  \"score\": {Stage.Score},\n  \"graze\": {Stage.Graze},\n  \"peakShots\": {_peakShots},\n");
        json.Append(CultureInfo.InvariantCulture, $"  \"traceHash\": \"{_hash:x16}\",\n  \"samples\": [\n");
        json.Append(string.Join(",\n", _samples));
        json.Append("\n  ]\n}\n");

        try
        {
            string? dir = Path.GetDirectoryName(Path.GetFullPath(_reportPath));
            if (!string.IsNullOrEmpty(dir)) Directory.CreateDirectory(dir);
            File.WriteAllText(_reportPath, json.ToString());
        }
        catch (Exception ex) when (ex is IOException or UnauthorizedAccessException)
        {
            Console.Error.WriteLine($"[StageTrace] could not write '{_reportPath}': {ex.Message}");
        }
    }
}
