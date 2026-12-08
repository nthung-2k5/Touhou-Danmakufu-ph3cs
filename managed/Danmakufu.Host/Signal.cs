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
public sealed class Signal<T>
{
    private readonly List<Connection> _connections = [];

    /// <summary>A listener of a signal; <see cref="Dispose"/> (or <see cref="Disconnect"/>) ends it.</summary>
    public sealed class Connection : IDisposable
    {
        private readonly Signal<T> _signal;
        internal readonly Action<T> Listener;
        internal readonly StgObject? Owner;

        internal Connection(Signal<T> signal, Action<T> listener, StgObject? owner)
        {
            _signal = signal;
            Listener = listener;
            Owner = owner;
        }

        public bool IsConnected { get; private set; } = true;

        public void Disconnect()
        {
            if (!IsConnected) return;
            IsConnected = false;
            _signal._connections.Remove(this);
        }

        public void Dispose() => Disconnect();
    }

    /// <summary>
    /// Calls <paramref name="listener"/> with the value of every fire from now on. With an <paramref name="owner"/> the connection ends by
    /// itself once that object is deleted.
    /// </summary>
    public Connection Connect(Action<T> listener, StgObject? owner = null)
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
                ScriptLog.Error("Signal listener", ex);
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
public sealed class Signal
{
    private readonly Signal<Unit> _inner = new();

    /// <summary>The value a <see cref="Signal"/> carries: nothing.</summary>
    public readonly record struct Unit;

    /// <summary>See <see cref="Signal{T}.Connect"/>.</summary>
    public Signal<Unit>.Connection Connect(Action listener, StgObject? owner = null) => _inner.Connect(_ => listener(), owner);

    public void Fire() => _inner.Fire(default);

    /// <summary>Something to wait for: done at the next fire after this call. <c>yield return Events.PlayerSpell.Next();</c></summary>
    public Yield Next() => _inner.Next();

    /// <summary>Lets an <c>async DanmakuTask</c> wait for the next fire: <c>await Events.PlayerSpell;</c>.</summary>
    public YieldAwaiter GetAwaiter() => new(Next());

    public int ListenerCount => _inner.ListenerCount;

    public void DisconnectAll() => _inner.DisconnectAll();
}

/// <summary>
/// The stage's events as signals: connect to them, or wait for them, from any script, the player or a boss step. They carry the same
/// values as the <see cref="StageEventHandler"/> methods, which still work; the signals fire right after them. Every connection is
/// dropped when a stage starts, so listeners never outlive their stage.
/// </summary>
public static class Events
{
    /// <summary>An enemy shot ended (see <see cref="StageEventHandler.OnShotDeleted"/>).</summary>
    public static Signal<(Shot Shot, ShotDeleteEffect Effect, int ShotDataId, float X, float Y)> ShotDeleted { get; } = new();

    /// <summary>A shot of the player ended; Hit is what it hit, or null.</summary>
    public static Signal<(Shot Shot, int ShotDataId, StgObject? Hit, float X, float Y)> PlayerShotDeleted { get; } = new();

    public static Signal<(Shot Shot, float X, float Y)> Graze { get; } = new();

    /// <summary>The player was hit (a bomb may still save them); the value is the shot or enemy that did it, or null.</summary>
    public static Signal<StgObject?> PlayerHit { get; } = new();

    /// <summary>The hit was not saved: a miss.</summary>
    public static Signal PlayerShootdown { get; } = new();

    /// <summary>Back in play after a miss.</summary>
    public static Signal PlayerRebirth { get; } = new();

    /// <summary>A bomb was used.</summary>
    public static Signal PlayerSpell { get; } = new();

    public static Signal<(Item Item, ItemType Type, float X, float Y)> ItemGet { get; } = new();

    public static Signal<(Item Item, ItemType Type, int CollectType, float Parameter)> ItemCollect { get; } = new();

    public static Signal<(Item Item, ItemType Type, int CancelType)> ItemCancel { get; } = new();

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
    }

    // After the handlers, for each queued event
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
