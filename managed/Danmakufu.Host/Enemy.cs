using System.Runtime.InteropServices;

namespace Danmakufu.Host;

/// <summary>
/// An enemy, created and driven by the native stage (Stg/StgHarness.hpp) - like
/// <see cref="Shot"/>/<see cref="Player"/>/<see cref="Item"/>, a separate native handle space
/// from <see cref="DanmakufuObject"/>. Unlike shots/items, an enemy has no built-in behavior at
/// all beyond life/damage bookkeeping and collision - movement, attack patterns, and death
/// handling are entirely up to the script (set <see cref="StgObject.Speed"/>/<see cref="StgObject.DirectionAngle"/>
/// every frame, or fire shots with <see cref="Shot.Fire(float, float, BulletStyle, Motion, Shape, ShotOwner)"/>, exactly matching how a real enemy
/// script would drive an <c>ObjEnemy</c>). <see cref="Life"/> defaults to 0 - set it right after
/// <see cref="Create"/>. An enemy has no hitbox at all until <see cref="Collider(Host.Collider?, Host.Collider?, Host.Collider?)"/>
/// attaches one.
/// </summary>
public sealed partial class Enemy : StgObject
{
    private Enemy(int handle) : base(handle) { }

    internal static Enemy FromHandle(int handle) => new(handle);

    /// <summary>isBoss only affects object-type bookkeeping (matches original Danmakufu's ObjEnemyBoss vs ObjEnemy) - movement/collision/rendering behave identically either way.</summary>
    public static Enemy Create(bool isBoss = false) => new(Stg_CreateEnemy(isBoss ? 1 : 0));

    public double Life
    {
        get => Stg_Enemy_GetLife(Handle);
        set => Stg_Enemy_SetLife(Handle, value);
    }

    public void AddLife(double delta) => Stg_Enemy_AddLife(Handle, delta);

    /// <summary>ObjEnemy_GetInfo(INFO_DAMAGE_PREVIOUS_FRAME): the life the enemy lost in the previous frame - positive after damage, negative after healing.</summary>
    public double LifeDelta => Stg_Enemy_GetLifeDelta(Handle);

    /// <summary>ObjEnemy_SetDamageRate: multipliers applied to damage from player shots / spells.</summary>
    public void SetDamageRate(double shot, double spell) => Stg_Enemy_SetDamageRate(Handle, shot, spell);

    public void SetAutoDelete(bool enable) => Stg_Enemy_SetAutoDelete(Handle, enable ? 1 : 0);

    /// <summary>GetAllEnemyID: every enemy on the stage.</summary>
    public static unsafe Enemy[] All()
    {
        int count;
        fixed (int* p = StageHandles.Buffer) count = Stg_GetAllEnemyId(p, StageHandles.Buffer.Length);
        return StageHandles.Wrap(count, FromHandle);
    }

    /// <summary>Whether this is a boss (it was made with <c>Create(isBoss: true)</c>); false once it is gone.</summary>
    public bool IsBoss => NativeKind == StageObjectKind.EnemyBoss;

    /// <summary>ObjEnemy_SetDeleteFrame: the enemy is deleted after this many frames.</summary>
    public void SetDeleteFrame(int frames) => Stg_Enemy_SetDeleteFrame(Handle, frames);

    /// <summary>ObjEnemy_SetMaximumDamage: the most life one frame can take, whatever hits.</summary>
    public void SetMaximumDamage(double damage) => Stg_Enemy_SetMaximumDamage(Handle, damage);

    /// <summary>ObjEnemy_AddLifeEx: <see cref="AddLife"/>, but a loss is held to the maximum damage for the frame.</summary>
    public void AddLifeLimited(double delta) => Stg_Enemy_AddLifeEx(Handle, delta);

    /// <summary>ObjEnemy_SetDamageRateByShotDataID: the damage rate of the player shots drawn with this graphic.</summary>
    public void SetDamageRateByShotData(int shotDataId, double rate) => Stg_Enemy_SetDamageRateByShotData(Handle, shotDataId, rate);

    /// <summary>
    /// ObjEnemy_SetEnableIntersectionPositionFetching: whether <see cref="Stage.NearestEnemyPosition"/> finds this enemy's hit areas.
    /// </summary>
    public void SetPositionFetching(bool enable) => Stg_Enemy_SetIntersectionPositionFetching(Handle, enable ? 1 : 0);

    /// <summary>SetEnemyAutoDeleteClip: how many pixels outside each side of the playfield an enemy may go before it is deleted.</summary>
    public static void SetAutoDeleteClip(int left, int top, int right, int bottom) =>
        Stg_SetEnemyAutoDeleteClip(left, top, right, bottom);

    /// <summary>ObjEnemy_GetInfo(INFO_DAMAGE_RATE): the damage rates set with <see cref="SetDamageRate"/>.</summary>
    public (double Shot, double Spell) DamageRate => (Stg_Enemy_GetDamageRateShot(Handle), Stg_Enemy_GetDamageRateSpell(Handle));

    /// <summary>ObjEnemy_GetInfo(INFO_SHOT_HIT_COUNT): how many player shots hit the enemy this frame.</summary>
    public int ShotHitCount => Stg_Enemy_GetShotHitCount(Handle);

    /// <summary>
    /// GetEnemyIntersectionPositionByIdA1 / A2: the centres of this enemy's hit areas. Given a point, nearest to it first; without
    /// one, in the order they were set. Empty when position fetching is off.
    /// </summary>
    public (float X, float Y)[] HitPositions((float X, float Y)? nearest = null) => Positions(Handle, nearest);

    /// <summary>GetAllEnemyIntersectionPosition: the centres of every enemy's hit areas (see <see cref="HitPositions"/>).</summary>
    public static (float X, float Y)[] AllHitPositions((float X, float Y)? nearest = null) => Positions(-1, nearest);

    private static unsafe (float X, float Y)[] Positions(int handle, (float X, float Y)? nearest)
    {
        var flat = new float[4096 * 2];
        var (x, y) = nearest ?? (0, 0);
        int found;
        fixed (float* p = flat) found = Stg_Enemy_GetHitPositions(handle, x, y, nearest is null ? 0 : 1, p, 4096);
        var positions = new (float X, float Y)[Math.Max(found, 0)];
        for (int i = 0; i < positions.Length; i++) positions[i] = (flat[2 * i], flat[2 * i + 1]);
        return positions;
    }
}
