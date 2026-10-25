using System.Runtime.InteropServices;

namespace Danmakufu.Host;

/// <summary>
/// An enemy, created and driven by the native, VM-free StgHarness (Common/StgHarness.hpp) - like
/// <see cref="Shot"/>/<see cref="Player"/>/<see cref="Item"/>, a separate native handle space
/// from <see cref="DanmakufuObject"/>. Unlike shots/items, an enemy has no built-in behavior at
/// all beyond life/damage bookkeeping and collision - movement, attack patterns, and death
/// handling are entirely up to the script (set <see cref="Speed"/>/<see cref="DirectionAngle"/>
/// every frame, or spawn shots via <see cref="Shot.CreateA1"/>, exactly matching how a real enemy
/// script would drive an <c>ObjEnemy</c>). <see cref="Life"/> defaults to 0 - set it right after
/// <see cref="Create"/>. An enemy has no hitbox at all until <see cref="AddIntersectionCircle"/>
/// is called at least once.
/// </summary>
public sealed partial class Enemy : StgObject
{
    private Enemy(int handle) : base(handle) { }

    /// <summary>isBoss only affects object-type bookkeeping (matches original Danmakufu's ObjEnemyBoss vs ObjEnemy) - movement/collision/rendering behave identically either way.</summary>
    public static Enemy Create(bool isBoss = false) => new(Stg_CreateEnemy(isBoss ? 1 : 0));

    /// <summary>Adds a circular hitbox at (offsetX, offsetY) relative to the enemy's own position, tracked automatically as it moves. Call at least once - an enemy with none never collides with anything.</summary>
    public void AddIntersectionCircle(float offsetX, float offsetY, float radius) =>
        Stg_Enemy_AddIntersectionCircle(Handle, offsetX, offsetY, radius);


    public double Life
    {
        get => Stg_Enemy_GetLife(Handle);
        set => Stg_Enemy_SetLife(Handle, value);
    }

    public void AddLife(double delta) => Stg_Enemy_AddLife(Handle, delta);

    /// <summary>How much Life changed last frame - negative means it took damage since the previous frame, useful for reacting to hits without polling Life yourself every frame.</summary>
    public double LifeDelta => Stg_Enemy_GetLifeDelta(Handle);

    /// <summary>
    /// ObjEnemy_SetIntersectionCircleToShot: where player shots can hit this enemy, in absolute stage coordinates.
    /// Valid for the current frame only - call it every frame, like the original.
    /// </summary>
    public void SetIntersectionCircleToShot(float x, float y, float radius) =>
        Stg_Enemy_SetIntersectionCircleToShot(Handle, x, y, radius);

    /// <summary>ObjEnemy_SetIntersectionCircleToPlayer: the body-contact area that hurts the player. Call every frame.</summary>
    public void SetIntersectionCircleToPlayer(float x, float y, float radius) =>
        Stg_Enemy_SetIntersectionCircleToPlayer(Handle, x, y, radius);

    /// <summary>ObjEnemy_SetDamageRate: multipliers applied to damage from player shots / spells.</summary>
    public void SetDamageRate(double shot, double spell) => Stg_Enemy_SetDamageRate(Handle, shot, spell);

    public void SetAutoDelete(bool enable) => Stg_Enemy_SetAutoDelete(Handle, enable ? 1 : 0);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial int Stg_CreateEnemy(int isBoss);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Stg_Enemy_SetIntersectionCircleToShot(int handle, float x, float y, float radius);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Stg_Enemy_SetIntersectionCircleToPlayer(int handle, float x, float y, float radius);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Stg_Enemy_SetDamageRate(int handle, double rateShot, double rateSpell);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Stg_Enemy_AddIntersectionCircle(int handle, float offsetX, float offsetY, float radius);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial double Stg_Enemy_GetLife(int handle);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Stg_Enemy_SetLife(int handle, double life);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Stg_Enemy_AddLife(int handle, double delta);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial double Stg_Enemy_GetLifeDelta(int handle);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Stg_Enemy_SetAutoDelete(int handle, int enable);

}
