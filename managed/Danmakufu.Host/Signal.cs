namespace Danmakufu.Host;

/// <summary>
/// Something that happens, that code can react to or wait for: a typed replacement for the old event codes.
/// <code>
/// using var connection = Events.PlayerHit.Connect(by => ..., owner: Boss); // until disconnected, or the boss is deleted
/// var by = new Result&lt;StgObject?&gt;();
/// yield return Events.PlayerHit.Next(by);                                  // a task waits for the next fire
/// </code>
/// A listener that throws is logged and does not stop the others. Listeners connected while a fire runs are first called on the next
/// fire.
/// </summary>
public sealed class Signal<T>(string? name = null)
{
    private readonly List<Connection> _connections = [];

    /// <summary>What the signal is called in error reports (a listener that throws is logged as "&lt;name&gt; listener").</summary>
    public string Name { get; } = name ?? "Signal";

    /// <summary>A listener of a signal; <see cref="Dispose"/> (or <see cref="Disconnect"/>) ends it.</summary>
    public sealed class Connection : IDisposable
    {
        private readonly Signal<T> _signal;
        internal readonly Action<T> Listener;
        internal readonly ITaskOwner? Owner;

        internal Connection(Signal<T> signal, Action<T> listener, ITaskOwner? owner)
        {
            _signal = signal;
            Listener = listener;
            Owner = owner;
        }

        /// <summary>Whether the listener is still called.</summary>
        public bool IsConnected { get; private set; } = true;

        /// <summary>Stops calling the listener. Doing it twice does nothing.</summary>
        public void Disconnect()
        {
            if (!IsConnected) return;
            IsConnected = false;
            _signal._connections.Remove(this);
        }

        /// <summary>The same as <see cref="Disconnect"/>, for <c>using</c>.</summary>
        public void Dispose() => Disconnect();
    }

    /// <summary>
    /// Calls <paramref name="listener"/> with the value of every fire from now on. With an <paramref name="owner"/> (a stage or drawn object, or any
    /// <see cref="ITaskOwner"/>) the connection ends by itself once that is deleted.
    /// </summary>
    public Connection Connect(Action<T> listener, ITaskOwner? owner = null)
    {
        var connection = new Connection(this, listener, owner);
        _connections.Add(connection);
        return connection;
    }

    /// <summary>Calls every listener with <paramref name="value"/>, in the order they connected.</summary>
    public void Fire(T value)
    {
        if (_connections.Count == 0) return;
        foreach (Connection connection in _connections.ToArray())
        {
            if (!connection.IsConnected) continue;
            if (connection.Owner is { IsDeleted: true })
            {
                connection.Disconnect();
                continue;
            }
            try
            {
                connection.Listener(value);
            }
            catch (Exception ex)
            {
                ScriptLog.Error($"{Name} listener", ex);
            }
        }
    }

    /// <summary>
    /// Something to wait for: done at the next fire after this call; that fire's value goes into <paramref name="value"/> if one is given.
    /// <c>yield return signal.Next();</c>
    /// </summary>
    public Yield Next(Result<T>? value = null)
    {
        bool fired = false;
        Connection connection = null!;
        connection = Connect(v =>
        {
            if (fired) return;
            fired = true;
            value?.Set(v);
            connection.Disconnect();
        });
        return Wait.Until(() => fired);
    }

    /// <summary>Lets an <c>async DanmakuTask</c> wait for the next fire and take its value: <c>var (shot, x, y) = await Events.Graze;</c>.</summary>
    public SignalAwaiter<T> GetAwaiter()
    {
        var value = new Result<T>();
        return new SignalAwaiter<T>(Next(value), value);
    }

    /// <summary>How many listeners are connected.</summary>
    public int ListenerCount => _connections.Count;

    /// <summary>Ends every connection.</summary>
    public void DisconnectAll()
    {
        foreach (Connection connection in _connections.ToArray()) connection.Disconnect();
    }
}

/// <summary>A <see cref="Signal{T}"/> that carries no value.</summary>
/// <param name="name">What it is called in error reports.</param>
public sealed class Signal(string? name = null)
{
    private readonly Signal<Unit> _inner = new(name);

    /// <summary>What the signal is called in error reports.</summary>
    public string Name => _inner.Name;

    /// <summary>The value a <see cref="Signal"/> carries: nothing.</summary>
    public readonly record struct Unit;

    /// <summary>See <see cref="Signal{T}.Connect"/>.</summary>
    public Signal<Unit>.Connection Connect(Action listener, ITaskOwner? owner = null) => _inner.Connect(_ => listener(), owner);

    /// <summary>Calls every listener, in the order they connected, and ends every wait for it.</summary>
    public void Fire() => _inner.Fire(default);

    /// <summary>Something to wait for: done at the next fire after this call. <c>yield return Events.PlayerSpell.Next();</c></summary>
    public Yield Next() => _inner.Next();

    /// <summary>Lets an <c>async DanmakuTask</c> wait for the next fire: <c>await Events.PlayerSpell;</c>.</summary>
    public YieldAwaiter GetAwaiter() => new(Next());

    /// <summary>How many listeners are connected.</summary>
    public int ListenerCount => _inner.ListenerCount;

    /// <summary>Drops every listener.</summary>
    public void DisconnectAll() => _inner.DisconnectAll();
}

/// <summary>
/// The stage's events (the old language's <c>@Event</c>): connect to them, or wait for them, from any script, the player or a boss
/// step. Listeners are called in the order they connected; one that throws is logged and the others still run. The stage drains the
/// native event queue once a frame, before the scripts' tasks, so the objects an event names may already be deleted: check
/// <see cref="StgObject.IsDeleted"/> before relying on one. Every connection is dropped when a stage starts, so listeners never
/// outlive their stage: a player connects in <c>Create</c>, a stage script in <c>Initialize</c>.
/// </summary>
public static class Events
{
    /// <summary>
    /// An enemy shot ended (a laser reports several times, once for each item spot along it). The shot is on its way out: use it to
    /// recognise a shot of your own, and the other values for what and where it was.
    /// </summary>
    public static Signal<(Shot Shot, ShotDeleteEffect Effect, int ShotDataId, float X, float Y)> ShotDeleted { get; } = new("Events.ShotDeleted");

    /// <summary>A shot of the player ended; Hit is what it hit, or null.</summary>
    public static Signal<(Shot Shot, int ShotDataId, StgObject? Hit, float X, float Y)> PlayerShotDeleted { get; } = new("Events.PlayerShotDeleted");

    /// <summary>The player grazed an enemy shot (once per shot).</summary>
    public static Signal<(Shot Shot, float X, float Y)> Graze { get; } = new("Events.Graze");

    /// <summary>The player was hit (a bomb may still save them); the value is the shot or enemy that did it, or null.</summary>
    public static Signal<StgObject?> PlayerHit { get; } = new("Events.PlayerHit");

    /// <summary>The hit was not saved: a miss.</summary>
    public static Signal PlayerShootdown { get; } = new("Events.PlayerShootdown");

    /// <summary>Back in play after a miss.</summary>
    public static Signal PlayerRebirth { get; } = new("Events.PlayerRebirth");

    /// <summary>The Bomb key made the player use a bomb (stock already reduced, a deathbomb already honoured). The player script performs it and calls <see cref="Player.EndSpell"/> when it is over.</summary>
    public static Signal PlayerSpell { get; } = new("Events.PlayerSpell");

    /// <summary>The player touched an item; it is being used up.</summary>
    public static Signal<(Item Item, ItemType Type, float X, float Y)> ItemGet { get; } = new("Events.ItemGet");

    /// <summary>An item started flying to the player (EV_COLLECT_ITEM). <c>CollectType</c> says what collected it: 0 the player's item scope, 1 the collection line, 2 <see cref="Item.CollectInCircle"/>, 3 the item alone (<see cref="Item.MoveToPlayer"/>), 4 <see cref="Item.CollectAll"/>; <c>Parameter</c> goes with it.</summary>
    public static Signal<(Item Item, ItemType Type, int CollectType, float Parameter)> ItemCollect { get; } = new("Events.ItemCollect");

    /// <summary>An item stopped flying to the player (EV_CANCEL_ITEM). <c>CancelType</c> says why: 0 the player went down, 1 the item alone, 2 every item at once.</summary>
    public static Signal<(Item Item, ItemType Type, int CancelType)> ItemCancel { get; } = new("Events.ItemCancel");

    /// <summary>
    /// The pause menu came up; the stage is held. Only the engine's own pause menu sends this, not a package that handles the pause key
    /// itself. This is not a stage frame and a replay never pauses, so change nothing the game depends on here: no gameplay state, no
    /// gameplay random numbers, no tasks that do either. Sound and looks are fine.
    /// </summary>
    public static Signal PauseEnter { get; } = new("Events.PauseEnter");

    /// <summary>The player chose to carry on and the stage runs again (not sent when the pause menu stops or restarts it). The limits of <see cref="PauseEnter"/> apply.</summary>
    public static Signal PauseLeave { get; } = new("Events.PauseLeave");

    // When a stage starts
    internal static void Reset()
    {
        ShotDeleted.DisconnectAll();
        PlayerShotDeleted.DisconnectAll();
        Graze.DisconnectAll();
        PlayerHit.DisconnectAll();
        PlayerShootdown.DisconnectAll();
        PlayerRebirth.DisconnectAll();
        PlayerSpell.DisconnectAll();
        ItemGet.DisconnectAll();
        ItemCollect.DisconnectAll();
        ItemCancel.DisconnectAll();
        PauseEnter.DisconnectAll();
        PauseLeave.DisconnectAll();
    }

    // For each queued event
    internal static void Fire(in StgEvent e)
    {
        switch (e.Kind)
        {
            case StageEventKind.ShotDeleteImmediate:
                if (ShotDeleted.ListenerCount > 0) ShotDeleted.Fire((Shot.FromHandle(e.ObjectId), ShotDeleteEffect.Immediate, e.A, e.X, e.Y));
                break;
            case StageEventKind.ShotDeleteFade:
                if (ShotDeleted.ListenerCount > 0) ShotDeleted.Fire((Shot.FromHandle(e.ObjectId), ShotDeleteEffect.Fade, e.A, e.X, e.Y));
                break;
            case StageEventKind.ShotDeleteToItem:
                if (ShotDeleted.ListenerCount > 0) ShotDeleted.Fire((Shot.FromHandle(e.ObjectId), ShotDeleteEffect.ConvertToItem, e.A, e.X, e.Y));
                break;
            case StageEventKind.PlayerShotDeleted:
                if (PlayerShotDeleted.ListenerCount > 0)
                    PlayerShotDeleted.Fire((Shot.FromHandle(e.ObjectId), e.A, StgObject.FromEvent(e.B, e.HitType), e.X, e.Y));
                break;
            case StageEventKind.Graze:
                if (Graze.ListenerCount > 0) Graze.Fire((Shot.FromHandle(e.ObjectId), e.X, e.Y));
                break;
            case StageEventKind.PlayerHit:
                if (PlayerHit.ListenerCount > 0) PlayerHit.Fire(StgObject.FromEvent(e.B, e.HitType));
                break;
            case StageEventKind.PlayerShootdown: PlayerShootdown.Fire(); break;
            case StageEventKind.PlayerRebirth: PlayerRebirth.Fire(); break;
            case StageEventKind.PlayerSpell: PlayerSpell.Fire(); break;
            case StageEventKind.ItemGet:
                if (ItemGet.ListenerCount > 0) ItemGet.Fire((Item.FromHandle(e.ObjectId), (ItemType)e.A, e.X, e.Y));
                break;
            case StageEventKind.ItemCollect:
                if (ItemCollect.ListenerCount > 0) ItemCollect.Fire((Item.FromHandle(e.ObjectId), (ItemType)e.A, e.B, e.Value));
                break;
            case StageEventKind.ItemCancel:
                if (ItemCancel.ListenerCount > 0) ItemCancel.Fire((Item.FromHandle(e.ObjectId), (ItemType)e.A, e.B));
                break;
        }
    }
}
