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

        public override void OnShotDeleted(ShotDeleteEffect effect, int shotDataId, float x, float y) =>
            Calls.Add(Inv($"shot {effect} {shotDataId} {x},{y}"));

        public override void OnPlayerShotDeleted(int shotHandle, int shotDataId, int hitObject, float x, float y) =>
            Calls.Add(Inv($"pshot {shotHandle} {shotDataId} {hitObject}"));

        public override void OnGraze(int shotHandle, float x, float y) => Calls.Add(Inv($"graze {shotHandle} {x},{y}"));

        public override void OnPlayerHit(int hitObject) => Calls.Add(Inv($"hit {hitObject}"));

        public override void OnPlayerShootdown() => Calls.Add("shootdown");

        public override void OnPlayerSpell() => throw new InvalidOperationException("a script bug");

        public override void OnItemGet(int itemHandle, ItemType type, float x, float y) =>
            Calls.Add(Inv($"item {itemHandle} {type}"));

        public override void OnItemCollect(int itemHandle, ItemType type, int collectType, float parameter) =>
            Calls.Add(Inv($"collect {itemHandle} {type} {collectType} {parameter}"));
    }

    private static StgEvent Event(StageEventKind kind, int objectId = -1, int a = 0, int b = 0, float x = 0, float y = 0, float value = 0) =>
        new() { Kind = kind, ObjectId = objectId, A = a, B = b, X = x, Y = y, Value = value };

    [Fact]
    public void The_record_matches_the_native_layout()
    {
        // StgEvent in Common/StgEvents.hpp is 28 bytes: u16 type, u16 reserved, 3 x i32, 3 x f32
        Assert.Equal(28, Marshal.SizeOf<StgEvent>());
        Assert.Equal(0, (int)Marshal.OffsetOf<StgEvent>(nameof(StgEvent.Kind)));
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

        r.Dispatch(Event(StageEventKind.ShotDeleteFade, a: 7, x: 1, y: 2));
        r.Dispatch(Event(StageEventKind.PlayerShotDeleted, objectId: 3, a: 4, b: 5));
        r.Dispatch(Event(StageEventKind.Graze, objectId: 9, x: 10, y: 20));
        r.Dispatch(Event(StageEventKind.PlayerHit, b: 11));
        r.Dispatch(Event(StageEventKind.PlayerShootdown));
        r.Dispatch(Event(StageEventKind.ItemGet, objectId: 6, a: (int)ItemType.Power));
        r.Dispatch(Event(StageEventKind.ItemCollect, objectId: 6, a: (int)ItemType.Point, b: 2, value: 1.5f));

        Assert.Equal(
            [
                "shot Fade 7 1,2", "pshot 3 4 5", "graze 9 10,20", "hit 11", "shootdown",
                "item 6 Power", "collect 6 Point 2 1.5",
            ],
            r.Calls);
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
    public void Unhandled_kinds_are_ignored()
    {
        var r = new Recorder();

        r.Dispatch(Event(StageEventKind.PlayerRebirth)); // not overridden: the base no-op
        r.Dispatch(Event((StageEventKind)999));

        Assert.Empty(r.Calls);
    }
}
