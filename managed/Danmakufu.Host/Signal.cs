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
/// <remarks>Only usable on the engine's thread.</remarks>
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
        IEnumerable<Yield> wait = new NextFire(this, value);
        return wait;
    }

    // The wait of Next. It listens from the start, and stops when the wait is given up (it lost a Wait.Any, or its task was stopped); one
    // that is yielded again after that listens again.
    private sealed class NextFire : IEnumerable<Yield>, IDroppableWait
    {
        private readonly Signal<T> _signal;
        private readonly Result<T>? _value;
        private Connection? _connection;
        private bool _fired;
        private int _waiting; // how many tasks are in it

        public NextFire(Signal<T> signal, Result<T>? value)
        {
            _signal = signal;
            _value = value;
            Listen();
        }

        private void Listen()
        {
            if (_fired || _connection is { IsConnected: true }) return;
            _connection = _signal.Connect(v =>
            {
                _fired = true;
                _value?.Set(v);
                _connection!.Disconnect();
            });
        }

        public void Drop()
        {
            if (_waiting == 0) _connection!.Disconnect();
        }

        public IEnumerator<Yield> GetEnumerator()
        {
            Listen();
            _waiting++;
            try
            {
                while (!_fired) yield return Wait.Frame;
            }
            finally
            {
                _waiting--;
                Drop();
            }
        }

        System.Collections.IEnumerator System.Collections.IEnumerable.GetEnumerator() => GetEnumerator();
    }

    /// <summary>
    /// Every fire from now on, kept until it is read, for a loop: waiting for the signal itself again and again gives only the first of
    /// several fires in one frame. Dispose it when done (<c>using</c>), or give an <paramref name="owner"/> that ends it.
    /// <code>
    /// using var grazes = Events.Graze.Stream();
    /// while (true)
    /// {
    ///     var (shot, x, y) = await grazes; // or: yield return grazes.Next(result);
    /// }
    /// </code>
    /// </summary>
    public SignalStream<T> Stream(ITaskOwner? owner = null) => new(this, owner);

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

/// <summary>
/// The fires of a signal since the stream was made (<see cref="Signal{T}.Stream"/>), kept until they are read, oldest first. A wait for
/// it ends at once while there is one, so a loop handles all of a frame's fires in that frame. (A loop that fires the signal it reads
/// never gets to the next frame.)
/// </summary>
public sealed class SignalStream<T> : IDisposable
{
    private readonly Queue<T> _fires = new();
    private readonly Signal<T>.Connection _connection;

    internal SignalStream(Signal<T> signal, ITaskOwner? owner) => _connection = signal.Connect(_fires.Enqueue, owner);

    /// <summary>How many fires have not been read yet.</summary>
    public int Count => _fires.Count;

    /// <summary>Takes the oldest fire not read yet, without waiting; false if there is none.</summary>
    public bool TryTake(out T value) => _fires.TryDequeue(out value!);

    /// <summary>
    /// Something to wait for: takes the oldest fire not read yet, or waits for the next one; its value goes into
    /// <paramref name="value"/> if one is given.
    /// </summary>
    public Yield Next(Result<T>? value = null) => Wait.Until(() =>
    {
        if (!TryTake(out T fire)) return false;
        value?.Set(fire);
        return true;
    });

    /// <summary>Lets an <c>async DanmakuTask</c> take the next fire: <c>var (shot, x, y) = await grazes;</c>.</summary>
    public SignalAwaiter<T> GetAwaiter()
    {
        var value = new Result<T>();
        return new SignalAwaiter<T>(Next(value), value);
    }

    /// <summary>Stops listening and forgets what was not read: a wait for it then never ends.</summary>
    public void Dispose()
    {
        _connection.Disconnect();
        _fires.Clear();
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

    /// <summary>See <see cref="Signal{T}.Stream"/>: every fire from now on, for a loop that must miss none.</summary>
    public SignalStream<Unit> Stream(ITaskOwner? owner = null) => _inner.Stream(owner);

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
/// <example>
/// <code>
/// Events.PlayerShootdown.Connect(() =&gt; Sound.PlaySe(ScriptDirectory + "down.wav"));
/// Events.ItemGet.Connect(got =&gt; Stage.AddScore(got.Type == ItemType.OneUp ? 1000 : 10), owner: Boss);
/// yield return Events.PlayerSpell.Next();   // a task waits for the next bomb
/// </code>
/// </example>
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

    /// <summary>
    /// Something is about to hit the player: <see cref="PlayerAttempt.Cancel"/> and it does not. The shot is still erased as after any
    /// touch (<see cref="Player.SetEraseShotOnHit"/>). Called every frame while something that stays (a laser, an enemy) touches the
    /// player; not while the player is invincible. Unlike the other events this is asked before it happens, in the middle of the frame.
    /// </summary>
    public static Signal<HitAttempt> PlayerHitting { get; } = new("Events.PlayerHitting");

    /// <summary>
    /// The deathbomb window ran out and the player is about to go down. With <see cref="MissAttempt.LifeCost"/> 0 it goes down but keeps
    /// the life (a last spell); cancelled, it plays on where it is. Asked before it happens, like <see cref="PlayerHitting"/>.
    /// </summary>
    public static Signal<MissAttempt> PlayerMissing { get; } = new("Events.PlayerMissing");

    /// <summary>
    /// A bomb is called, by the key or <see cref="Player.CallBomb"/>, even with none in stock: with <see cref="BombAttempt.Cost"/> 0 it
    /// goes off all the same. Not asked while bombing is forbidden or a bomb is active. Cancelled after a hit, the deathbomb window runs
    /// on. Asked before it happens, like <see cref="PlayerHitting"/>.
    /// </summary>
    public static Signal<BombAttempt> PlayerBombing { get; } = new("Events.PlayerBombing");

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
        PlayerHitting.DisconnectAll();
        PlayerMissing.DisconnectAll();
        PlayerBombing.DisconnectAll();
        ItemGet.DisconnectAll();
        ItemCollect.DisconnectAll();
        ItemCancel.DisconnectAll();
        PauseEnter.DisconnectAll();
        PauseLeave.DisconnectAll();
    }

    // How many attempts are being asked about: the engine is in the middle of the stage's frame, so the stage cannot be torn down
    private static int s_deciding;

    internal static void ThrowIfDeciding()
    {
        if (s_deciding > 0)
            throw new InvalidOperationException("A stage cannot be ended from a PlayerHitting, PlayerMissing or PlayerBombing listener: do it in a task, after a wait.");
    }

    // The engine asks before something happens to the player (kind: PlayerDecision::Kind): what it costs, or -1 for cancelled
    internal static double Decide(int kind, int hitObject, int hitType, double cost)
    {
        switch (kind)
        {
            case 0 when PlayerHitting.ListenerCount > 0:
                return Ask(PlayerHitting, new HitAttempt(StgObject.FromEvent(hitObject, (StageObjectKind)hitType)), _ => cost);
            case 1 when PlayerMissing.ListenerCount > 0:
                return Ask(PlayerMissing, new MissAttempt(cost), miss => miss.LifeCost);
            case 2 when PlayerBombing.ListenerCount > 0:
                return Ask(PlayerBombing, new BombAttempt(cost), bomb => bomb.Cost);
            default:
                return cost;
        }
    }

    private static double Ask<T>(Signal<T> signal, T attempt, Func<T, double> cost) where T : PlayerAttempt
    {
        s_deciding++;
        try
        {
            TaskManager.RunScriptCode(() => signal.Fire(attempt)); // tasks a listener adds start at once, as in any listener
        }
        finally
        {
            s_deciding--;
            attempt.Close();
        }
        return attempt.IsCancelled ? -1 : cost(attempt);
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
            // Counted whoever listens (they decide whether a spell card is captured), and first, so listeners see the new count
            case StageEventKind.PlayerShootdown:
                StageFramework.PlayerShootdowns++;
                PlayerShootdown.Fire();
                break;
            case StageEventKind.PlayerRebirth: PlayerRebirth.Fire(); break;
            case StageEventKind.PlayerSpell:
                StageFramework.PlayerBombs++;
                PlayerSpell.Fire();
                break;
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
