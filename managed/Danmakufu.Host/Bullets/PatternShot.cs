using System.Runtime.InteropServices;

namespace Danmakufu.Host;

/// <summary>The shape a <see cref="PatternShot"/> fires (the old <c>PATTERN_*</c> constants).</summary>
public enum PatternType
{
    /// <summary>A fan: the ways spread over the angle argument, each stack a little faster (<c>PATTERN_FAN</c>).</summary>
    Fan = 0,
    /// <summary>Fan, its base angle measured from the line to the player (<c>PATTERN_FAN_AIMED</c>).</summary>
    FanAimed,
    /// <summary>A ring: the ways evenly all around (<c>PATTERN_RING</c>).</summary>
    Ring,
    /// <summary>Ring, its base angle measured from the line to the player (<c>PATTERN_RING_AIMED</c>).</summary>
    RingAimed,
    /// <summary>An arrowhead (<c>PATTERN_ARROW</c>).</summary>
    Arrow,
    /// <summary>Arrow, its base angle measured from the line to the player (<c>PATTERN_ARROW_AIMED</c>).</summary>
    ArrowAimed,
    /// <summary>The outline of a polygon (<c>PATTERN_POLYGON</c>).</summary>
    Polygon,
    /// <summary>Polygon, its base angle measured from the line to the player (<c>PATTERN_POLYGON_AIMED</c>).</summary>
    PolygonAimed,
    /// <summary>An ellipse (<c>PATTERN_ELLIPSE</c>).</summary>
    Ellipse,
    /// <summary>Ellipse, its base angle measured from the line to the player (<c>PATTERN_ELLIPSE_AIMED</c>).</summary>
    EllipseAimed,
    /// <summary>Random angles within the angle argument (<c>PATTERN_SCATTER_ANGLE</c>).</summary>
    ScatterAngle,
    /// <summary>Random speeds within the speed argument (<c>PATTERN_SCATTER_SPEED</c>).</summary>
    ScatterSpeed,
    /// <summary>Random angles and speeds (<c>PATTERN_SCATTER</c>).</summary>
    Scatter,
    /// <summary>Shots side by side along a line (<c>PATTERN_LINE</c>).</summary>
    Line,
    /// <summary>Line, its base angle measured from the line to the player (<c>PATTERN_LINE_AIMED</c>).</summary>
    LineAimed,
    /// <summary>A rose curve (<c>PATTERN_ROSE</c>).</summary>
    Rose,
    /// <summary>Rose, its base angle measured from the line to the player (<c>PATTERN_ROSE_AIMED</c>).</summary>
    RoseAimed,
}

/// <summary>What a pattern fires: a plain shot or one of the three laser kinds (<c>OBJ_SHOT</c>, <c>OBJ_LOOSE_LASER</c>, ...).</summary>
public enum PatternShotKind
{
    /// <summary>Ordinary shots (<c>OBJ_SHOT</c>).</summary>
    Shot = 0,
    /// <summary>Loose lasers (<c>OBJ_LOOSE_LASER</c>).</summary>
    LooseLaser = 1,
    /// <summary>Straight lasers (<c>OBJ_STRAIGHT_LASER</c>).</summary>
    StraightLaser = 2,
    /// <summary>Curve lasers (<c>OBJ_CURVE_LASER</c>).</summary>
    CurveLaser = 3,
}

/// <summary>The changes a pattern's shots go through after they are fired (the old <c>TRANSFORM_*</c>), added with <see cref="PatternShot.AddTransform"/>.</summary>
public enum TransformType
{
    /// <summary>(frames) pause the transform list.</summary>
    Wait = 0,

    /// <summary>(frames, delay, acceleration, angular velocity): from <c>delay</c> frames on, accelerate and turn for that many frames.</summary>
    AddSpeedAngle,

    /// <summary>(frames, angular velocity, spin): travel along an arc for that many frames; <c>spin</c> turns the bullet's picture by that many degrees a frame.</summary>
    AngularMove,

    /// <summary>(frames, times, kind, speed, angle): that many times, slow down to a stop over the frames, then go on at the speed. The kind says what the angle is: 0 a direction, 1 added to the heading, 2 at most this far to either side of the player, 3 from the line to the player, 4 any direction; another kind keeps the heading.</summary>
    NDecelChange,

    /// <summary>(shot graphic).</summary>
    GraphicChange,

    /// <summary>(blend mode).</summary>
    BlendChange,

    /// <summary>(frames, speed, angle): change evenly to that speed and heading over the frames. <see cref="StgObject.NoChange"/> keeps one of them.</summary>
    ToSpeedAngle,

    /// <summary>(frames, speed, angle): after that many frames, move at that speed and angle, as ObjMove_AddPatternA1. <see cref="StgObject.NoChange"/> keeps a value.</summary>
    AddPatternA1,
    /// <summary>(frames, speed, angle, acceleration, max speed, angular velocity, graphic, relative object): as ObjMove_AddPatternA2.</summary>
    AddPatternA2,
    /// <summary>(frames, x speed, y speed): move along the axes, as ObjMove_AddPatternB1.</summary>
    AddPatternB1,
    /// <summary>(frames, x speed, y speed, x acceleration, y acceleration, x max speed, y max speed, graphic): as ObjMove_AddPatternB2.</summary>
    AddPatternB2,
    /// <summary>(frames, x speed, y speed, angle offset, ...): axis velocities turned by an angle, as ObjMove_AddPatternC1.</summary>
    AddPatternC1,
    /// <summary>(frames, x speed, y speed, x acceleration, y acceleration, ...): turned axis velocities with acceleration, as ObjMove_AddPatternC2.</summary>
    AddPatternC2,
}

/// <summary>
/// A pattern shot generator (<c>ObjPatternShot</c>): configure the pattern once, then <see cref="Fire"/> it as often as
/// you like. All angles are degrees, as in the old script API. Delete it when the script no longer needs it.
/// </summary>
/// <example>
/// <code>
/// if (PatternShot.Create() is { } pattern)
/// {
///     pattern.Graphic = DS.BALL_S_RED;
///     pattern.Pattern = PatternType.RingAimed;
///     pattern.SetShotCount(way: 16, stack: 3);
///     pattern.SetSpeed(2, 4);
///     pattern.Parent = Boss;
///     pattern.Fire();
///     pattern.Delete();   // the pattern object, not its shots
/// }
/// </code>
/// </example>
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

    /// <summary>Deletes the generator; the shots it fired stay.</summary>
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

    /// <summary>ObjPatternShot_SetPatternType: the shape fired.</summary>
    public PatternType Pattern { set => Stg_PatternShot_SetPatternType(_handle, (int)value); }

    /// <summary>ObjPatternShot_SetShotType: plain shots or a kind of laser.</summary>
    public PatternShotKind Kind { set => Stg_PatternShot_SetShotType(_handle, (int)value); }

    /// <summary>Blend mode of the shots while they are still in their delay.</summary>
    public BlendMode InitialBlend { set => Stg_PatternShot_SetInitialBlend(_handle, (int)value); }

    /// <summary>The shot graphic (a DS.* id or one from your own shot sheet).</summary>
    public int Graphic { set => Stg_PatternShot_SetGraphic(_handle, value); }

    /// <summary>ObjPatternShot_SetDelay: frames of spawn animation before the shots act.</summary>
    public int Delay { set => Stg_PatternShot_SetDelay(_handle, value); }

    /// <summary>How many shots per row ("way") and how many rows ("stack").</summary>
    public void SetShotCount(int way, int stack) => Stg_PatternShot_SetShotCount(_handle, way, stack);

    /// <summary>Base speed and the pattern's speed argument (the stack's spread).</summary>
    public void SetSpeed(double baseSpeed, double argument) => Stg_PatternShot_SetSpeed(_handle, baseSpeed, argument);

    /// <summary>Base angle and the pattern's angle argument (spacing/spread).</summary>
    public void SetAngle(double baseAngle, double argument) => Stg_PatternShot_SetAngle(_handle, baseAngle, argument);

    /// <summary>ObjPatternShot_SetBasePoint: where the pattern fires from, in frame coordinates (instead of following <see cref="Parent"/>).</summary>
    public void SetBasePoint(float x, float y) => Stg_PatternShot_SetBasePoint(_handle, x, y);

    /// <summary>ObjPatternShot_SetBasePointOffset: moves the base point by (<paramref name="x"/>, <paramref name="y"/>).</summary>
    public void SetBasePointOffset(float x, float y) => Stg_PatternShot_SetBasePointOffset(_handle, x, y);

    /// <summary>Offsets the base point by <paramref name="radius"/> in direction <paramref name="angle"/> (degrees).</summary>
    public void SetBasePointOffsetCircle(double angle, double radius) =>
        Stg_PatternShot_SetBasePointOffsetCircle(_handle, (float)angle, (float)radius);

    /// <summary>Fire radius: shots start this far from the base point along their own direction.</summary>
    public float ShootRadius { set => Stg_PatternShot_SetShootRadius(_handle, value); }

    /// <summary>Lasers only: width and length.</summary>
    public void SetLaserParameter(int width, int length) => Stg_PatternShot_SetLaserParameter(_handle, width, length);

    /// <summary>Appends a transform; the parameters depend on <paramref name="type"/> (see <see cref="TransformType"/>).</summary>
    public unsafe void AddTransform(TransformType type, params double[] parameters)
    {
        fixed (double* p = parameters) Stg_PatternShot_AddTransform(_handle, (int)type, p, parameters.Length);
    }

    /// <summary>Replaces (or creates) the transform in slot <paramref name="slot"/>.</summary>
    public unsafe void SetTransform(int slot, TransformType type, params double[] parameters)
    {
        fixed (double* p = parameters) Stg_PatternShot_SetTransform(_handle, slot, (int)type, p, parameters.Length);
    }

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
}
