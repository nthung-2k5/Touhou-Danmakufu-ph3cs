namespace Danmakufu.Host;

/// <summary>
/// What a stage hands on to the next one: the stage's numbers and its player's. A package gets it from <see cref="StageRun.EndState"/>
/// and gives it to <see cref="DanmakufuScript.StartStage"/> as <c>carry</c>. Change some of it with <c>with</c>
/// (<c>run.EndState with { Life = 3 }</c>), or make one from nothing, for a practice mode: what is not set is what a stage starts with
/// when nothing is carried over.
/// </summary>
/// <example>
/// <code>
/// StageRun run = StartStage(new StageOne(), carry: new StageState { Life = 5, Spell = 2, Power = 3 });
/// </code>
/// </example>
public sealed record StageState
{
    /// <summary>The score (<see cref="Stage.Score"/>).</summary>
    public long Score { get; init; }

    /// <summary>The graze count (<see cref="Stage.Graze"/>).</summary>
    public long Graze { get; init; }

    /// <summary>The point items (<see cref="Stage.Point"/>).</summary>
    public long Point { get; init; }

    /// <summary>Lives left (<see cref="Player.Life"/>).</summary>
    public double Life { get; init; } = 2;

    /// <summary>Bombs left (<see cref="Player.Spell"/>).</summary>
    public double Spell { get; init; } = 3;

    /// <summary>The player's power (<see cref="Player.Power"/>).</summary>
    public double Power { get; init; } = 1;

    /// <summary>The length of the deathbomb window after a hit, in frames (<see cref="Player.SetDeathbombFrames"/>).</summary>
    public int DeathbombFrames { get; init; } = 15;

    /// <summary>Where the player is across the playfield; null leaves it where the player script puts its player.</summary>
    public float? X { get; init; }

    /// <summary>Where the player is down the playfield; null leaves it where the player script puts its player.</summary>
    public float? Y { get; init; }

    // The state of the stage as it is now; its player's part stays as it starts when there is no player
    internal static StageState Current()
    {
        var state = new StageState { Score = Stage.Score, Graze = Stage.Graze, Point = Stage.Point };
        if (Player.Current is not { } player) return state;
        return state with
        {
            Life = player.Life,
            Spell = player.Spell,
            Power = player.Power,
            DeathbombFrames = Stg_Player_GetRebirthFrame(player.Handle),
            X = player.X,
            Y = player.Y,
        };
    }

    // Gives the stage and its player this state
    internal void Apply()
    {
        Stage.Score = Score;
        Stage.Graze = Graze;
        Stage.Point = Point;
        if (Player.Current is not { } player) return;
        player.Life = Life;
        player.Spell = Spell;
        player.Power = Power;
        player.SetDeathbombFrames(DeathbombFrames);
        if (X is { } x) player.X = x;
        if (Y is { } y) player.Y = y;
    }

    // What a stage starts with: `carry` when it is played (its replay, if it records one, keeps it), or what the recorded stage started
    // with when it is played back
    internal static StageState? ForStart(StageReplay? replay, StageState? carry)
    {
        if (replay is null) return carry;
        if (!replay.Playing) replay.Start = carry;
        return replay.Start;
    }

    // The common data areas a stage starts with: a recording keeps those named, as they are now; a stage played back gets the ones its
    // recording kept, whatever is named
    internal static void StartAreas(StageReplay? replay, IEnumerable<string>? names)
    {
        if (replay is null) return; // (nothing to do: they are there for the stage as they are)
        if (replay.Playing)
        {
            foreach (var (name, bytes) in replay.StartAreas)
                CommonData.Store[name] = CommonData.Decode(bytes) ?? throw new InvalidDataException($"The replay's common data area '{name}' cannot be read.");
            return;
        }

        replay.StartAreas.Clear();
        foreach (string name in names ?? [])
        {
            // (made if it is not there, as it will be on playback)
            if (!CommonData.Store.TryGetValue(name, out var values)) CommonData.Store[name] = values = new(StringComparer.Ordinal);
            byte[] bytes = CommonData.Encode(values);
            if (bytes.Length > ReplayFile.MaxBlobBytes) throw new InvalidOperationException($"The common data area '{name}' is too big for a replay.");
            replay.StartAreas[name] = bytes;
        }
        if (replay.StartAreas.Count > ReplayFile.MaxAreasPerStage) throw new InvalidOperationException("Too many common data areas for a replay.");
    }
}
