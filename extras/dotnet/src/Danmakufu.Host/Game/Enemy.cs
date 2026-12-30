using System.Runtime.InteropServices;

namespace Danmakufu;

/// <summary>
/// An enemy or a boss (the old <c>ObjEnemy_*</c> functions), a stage object like <see cref="Shot"/> and <see cref="Item"/>. Apart from
/// its life, damage and hits it does nothing by itself: the script moves it (<see cref="StgObject.MoveTo"/>, <see cref="StgObject.Move"/>,
/// <see cref="StgObject.Speed"/>) and fires its shots. <see cref="Life"/> is 0 until set, and an enemy hits nothing until
/// <see cref="Collider(Danmakufu.Collider?, Danmakufu.Collider?, Danmakufu.Collider?)"/> attaches its shapes. A boss step gets its bosses made for it
/// (<see cref="BossStep.Bosses"/>).
/// </summary>
/// <example>
/// <code>
/// Enemy fairy = Enemy.Create();
/// fairy.SetTexture(ScriptDirectory + "fairy.png");
/// fairy.SetSourceRect(new RectF(0, 0, 32, 32));
/// fairy.SetDestCenter();
/// fairy.X = 192;
/// fairy.Y = -16;
/// fairy.Life = 30;
/// fairy.Collider(both: Collider.Circle(16));
/// fairy.MoveToAtSpeed(192, 100, 2);
/// yield return fairy.Defeated;
/// fairy.Delete();   // an enemy stays until its script deletes it
/// </code>
/// </example>
public sealed partial class Enemy : StgSpriteObject
{
    private Enemy(int handle) : base(handle) { }

    internal static Enemy FromHandle(int handle) => new(handle);

    /// <summary>isBoss only affects object-type bookkeeping (matches original Danmakufu's ObjEnemyBoss vs ObjEnemy) - movement/collision/rendering behave identically either way.</summary>
    public static Enemy Create(bool isBoss = false) => new(Stg_CreateEnemy(isBoss ? 1 : 0));

    /// <summary>ObjEnemy_SetLife / ObjEnemy_GetInfo(INFO_LIFE): the enemy's life. It is down when this reaches 0.</summary>
    public double Life
    {
        get => Stg_Enemy_GetLife(Handle);
        set => Stg_Enemy_SetLife(Handle, value);
    }

    /// <summary>ObjEnemy_AddLife: adds <paramref name="delta"/> to its life (negative to damage it).</summary>
    public void AddLife(double delta) => Stg_Enemy_AddLife(Handle, delta);

    /// <summary>ObjEnemy_GetInfo(INFO_DAMAGE_PREVIOUS_FRAME): the life the enemy lost in the previous frame - positive after damage, negative after healing.</summary>
    public double LifeDelta => Stg_Enemy_GetLifeDelta(Handle);

    /// <summary>ObjEnemy_SetDamageRate: multipliers applied to damage from player shots / spells: 1 (the default) is full damage, 0.1 a tenth (ph3 counted to 100).</summary>
    public void SetDamageRate(double shot, double spell) => Stg_Enemy_SetDamageRate(Handle, shot, spell);

    /// <summary>ObjEnemy_SetAutoDelete: whether the enemy is deleted once it leaves the delete area around the stage frame (<see cref="SetAutoDeleteClip"/>). Off at first.</summary>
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
