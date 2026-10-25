using System.Runtime.InteropServices;

namespace Danmakufu.Host;

/// <summary>Mirrors Math::Lerp::Type (Core/Math.hpp) - easing used by <see cref="StgObject.MoveTo"/>.</summary>
public enum LerpType
{
    Linear = 0,
    Smooth = 1,
    Smoother = 2,
    Accelerate = 3,
    Decelerate = 4,
    CubicIn = 5,
    CubicOut = 6,
    SineIn = 7,
    SineOut = 8,
}

/// <summary>
/// Base of everything created inside the native STG stage (<see cref="Shot"/>, <see cref="Enemy"/>, <see cref="Item"/>,
/// <see cref="Player"/>): a handle into StgHarness's own object space (a different handle space from
/// <see cref="DanmakufuObject"/>) plus the movement API every such object shares - the equivalent of the old
/// <c>ObjMove_*</c> functions.
/// </summary>
public abstract partial class StgObject
{
    /// <summary>Value for "leave this parameter unchanged" in <see cref="AddPattern"/> (StgMovePattern::NO_CHANGE).</summary>
    public const double NoChange = -0x1000000;

    protected internal int Handle { get; }

    protected StgObject(int handle) => Handle = handle;

    /// <summary>True once the object was deleted (by the script, by leaving the screen, by being shot down...). Obj_IsDeleted.</summary>
    public bool IsDeleted => Stg_Object_IsDeleted(Handle) != 0;

    public void Delete() => Stg_Object_Delete(Handle);

    public float X
    {
        get => Stg_Object_GetX(Handle);
        set => Stg_Object_SetX(Handle, value);
    }

    public float Y
    {
        get => Stg_Object_GetY(Handle);
        set => Stg_Object_SetY(Handle, value);
    }

    /// <summary>Speed in px/frame; combines with <see cref="DirectionAngle"/> through the object's own move pattern every frame.</summary>
    public double Speed
    {
        get => Stg_Object_GetSpeed(Handle);
        set => Stg_Object_SetSpeed(Handle, value);
    }

    /// <summary>Degrees, 0 = +X, increasing clockwise (the original Danmakufu convention).</summary>
    public double DirectionAngle
    {
        get => Stg_Object_GetDirectionAngle(Handle);
        set => Stg_Object_SetDirectionAngle(Handle, value);
    }

    /// <summary>ObjMove_SetDestAtFrame: moves to (x, y) over <paramref name="frames"/> frames, replacing the current movement.</summary>
    public void MoveTo(double x, double y, int frames, LerpType lerp = LerpType.Linear) =>
        Stg_Move_SetDestAtFrame(Handle, x, y, frames, (int)lerp);

    /// <summary>ObjMove_AddPatternA1: after <paramref name="frame"/> frames, restart movement with this speed and angle.</summary>
    public void AddPattern(int frame, double speed, double angle) => Stg_Move_AddPatternA1(Handle, frame, speed, angle);

    /// <summary>
    /// ObjMove_AddPatternA2..A5: after <paramref name="frame"/> frames change speed/angle/acceleration/max speed/angular
    /// velocity (degrees per frame)... Leave a value at <see cref="NoChange"/> to keep it. <paramref name="relativeTo"/>
    /// makes the angle relative to another object (e.g. the player, for aimed shots).
    /// </summary>
    public void AddPattern(
        int frame,
        double speed = NoChange,
        double angle = NoChange,
        double acceleration = NoChange,
        double maxSpeed = NoChange,
        double angularVelocity = NoChange,
        double angularAcceleration = NoChange,
        double angularMax = NoChange,
        int shotDataId = (int)NoChange,
        StgObject? relativeTo = null) =>
        Stg_Move_AddPattern(Handle, frame, speed, angle, acceleration, maxSpeed, angularVelocity,
            angularAcceleration, angularMax, shotDataId, relativeTo?.Handle ?? -1);

    public void SetTexture(string path) => Stg_Object_SetTexture(Handle, path);

    public void SetSourceRect(RectF rect)
    {
        _sourceSize = (rect.Width, rect.Height);
        Stg_Sprite_SetSourceRect(Handle, rect.X, rect.Y, rect.Width, rect.Height);
    }

    private (float Width, float Height) _sourceSize;

    /// <summary>ObjSprite2D_SetDestCenter: draws the current source rectangle centred on the object (call after <see cref="SetSourceRect"/>).</summary>
    public void SetDestCenter() =>
        SetDestRect(new RectF(-_sourceSize.Width / 2, -_sourceSize.Height / 2, _sourceSize.Width, _sourceSize.Height));

    public void SetDestRect(RectF rect) => Stg_Sprite_SetDestRect(Handle, rect.X, rect.Y, rect.Width, rect.Height);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial int Stg_Object_IsDeleted(int handle);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Stg_Object_Delete(int handle);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial float Stg_Object_GetX(int handle);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial float Stg_Object_GetY(int handle);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Stg_Object_SetX(int handle, float x);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Stg_Object_SetY(int handle, float y);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial double Stg_Object_GetSpeed(int handle);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Stg_Object_SetSpeed(int handle, double speed);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial double Stg_Object_GetDirectionAngle(int handle);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Stg_Object_SetDirectionAngle(int handle, double angleDegrees);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Stg_Move_SetDestAtFrame(int handle, double x, double y, int frames, int lerpType);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Stg_Move_AddPatternA1(int handle, int frame, double speed, double angle);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Stg_Move_AddPattern(
        int handle, int frame, double speed, double angle, double accel, double maxSpeed, double angularVelocity,
        double angularAccel, double angularMax, int shotDataId, int relativeHandle);

    [LibraryImport(HostBridge.NativeLibraryName, StringMarshalling = StringMarshalling.Utf8)]
    private static partial void Stg_Object_SetTexture(int handle, string path);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Stg_Sprite_SetSourceRect(int handle, float x, float y, float w, float h);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Stg_Sprite_SetDestRect(int handle, float x, float y, float w, float h);
}
