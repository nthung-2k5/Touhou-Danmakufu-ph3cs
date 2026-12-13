using System.Runtime.InteropServices;

namespace Danmakufu.Host;

/// <summary>What happened on the stage: the old <c>EV_*</c> numbers. Each arrives as a signal of <see cref="Events"/>.</summary>
public enum StageEventKind : ushort
{
    /// <summary>An enemy shot was removed at once (<c>EV_DELETE_SHOT_IMMEDIATE</c>; <see cref="Events.ShotDeleted"/>).</summary>
    ShotDeleteImmediate = 1,
    /// <summary>An enemy shot was faded out (<c>EV_DELETE_SHOT_FADE</c>; <see cref="Events.ShotDeleted"/>).</summary>
    ShotDeleteFade,
    /// <summary>An enemy shot was turned into an item (<c>EV_DELETE_SHOT_TO_ITEM</c>; <see cref="Events.ShotDeleted"/>).</summary>
    ShotDeleteToItem,
    /// <summary>A shot of the player ended (<c>EV_DELETE_SHOT_PLAYER</c>; <see cref="Events.PlayerShotDeleted"/>).</summary>
    PlayerShotDeleted,
    /// <summary>The player grazed a shot (<c>EV_GRAZE</c>; <see cref="Events.Graze"/>).</summary>
    Graze,
    /// <summary>The player was hit (<c>EV_HIT</c>; <see cref="Events.PlayerHit"/>).</summary>
    PlayerHit,
    /// <summary>The player lost a life (<c>EV_PLAYER_SHOOTDOWN</c>; <see cref="Events.PlayerShootdown"/>).</summary>
    PlayerShootdown,
    /// <summary>The player came back (<c>EV_PLAYER_REBIRTH</c>; <see cref="Events.PlayerRebirth"/>).</summary>
    PlayerRebirth,
    /// <summary>The player bombed (<c>EV_PLAYER_SPELL</c>; <see cref="Events.PlayerSpell"/>).</summary>
    PlayerSpell,
    /// <summary>The player touched an item (<c>EV_GET_ITEM</c>; <see cref="Events.ItemGet"/>).</summary>
    ItemGet,
    /// <summary>An item started flying to the player (<c>EV_COLLECT_ITEM</c>; <see cref="Events.ItemCollect"/>).</summary>
    ItemCollect,
    /// <summary>An item stopped flying to the player (<c>EV_CANCEL_ITEM</c>; <see cref="Events.ItemCancel"/>).</summary>
    ItemCancel,
}

/// <summary>The kinds of stage object an event can name. Mirrors the stage's part of TypeObject (Graphics/Types.hpp).</summary>
internal enum StageObjectKind : ushort
{
    None = 0,
    Player = 128,
    SpellManage,
    Spell,
    Enemy,
    EnemyBoss,
    EnemyBossScene,
    Shot,
    LooseLaser,
    StraightLaser,
    CurveLaser,
    ShotPattern,
    Item,
}

/// <summary>One record of the native event queue. Mirrors StgEvent (Stg/StgEvents.hpp) field for field.</summary>
[StructLayout(LayoutKind.Sequential)]
internal struct StgEvent
{
    public StageEventKind Kind;
    public StageObjectKind HitType; // what the object B is, where B is one
    public int ObjectId;
    public int A;
    public int B;
    public float X;
    public float Y;
    public float Value;
}

/// <summary>Calls script code the engine hands control to (a boss step's lifecycle methods); one that throws is logged and the stage goes on.</summary>
internal static class ScriptCall
{
    public static void Guarded(object owner, string name, Action call)
    {
        try
        {
            call();
        }
        catch (Exception ex)
        {
            ScriptLog.Error($"{name} of {owner.GetType().Name}", ex);
        }
    }
}

/// <summary>The native stage's event queue (Stg/StgEvents.hpp).</summary>
internal static partial class StageEvents
{
    /// <summary>Moves up to <paramref name="buffer"/>.Length pending events (oldest first) into it; returns how many.</summary>
    public static int Drain(StgEvent[] buffer)
    {
        unsafe
        {
            fixed (StgEvent* p = buffer) return Stg_DrainEvents(p, buffer.Length);
        }
    }
}
