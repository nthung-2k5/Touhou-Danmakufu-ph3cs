using System.Runtime.InteropServices;
using Danmakufu.Host;

namespace Danmakufu.Host.Tests;

/// <summary>The stage's events reach scripts as signals only (Events). These fire the static signals, so they run on their own.</summary>
[CollectionDefinition("StageEvents", DisableParallelization = true)]
[Collection("StageEvents")]
public class StageEventTests : IDisposable
{
    // Connects a listener to every stage event and records what it hears
    private sealed class Recorder
    {
        public readonly List<string> Calls = [];

        // The test machine's culture must not decide how a float prints
        private static string Inv(FormattableString text) => FormattableString.Invariant(text);

        // Objects print as their type and handle
        private static string Id(StgObject? obj) => obj is null ? "none" : $"{obj.GetType().Name}#{obj.GetHashCode()}";

        public Recorder()
        {
            Events.ShotDeleted.Connect(e => Calls.Add(Inv($"deleted {Id(e.Shot)} {e.Effect} {e.ShotDataId} {e.X},{e.Y}")));
            Events.PlayerShotDeleted.Connect(e => Calls.Add(Inv($"pshot {Id(e.Shot)} {e.ShotDataId} hit {Id(e.Hit)}")));
            Events.Graze.Connect(e => Calls.Add(Inv($"graze {Id(e.Shot)} {e.X},{e.Y}")));
            Events.PlayerHit.Connect(source => Calls.Add($"hit by {Id(source)}"));
            Events.PlayerShootdown.Connect(() => Calls.Add("shootdown"));
            Events.PlayerSpell.Connect(() => throw new InvalidOperationException("a script bug"));
            Events.ItemGet.Connect(e => Calls.Add($"item {Id(e.Item)} {e.Type}"));
            Events.ItemCollect.Connect(e => Calls.Add(Inv($"collect {Id(e.Item)} {e.Type} {e.CollectType} {e.Parameter}")));
            Events.ItemCancel.Connect(e => Calls.Add($"cancel {Id(e.Item)} {e.Type} {e.CancelType}"));
        }
    }

    public StageEventTests() => Events.Reset();

    public void Dispose() => Events.Reset();

    private static StgEvent Event(
        StageEventKind kind, int objectId = -1, int a = 0, int b = 0, float x = 0, float y = 0, float value = 0,
        StageObjectKind hit = StageObjectKind.None) =>
        new() { Kind = kind, HitType = hit, ObjectId = objectId, A = a, B = b, X = x, Y = y, Value = value };

    [Fact]
    public void The_record_matches_the_native_layout()
    {
        // StgEvent in Stg/StgEvents.hpp is 28 bytes: u16 type, u16 hitType, 3 x i32, 3 x f32
        Assert.Equal(28, Marshal.SizeOf<StgEvent>());
        Assert.Equal(0, (int)Marshal.OffsetOf<StgEvent>(nameof(StgEvent.Kind)));
        Assert.Equal(2, (int)Marshal.OffsetOf<StgEvent>(nameof(StgEvent.HitType)));
        Assert.Equal(4, (int)Marshal.OffsetOf<StgEvent>(nameof(StgEvent.ObjectId)));
        Assert.Equal(8, (int)Marshal.OffsetOf<StgEvent>(nameof(StgEvent.A)));
        Assert.Equal(12, (int)Marshal.OffsetOf<StgEvent>(nameof(StgEvent.B)));
        Assert.Equal(16, (int)Marshal.OffsetOf<StgEvent>(nameof(StgEvent.X)));
        Assert.Equal(24, (int)Marshal.OffsetOf<StgEvent>(nameof(StgEvent.Value)));
    }

    [Fact]
    public void Events_reach_the_listeners_of_their_signal_with_their_fields()
    {
        var r = new Recorder();

        Events.Fire(Event(StageEventKind.ShotDeleteFade, objectId: 2, a: 7, x: 1, y: 2));
        Events.Fire(Event(StageEventKind.PlayerShotDeleted, objectId: 3, a: 4, b: 5, hit: StageObjectKind.EnemyBoss));
        Events.Fire(Event(StageEventKind.PlayerShotDeleted, objectId: 3, a: 4, b: -1));
        Events.Fire(Event(StageEventKind.Graze, objectId: 9, x: 10, y: 20));
        Events.Fire(Event(StageEventKind.PlayerHit, b: 11, hit: StageObjectKind.CurveLaser));
        Events.Fire(Event(StageEventKind.PlayerHit, b: -1));
        Events.Fire(Event(StageEventKind.PlayerShootdown));
        Events.Fire(Event(StageEventKind.ItemGet, objectId: 6, a: (int)ItemType.Power));
        Events.Fire(Event(StageEventKind.ItemCollect, objectId: 6, a: (int)ItemType.Point, b: 2, value: 1.5f));
        Events.Fire(Event(StageEventKind.ItemCancel, objectId: 6, a: (int)ItemType.Point, b: 3));

        Assert.Equal(
            [
                "deleted Shot#2 Fade 7 1,2", "pshot Shot#3 4 hit Enemy#5", "pshot Shot#3 4 hit none", "graze Shot#9 10,20",
                "hit by Shot#11", "hit by none", "shootdown", "item Item#6 Power", "collect Item#6 Point 2 1.5",
                "cancel Item#6 Point 3",
            ],
            r.Calls);
    }

    [Fact]
    public void Wrappers_of_the_same_object_are_equal()
    {
        Shot a = Shot.FromHandle(40), again = Shot.FromHandle(40), other = Shot.FromHandle(41);

        Assert.NotSame(a, again);
        Assert.True(a == again);
        Assert.False(a != again);
        Assert.True(a != other);
        Assert.False(a == null);
        Assert.True((Shot?)null == null);

        StgObject? asBase = StgObject.FromEvent(40, StageObjectKind.Shot);
        Assert.True(a == asBase); // across the static types a script may hold them as
        var notes = new Dictionary<Shot, string> { [a] = "mine" };
        Assert.Equal("mine", notes[again]);
        Assert.False(notes.ContainsKey(other));
    }

    [Theory]
    [InlineData(StageObjectKind.Shot, typeof(Shot))]
    [InlineData(StageObjectKind.LooseLaser, typeof(Shot))]
    [InlineData(StageObjectKind.StraightLaser, typeof(Shot))]
    [InlineData(StageObjectKind.CurveLaser, typeof(Shot))]
    [InlineData(StageObjectKind.Enemy, typeof(Enemy))]
    [InlineData(StageObjectKind.EnemyBoss, typeof(Enemy))]
    [InlineData(StageObjectKind.None, null)]
    [InlineData(StageObjectKind.Spell, null)]
    public void A_hit_object_gets_the_wrapper_of_its_kind(object kind, Type? wrapper) // object: the enum is internal
    {
        Assert.Equal(wrapper, StgObject.FromEvent(1, (StageObjectKind)kind)?.GetType());
        Assert.Null(StgObject.FromEvent(-1, (StageObjectKind)kind));
    }

    [Fact]
    public void A_throwing_listener_does_not_stop_the_events_after_it()
    {
        var r = new Recorder();

        Events.Fire(Event(StageEventKind.PlayerSpell)); // its listener throws
        Events.Fire(Event(StageEventKind.PlayerShootdown));

        Assert.Equal(["shootdown"], r.Calls);
    }

    [Fact]
    public void A_stage_start_drops_every_listener()
    {
        var r = new Recorder();
        Events.Reset();

        Events.Fire(Event(StageEventKind.PlayerShootdown));
        Events.PauseEnter.Fire();

        Assert.Empty(r.Calls);
    }

    [Fact]
    public void Unheard_kinds_are_ignored()
    {
        var r = new Recorder();

        Events.Fire(Event(StageEventKind.PlayerRebirth)); // no listener
        Events.Fire(Event((StageEventKind)999));

        Assert.Empty(r.Calls);
    }
}
