using System.Runtime.InteropServices;

namespace Danmakufu.Host;

/// <summary>What happened on the stage. Mirrors StgEventType (Common/StgEvents.hpp).</summary>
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

/// <summary>One record of the native event queue. Mirrors StgEvent (Common/StgEvents.hpp) field for field.</summary>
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

/// <summary>
/// What a stage script (or player script) can react to - the old language's <c>@Event</c> handlers. The stage drains the
/// native event queue once a frame, before the scripts' tasks run, and calls the matching method on the running stage
/// script, the active boss step and the player. Override only the ones you care about; a handler that throws is logged
/// and does not stop the stage.
/// <para>
/// The objects handlers are given may already be deleted, since events are handled a frame after they happen: check
/// <see cref="StgObject.IsDeleted"/> before relying on one. A deleted object stays deleted - its methods do nothing, and it
/// never comes to mean another object. Two wrappers of the same object are equal.
/// </para>
/// </summary>
public abstract class StageEventHandler
{
    /// <summary>
    /// An enemy shot ended (a laser reports several times, once for each item spot along it). <paramref name="shot"/> is on its way out:
    /// use it to recognise a shot of your own (<c>shot == _bigBall</c>, or as a dictionary key), and the other arguments for what and
    /// where it was.
    /// </summary>
    public virtual void OnShotDeleted(Shot shot, ShotDeleteEffect effect, int shotDataId, float x, float y) { }

    /// <summary>
    /// A shot of the player ended; <paramref name="shot"/> is on its way out. <paramref name="hit"/> is what it hit - an
    /// <see cref="Enemy"/> or an enemy <see cref="Shot"/> - or null if it just ran out.
    /// </summary>
    public virtual void OnPlayerShotDeleted(Shot shot, int shotDataId, StgObject? hit, float x, float y) { }

    /// <summary>The player grazed an enemy shot (once per shot).</summary>
    public virtual void OnGraze(Shot shot, float x, float y) { }

    /// <summary>
    /// The player was hit and now has the deathbomb window. <paramref name="source"/> is the enemy <see cref="Shot"/> or the
    /// <see cref="Enemy"/> that did it, or null if unknown. A shot is usually deleted by the hit.
    /// </summary>
    public virtual void OnPlayerHit(StgObject? source) { }

    /// <summary>The deathbomb window ran out: the player lost a life.</summary>
    public virtual void OnPlayerShootdown() { }

    /// <summary>The player is back in play after losing a life.</summary>
    public virtual void OnPlayerRebirth() { }

    /// <summary>The Bomb key made the player use a bomb (stock already reduced, a deathbomb already honoured). The player script performs it and calls <see cref="Player.EndSpell"/> when it is over.</summary>
    public virtual void OnPlayerSpell() { }

    /// <summary>The player touched an item; <paramref name="item"/> is being used up.</summary>
    public virtual void OnItemGet(Item item, ItemType type, float x, float y) { }

    /// <summary>An item started flying to the player (<paramref name="collectType"/> is the native CollectType).</summary>
    public virtual void OnItemCollect(Item item, ItemType type, int collectType, float parameter) { }

    /// <summary>An item was cancelled (<paramref name="cancelType"/> is the native CancelType).</summary>
    public virtual void OnItemCancel(Item item, ItemType type, int cancelType) { }

    /// <summary>
    /// The pause menu came up (EV_PAUSE_ENTER); the stage is held. Only the engine's own pause menu sends this: not a package that handles the
    /// pause key itself. This is not a stage frame and a replay never pauses, so change nothing the game depends on here: no gameplay state,
    /// no gameplay random numbers, no tasks that do either. Sound and looks are fine.
    /// </summary>
    public virtual void OnPauseEnter() { }

    /// <summary>
    /// The player chose to carry on and the stage is running again (EV_PAUSE_LEAVE). Not sent when the pause menu stops or restarts the
    /// stage. The limits of <see cref="OnPauseEnter"/> apply.
    /// </summary>
    public virtual void OnPauseLeave() { }

    /// <summary>Calls a handler that is not a queued stage event; like those, one that throws is logged and the stage goes on.</summary>
    internal void Notify(string name, Action handler)
    {
        try
        {
            handler();
        }
        catch (Exception ex)
        {
            ScriptLog.Error($"{name} handler of {GetType().Name}", ex);
        }
    }

    internal void Dispatch(in StgEvent e)
    {
        try
        {
            switch (e.Kind)
            {
                case StageEventKind.ShotDeleteImmediate:
                    OnShotDeleted(Shot.FromHandle(e.ObjectId), ShotDeleteEffect.Immediate, e.A, e.X, e.Y);
                    break;
                case StageEventKind.ShotDeleteFade:
                    OnShotDeleted(Shot.FromHandle(e.ObjectId), ShotDeleteEffect.Fade, e.A, e.X, e.Y);
                    break;
                case StageEventKind.ShotDeleteToItem:
                    OnShotDeleted(Shot.FromHandle(e.ObjectId), ShotDeleteEffect.ConvertToItem, e.A, e.X, e.Y);
                    break;
                case StageEventKind.PlayerShotDeleted:
                    OnPlayerShotDeleted(Shot.FromHandle(e.ObjectId), e.A, StgObject.FromEvent(e.B, e.HitType), e.X, e.Y);
                    break;
                case StageEventKind.Graze: OnGraze(Shot.FromHandle(e.ObjectId), e.X, e.Y); break;
                case StageEventKind.PlayerHit: OnPlayerHit(StgObject.FromEvent(e.B, e.HitType)); break;
                case StageEventKind.PlayerShootdown: OnPlayerShootdown(); break;
                case StageEventKind.PlayerRebirth: OnPlayerRebirth(); break;
                case StageEventKind.PlayerSpell: OnPlayerSpell(); break;
                case StageEventKind.ItemGet: OnItemGet(Item.FromHandle(e.ObjectId), (ItemType)e.A, e.X, e.Y); break;
                case StageEventKind.ItemCollect: OnItemCollect(Item.FromHandle(e.ObjectId), (ItemType)e.A, e.B, e.Value); break;
                case StageEventKind.ItemCancel: OnItemCancel(Item.FromHandle(e.ObjectId), (ItemType)e.A, e.B); break;
            }
        }
        catch (Exception ex)
        {
            ScriptLog.Error($"{e.Kind} handler of {GetType().Name}", ex);
        }
    }
}

/// <summary>The native stage's event queue (Common/StgEvents.hpp).</summary>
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
