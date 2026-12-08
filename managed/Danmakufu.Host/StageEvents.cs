using System.Runtime.InteropServices;

namespace Danmakufu.Host;

/// <summary>What happened on the stage. Mirrors StgEventType (Stg/StgEvents.hpp).</summary>
public enum StageEventKind : ushort
{
    ShotDeleteImmediate = 1,
    ShotDeleteFade,
    ShotDeleteToItem,
    PlayerShotDeleted,
    Graze,
    PlayerHit,
    PlayerShootdown,
    PlayerRebirth,
    PlayerSpell,
    ItemGet,
    ItemCollect,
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
