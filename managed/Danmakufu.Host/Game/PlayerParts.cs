namespace Danmakufu.Host;

/// <summary>One player shot of a volley: speed in px/frame, angle in degrees, and the graphic's id in the player shot sheet.</summary>
/// <param name="Speed">Speed in pixels a frame.</param>
/// <param name="Angle">Direction in degrees (270 is up).</param>
/// <param name="Damage">Damage to an enemy it hits.</param>
/// <param name="Penetration">How many hits it survives.</param>
/// <param name="Graphic">The graphic id in the player shot sheet.</param>
public readonly record struct VolleyShot(double Speed, double Angle, double Damage, double Penetration, int Graphic);

/// <summary>
/// A burst shot controller, a part a player script is configured from instead of a hand-written state machine. Pressing shot starts a
/// burst of <see cref="Length"/> frames that fires a volley every <see cref="Period"/> frames (from its first frame); a tap still fires a
/// whole burst, and holding shot through a burst starts the next one right after it. While focus is held the <see cref="Focused"/>
/// volley is fired, otherwise the <see cref="Unfocused"/> one, each shot in order from the player's position plus the offset.
/// <code>
/// var shot = new BurstFire
/// {
///     Period = 5, Length = 30, OffsetY = -16,
///     Unfocused = [new(15, 270, 1.7, 3, 1), ...],
///     Focused = [...],
/// };
/// tasks.Add(shot.Run(Player));       // fires for as long as the task runs
/// </code>
/// Nothing happens while the player is not in its normal state (hit, down ...).
/// </summary>
public sealed class BurstFire
{
    /// <summary>Frames between volleys.</summary>
    public required int Period { get; init; }

    /// <summary>Frames a burst lasts.</summary>
    public required int Length { get; init; }

    /// <summary>Where the shots start, relative to the player.</summary>
    public float OffsetX { get; init; }
    /// <summary>How far below the player (negative: above) the shots start, in pixels.</summary>
    public float OffsetY { get; init; }

    /// <summary>The volley fired while focus is not held.</summary>
    public IReadOnlyList<VolleyShot> Unfocused { get; init; } = [];

    /// <summary>The volley fired while focus is held (the unfocused one if left out).</summary>
    public IReadOnlyList<VolleyShot>? Focused { get; init; }

    /// <summary>Called every frame of a burst while focused.</summary>
    public Action? OnFocusedBurst { get; init; }

    /// <summary>Called every frame the controller works while not focused.</summary>
    public Action? OnUnfocused { get; init; }

    /// <summary>Frames into the burst (-1: not firing).</summary>
    public int Frame { get; private set; } = -1;

    /// <summary>Another burst starts when this one ends (shot held through it).</summary>
    public bool Queued { get; private set; }

    /// <summary>True while a burst is on.</summary>
    public bool IsFiring => Frame >= 0;

    /// <summary>One frame of the controller (<see cref="Run"/> does this every frame).</summary>
    public void Step(Player player)
    {
        if (player.State != PlayerState.Normal) return;

        if ((Actions.Shot.IsDown || Queued) && Frame == -1)
        {
            Frame = 0;
            Queued = false;
        }
        if (Actions.Shot.IsHeld && Frame > 0) Queued = true;

        float x = player.X + OffsetX, y = player.Y + OffsetY;
        bool volley = Frame >= 0 && Frame % Period == 0;
        if (Actions.Focus.IsDown)
        {
            if (Frame != -1) OnFocusedBurst?.Invoke();
            if (volley) Fire(Focused ?? Unfocused, x, y);
        }
        else
        {
            OnUnfocused?.Invoke();
            if (volley) Fire(Unfocused, x, y);
        }

        if (Frame >= 0) Frame++;
        if (Frame == Length) Frame = -1;
    }

    /// <summary>Works every frame, forever: add it as a task of the player's.</summary>
    public IEnumerable<Yield> Run(Player player)
    {
        while (true)
        {
            Step(player);
            yield return Wait.Frame;
        }
    }

    private static void Fire(IReadOnlyList<VolleyShot> shots, float x, float y)
    {
        foreach (VolleyShot s in shots) Shot.CreatePlayerShot(x, y, s.Speed, s.Angle, s.Damage, s.Penetration, s.Graphic);
    }
}
