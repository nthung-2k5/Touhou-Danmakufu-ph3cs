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

/// <summary>One record of the native event queue. Mirrors StgEvent (Common/StgEvents.hpp) field for field.</summary>
[StructLayout(LayoutKind.Sequential)]
internal struct StgEvent
{
    public StageEventKind Kind;
    public ushort Reserved;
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
/// </summary>
public abstract class StageEventHandler
{
    /// <summary>An enemy shot ended: <paramref name="shotDataId"/> is its graphic, <paramref name="effect"/> how it was removed.</summary>
    public virtual void OnShotDeleted(ShotDeleteEffect effect, int shotDataId, float x, float y) { }

    /// <summary>A shot of the player ended; <paramref name="hitObject"/> is what it hit (-1: nothing, it just ran out).</summary>
    public virtual void OnPlayerShotDeleted(int shotHandle, int shotDataId, int hitObject, float x, float y) { }

    /// <summary>The player grazed an enemy shot (once per shot).</summary>
    public virtual void OnGraze(int shotHandle, float x, float y) { }

    /// <summary>The player was hit and now has the deathbomb window; <paramref name="hitObject"/> is the shot or enemy (-1: unknown).</summary>
    public virtual void OnPlayerHit(int hitObject) { }

    /// <summary>The deathbomb window ran out: the player lost a life.</summary>
    public virtual void OnPlayerShootdown() { }

    /// <summary>The player is back in play after losing a life.</summary>
    public virtual void OnPlayerRebirth() { }

    /// <summary>The Bomb key made the player use a bomb (stock already reduced, a deathbomb already honoured). The player script performs it and calls <see cref="Player.EndSpell"/> when it is over.</summary>
    public virtual void OnPlayerSpell() { }

    /// <summary>The player touched an item.</summary>
    public virtual void OnItemGet(int itemHandle, ItemType type, float x, float y) { }

    /// <summary>An item started flying to the player (<paramref name="collectType"/> is the native CollectType).</summary>
    public virtual void OnItemCollect(int itemHandle, ItemType type, int collectType, float parameter) { }

    /// <summary>An item was cancelled (<paramref name="cancelType"/> is the native CancelType).</summary>
    public virtual void OnItemCancel(int itemHandle, ItemType type, int cancelType) { }

    internal void Dispatch(in StgEvent e)
    {
        try
        {
            switch (e.Kind)
            {
                case StageEventKind.ShotDeleteImmediate:
                    OnShotDeleted(ShotDeleteEffect.Immediate, e.A, e.X, e.Y);
                    break;
                case StageEventKind.ShotDeleteFade:
                    OnShotDeleted(ShotDeleteEffect.Fade, e.A, e.X, e.Y);
                    break;
                case StageEventKind.ShotDeleteToItem:
                    OnShotDeleted(ShotDeleteEffect.ConvertToItem, e.A, e.X, e.Y);
                    break;
                case StageEventKind.PlayerShotDeleted: OnPlayerShotDeleted(e.ObjectId, e.A, e.B, e.X, e.Y); break;
                case StageEventKind.Graze: OnGraze(e.ObjectId, e.X, e.Y); break;
                case StageEventKind.PlayerHit: OnPlayerHit(e.B); break;
                case StageEventKind.PlayerShootdown: OnPlayerShootdown(); break;
                case StageEventKind.PlayerRebirth: OnPlayerRebirth(); break;
                case StageEventKind.PlayerSpell: OnPlayerSpell(); break;
                case StageEventKind.ItemGet: OnItemGet(e.ObjectId, (ItemType)e.A, e.X, e.Y); break;
                case StageEventKind.ItemCollect: OnItemCollect(e.ObjectId, (ItemType)e.A, e.B, e.Value); break;
                case StageEventKind.ItemCancel: OnItemCancel(e.ObjectId, (ItemType)e.A, e.B); break;
            }
        }
        catch (Exception ex)
        {
            Console.Error.WriteLine($"{e.Kind} handler of {GetType().Name} threw: {ex}");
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

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static unsafe partial int Stg_DrainEvents(StgEvent* buffer, int capacity);
}
