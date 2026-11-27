using System.Runtime.InteropServices;
using Danmakufu.Host;

namespace Danmakufu.Host.Tests;

public class StageEventTests
{
    private sealed class Recorder : StageEventHandler
    {
        public readonly List<string> Calls = [];

        // The test machine's culture must not decide how a float prints
        private static string Inv(FormattableString text) => FormattableString.Invariant(text);

        // Objects print as their type and handle (a test may read Handle: it can see the host's internals through a subclass cast)
        private static string Id(StgObject? obj) => obj is null ? "none" : $"{obj.GetType().Name}#{obj.GetHashCode()}";

        public override void OnShotDeleted(Shot shot, ShotDeleteEffect effect, int shotDataId, float x, float y) =>
            Calls.Add(Inv($"deleted {Id(shot)} {effect} {shotDataId} {x},{y}"));

        public override void OnPlayerShotDeleted(Shot shot, int shotDataId, StgObject? hit, float x, float y) =>
            Calls.Add(Inv($"pshot {Id(shot)} {shotDataId} hit {Id(hit)}"));

        public override void OnGraze(Shot shot, float x, float y) => Calls.Add(Inv($"graze {Id(shot)} {x},{y}"));

        public override void OnPlayerHit(StgObject? source) => Calls.Add($"hit by {Id(source)}");

        public override void OnPlayerShootdown() => Calls.Add("shootdown");

        public override void OnPlayerSpell() => throw new InvalidOperationException("a script bug");

        public override void OnItemGet(Item item, ItemType type, float x, float y) => Calls.Add($"item {Id(item)} {type}");

        public override void OnItemCollect(Item item, ItemType type, int collectType, float parameter) =>
            Calls.Add(Inv($"collect {Id(item)} {type} {collectType} {parameter}"));

        public override void OnItemCancel(Item item, ItemType type, int cancelType) => Calls.Add($"cancel {Id(item)} {type} {cancelType}");
    }

    private static StgEvent Event(
        StageEventKind kind, int objectId = -1, int a = 0, int b = 0, float x = 0, float y = 0, float value = 0,
        StageObjectKind hit = StageObjectKind.None) =>
        new() { Kind = kind, HitType = hit, ObjectId = objectId, A = a, B = b, X = x, Y = y, Value = value };

    [Fact]
    public void The_record_matches_the_native_layout()
    {
        // StgEvent in Common/StgEvents.hpp is 28 bytes: u16 type, u16 hitType, 3 x i32, 3 x f32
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
    public void Events_reach_the_matching_handler_with_their_fields()
    {
        var r = new Recorder();

        r.Dispatch(Event(StageEventKind.ShotDeleteFade, objectId: 2, a: 7, x: 1, y: 2));
        r.Dispatch(Event(StageEventKind.PlayerShotDeleted, objectId: 3, a: 4, b: 5, hit: StageObjectKind.EnemyBoss));
        r.Dispatch(Event(StageEventKind.PlayerShotDeleted, objectId: 3, a: 4, b: -1));
        r.Dispatch(Event(StageEventKind.Graze, objectId: 9, x: 10, y: 20));
        r.Dispatch(Event(StageEventKind.PlayerHit, b: 11, hit: StageObjectKind.CurveLaser));
        r.Dispatch(Event(StageEventKind.PlayerHit, b: -1));
        r.Dispatch(Event(StageEventKind.PlayerShootdown));
        r.Dispatch(Event(StageEventKind.ItemGet, objectId: 6, a: (int)ItemType.Power));
        r.Dispatch(Event(StageEventKind.ItemCollect, objectId: 6, a: (int)ItemType.Point, b: 2, value: 1.5f));
        r.Dispatch(Event(StageEventKind.ItemCancel, objectId: 6, a: (int)ItemType.Point, b: 3));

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
    public void A_throwing_handler_does_not_stop_the_events_after_it()
    {
        var r = new Recorder();

        r.Dispatch(Event(StageEventKind.PlayerSpell)); // OnPlayerSpell throws
        r.Dispatch(Event(StageEventKind.PlayerShootdown));

        Assert.Equal(["shootdown"], r.Calls);
    }

    [Fact]
    public void A_throwing_notification_is_caught_too()
    {
        var r = new Recorder();

        r.Notify("OnTimeout", () => throw new InvalidOperationException("a script bug"));
        r.Notify("OnPauseEnter", () => r.Calls.Add("after"));

        Assert.Equal(["after"], r.Calls);
    }

    [Fact]
    public void Unhandled_kinds_are_ignored()
    {
        var r = new Recorder();

        r.Dispatch(Event(StageEventKind.PlayerRebirth)); // not overridden: the base no-op
        r.Dispatch(Event((StageEventKind)999));

        Assert.Empty(r.Calls);
    }
}
