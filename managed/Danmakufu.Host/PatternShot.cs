using System.Runtime.InteropServices;

namespace Danmakufu.Host;

/// <summary>Mirrors StgShotPatternGeneratorObject::PATTERN_TYPE_* (Common/StgShot.hpp) - the old <c>PATTERN_*</c> constants.</summary>
public enum PatternType
{
    Fan = 0,
    FanAimed,
    Ring,
    RingAimed,
    Arrow,
    ArrowAimed,
    Polygon,
    PolygonAimed,
    Ellipse,
    EllipseAimed,
    ScatterAngle,
    ScatterSpeed,
    Scatter,
    Line,
    LineAimed,
    Rose,
    RoseAimed,
}

/// <summary>What a pattern fires: a plain shot or one of the three laser kinds (<c>OBJ_SHOT</c>, <c>OBJ_LOOSE_LASER</c>, ...).</summary>
public enum PatternShotKind
{
    Shot = 0,
    LooseLaser = 1,
    StraightLaser = 2,
    CurveLaser = 3,
}

/// <summary>Mirrors StgShotPatternTransform::TRANSFORM_* - the changes a fired shot goes through after it is created.</summary>
public enum TransformType
{
    /// <summary>(frames) pause the transform list.</summary>
    Wait = 0,

    /// <summary>(frames, delay, acceleration, angular velocity).</summary>
    AddSpeedAngle,

    /// <summary>(frames, angular velocity, speed...) - travel along an arc.</summary>
    AngularMove,

    /// <summary>(frames, ...) decelerate in n steps, then change.</summary>
    NDecelChange,

    /// <summary>(shot graphic).</summary>
    GraphicChange,

    /// <summary>(blend mode).</summary>
    BlendChange,

    /// <summary>(frames, speed, angle) ease to a new speed / angle.</summary>
    ToSpeedAngle,

    AddPatternA1,
    AddPatternA2,
    AddPatternB1,
    AddPatternB2,
    AddPatternC1,
    AddPatternC2,
}

/// <summary>
/// A pattern shot generator (<c>ObjPatternShot</c>): configure the pattern once, then <see cref="Fire"/> it as often as
/// you like. All angles are degrees, as in the old script API. Delete it when the script no longer needs it.
/// </summary>
public sealed partial class PatternShot
{
    /// <summary>Base-point value meaning "use the parent object's position" (BASEPOINT_RESET).</summary>
    public const float BasePointReset = -256 * 256;

    private readonly int _handle;

    private PatternShot(int handle) => _handle = handle;

    /// <summary>Creates a generator that fires enemy shots, or null when no stage is running.</summary>
    public static PatternShot? Create(ShotOwner owner = ShotOwner.Enemy)
    {
        int handle = Stg_PatternShot_Create((int)owner);
        return handle < 0 ? null : new PatternShot(handle);
    }

    /// <summary>Obj_Clone: an independent copy with the same settings (and transforms).</summary>
    public PatternShot? Clone()
    {
        int handle = Stg_PatternShot_Clone(_handle);
        return handle < 0 ? null : new PatternShot(handle);
    }

    public void Delete() => Stg_Object_Delete(_handle);

    /// <summary>Whether the generator still exists.</summary>
    public bool IsDeleted => Stg_Object_IsDeleted(_handle) != 0;

    /// <summary>The object whose position the base point follows (when the base point is <see cref="BasePointReset"/>, the default).</summary>
    public StgObject? Parent
    {
        set
        {
            if (value is not null) Stg_PatternShot_SetParent(_handle, value.Handle);
        }
    }

    public PatternType Pattern { set => Stg_PatternShot_SetPatternType(_handle, (int)value); }

    public PatternShotKind Kind { set => Stg_PatternShot_SetShotType(_handle, (int)value); }

    /// <summary>Blend mode of the shots while they are still in their delay.</summary>
    public BlendMode InitialBlend { set => Stg_PatternShot_SetInitialBlend(_handle, (int)value); }

    /// <summary>The shot graphic (a DS.* id or one from your own shot sheet).</summary>
    public int Graphic { set => Stg_PatternShot_SetGraphic(_handle, value); }

    public int Delay { set => Stg_PatternShot_SetDelay(_handle, value); }

    /// <summary>How many shots per row ("way") and how many rows ("stack").</summary>
    public void SetShotCount(int way, int stack) => Stg_PatternShot_SetShotCount(_handle, way, stack);

    /// <summary>Base speed and the pattern's speed argument (the stack's spread).</summary>
    public void SetSpeed(double baseSpeed, double argument) => Stg_PatternShot_SetSpeed(_handle, baseSpeed, argument);

    /// <summary>Base angle and the pattern's angle argument (spacing/spread).</summary>
    public void SetAngle(double baseAngle, double argument) => Stg_PatternShot_SetAngle(_handle, baseAngle, argument);

    public void SetBasePoint(float x, float y) => Stg_PatternShot_SetBasePoint(_handle, x, y);

    public void SetBasePointOffset(float x, float y) => Stg_PatternShot_SetBasePointOffset(_handle, x, y);

    /// <summary>Offsets the base point by <paramref name="radius"/> in direction <paramref name="angle"/> (degrees).</summary>
    public void SetBasePointOffsetCircle(double angle, double radius) =>
        Stg_PatternShot_SetBasePointOffsetCircle(_handle, (float)angle, (float)radius);

    /// <summary>Fire radius: shots start this far from the base point along their own direction.</summary>
    public float ShootRadius { set => Stg_PatternShot_SetShootRadius(_handle, value); }

    /// <summary>Lasers only: width and length.</summary>
    public void SetLaserParameter(int width, int length) => Stg_PatternShot_SetLaserParameter(_handle, width, length);

    /// <summary>Appends a transform; the parameters depend on <paramref name="type"/> (see <see cref="TransformType"/>).</summary>
    public void AddTransform(TransformType type, params double[] parameters) =>
        Stg_PatternShot_AddTransform(_handle, (int)type, parameters, parameters.Length);

    /// <summary>Replaces (or creates) the transform in slot <paramref name="slot"/>.</summary>
    public void SetTransform(int slot, TransformType type, params double[] parameters) =>
        Stg_PatternShot_SetTransform(_handle, slot, (int)type, parameters, parameters.Length);

    /// <summary>Fires the pattern; returns the shots it created.</summary>
    public Shot[] Fire()
    {
        const int Capacity = 4096;
        Span<int> ids = new int[Capacity];
        int count;
        unsafe
        {
            fixed (int* p = ids) count = Stg_PatternShot_Fire(_handle, p, Capacity);
        }

        var shots = new Shot[Math.Min(count, Capacity)];
        for (int i = 0; i < shots.Length; i++) shots[i] = Shot.FromHandle(ids[i]);
        return shots;
    }

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial int Stg_Object_IsDeleted(int handle);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Stg_Object_Delete(int handle);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial int Stg_PatternShot_Create(int ownerType);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial int Stg_PatternShot_Clone(int handle);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Stg_PatternShot_SetParent(int handle, int parentHandle);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Stg_PatternShot_SetPatternType(int handle, int patternType);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Stg_PatternShot_SetShotType(int handle, int shotType);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Stg_PatternShot_SetInitialBlend(int handle, int blendMode);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Stg_PatternShot_SetShotCount(int handle, int way, int stack);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Stg_PatternShot_SetSpeed(int handle, double baseSpeed, double argument);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Stg_PatternShot_SetAngle(int handle, double baseAngle, double argument);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Stg_PatternShot_SetBasePoint(int handle, float x, float y);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Stg_PatternShot_SetBasePointOffset(int handle, float x, float y);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Stg_PatternShot_SetBasePointOffsetCircle(int handle, float angle, float radius);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Stg_PatternShot_SetShootRadius(int handle, float radius);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Stg_PatternShot_SetDelay(int handle, int delay);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Stg_PatternShot_SetGraphic(int handle, int shotDataId);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Stg_PatternShot_SetLaserParameter(int handle, int width, int length);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Stg_PatternShot_AddTransform(
        int handle, int type, [In] double[] parameters, int count);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Stg_PatternShot_SetTransform(
        int handle, int slot, int type, [In] double[] parameters, int count);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static unsafe partial int Stg_PatternShot_Fire(int handle, int* idsOut, int capacity);
}
