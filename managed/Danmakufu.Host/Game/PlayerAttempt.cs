namespace Danmakufu.Host;

/// <summary>
/// Something that is about to happen to the player, which a listener may stop: what <see cref="Events.PlayerHitting"/>,
/// <see cref="Events.PlayerMissing"/> and <see cref="Events.PlayerBombing"/> carry. The engine waits for the listeners, so decide in the
/// listener itself: after a wait it is too late.
/// </summary>
public abstract class PlayerAttempt
{
    private protected PlayerAttempt() { }

    private bool _decided;

    /// <summary>Whether a listener cancelled it.</summary>
    public bool IsCancelled { get; private set; }

    /// <summary>It does not happen, costs nothing and sends no event.</summary>
    /// <exception cref="InvalidOperationException">The listeners have already been asked.</exception>
    public void Cancel()
    {
        CheckOpen();
        IsCancelled = true;
    }

    internal void Close() => _decided = true;

    private protected void CheckOpen()
    {
        if (_decided) throw new InvalidOperationException("Too late: decide in the listener itself (Connect), without waiting first.");
    }

    private protected double Checked(double cost)
    {
        CheckOpen();
        if (!double.IsFinite(cost) || cost < 0) throw new ArgumentOutOfRangeException(nameof(cost), cost, "A cost is 0 or more.");
        return cost;
    }
}

/// <summary>Something touches the player (<see cref="Events.PlayerHitting"/>).</summary>
public sealed class HitAttempt : PlayerAttempt
{
    internal HitAttempt(StgObject? by) => By = by;

    /// <summary>The shot or enemy that touches the player, or null if it is unknown.</summary>
    public StgObject? By { get; }
}

/// <summary>The player is about to go down (<see cref="Events.PlayerMissing"/>).</summary>
public sealed class MissAttempt : PlayerAttempt
{
    private double _lifeCost;

    internal MissAttempt(double lifeCost) => _lifeCost = lifeCost;

    /// <summary>The lives it costs: 1 unless a listener changes it. With 0 the player goes down and comes back, but keeps the life.</summary>
    /// <exception cref="ArgumentOutOfRangeException">Set to less than 0.</exception>
    public double LifeCost
    {
        get => _lifeCost;
        set => _lifeCost = Checked(value);
    }
}

/// <summary>A bomb is called (<see cref="Events.PlayerBombing"/>).</summary>
public sealed class BombAttempt : PlayerAttempt
{
    private double _cost;

    internal BombAttempt(double cost) => _cost = cost;

    /// <summary>The bombs it uses up: 1 unless a listener changes it. With less in stock it does not go off; with 0 it always does.</summary>
    /// <exception cref="ArgumentOutOfRangeException">Set to less than 0.</exception>
    public double Cost
    {
        get => _cost;
        set => _cost = Checked(value);
    }
}
