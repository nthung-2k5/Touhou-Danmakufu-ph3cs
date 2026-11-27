namespace Danmakufu.Host;

/// <summary>What touches what (the old <c>ObjCol_*</c>), for shots, enemies, the player and bomb areas.</summary>
public abstract partial class StgObject
{
    /// <summary>ObjCol_IsIntersected: whether something touched this object last frame.</summary>
    public bool IsIntersected => Stg_Col_IsIntersected(Handle) != 0;

    /// <summary>ObjCol_GetIntersectedCount: how many times it was touched last frame.</summary>
    public int IntersectedCount => Stg_Col_GetIntersectedCount(Handle);

    /// <summary>ObjCol_GetListOfIntersectedEnemyID: the enemies that touched this object last frame.</summary>
    public unsafe Enemy[] IntersectedEnemies()
    {
        int count;
        fixed (int* p = StageHandles.Buffer) count = Stg_Col_GetIntersectedEnemies(Handle, p, StageHandles.Buffer.Length);
        return StageHandles.Wrap(count, Enemy.FromHandle);
    }

    /// <summary>
    /// ObjCol_GetListOfIntersectedShotID: the shots of <paramref name="owner"/> (<see cref="ShotOwner.Player"/> or
    /// <see cref="ShotOwner.Enemy"/>) that touched this object last frame.
    /// </summary>
    public unsafe Shot[] IntersectedShots(ShotOwner owner)
    {
        int count;
        fixed (int* p = StageHandles.Buffer) count = Stg_Col_GetIntersectedShots(Handle, (int)owner, p, StageHandles.Buffer.Length);
        return StageHandles.Wrap(count, Shot.FromHandle);
    }

    /// <summary>
    /// IsIntersected_Obj_Obj: whether a hit area of this object overlaps one of <paramref name="other"/>'s right now. An enemy's
    /// circles last a frame, so for an enemy ask after <see cref="Enemy.SetIntersectionCircleToShot"/> and before the next wait.
    /// </summary>
    public bool Intersects(StgObject other) => Stg_Col_AreIntersecting(Handle, other.Handle, 0) != 0;

    /// <summary>IsIntersected_Obj_Obj_All: whether every hit area of both objects overlaps at least one of the other's.</summary>
    public bool IntersectsAll(StgObject other) => Stg_Col_AreIntersecting(Handle, other.Handle, 1) != 0;
}
