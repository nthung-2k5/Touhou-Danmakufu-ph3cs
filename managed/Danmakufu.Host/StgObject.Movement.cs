namespace Danmakufu.Host;

/// <summary>How a stage object moves by now (the old <c>ObjMove_GetMovementType</c>).</summary>
public enum MovementType
{
    Other = -1,
    None = 0,
    /// <summary>By a heading and a speed.</summary>
    Angle = 1,
    /// <summary>By a velocity along each axis.</summary>
    XY = 2,
    /// <summary>By a velocity along each axis, turned by an angle.</summary>
    XYWithAngle = 3,
    /// <summary>Towards a point.</summary>
    Line = 4,
    /// <summary>As an item does.</summary>
    Item = 5,
}

public abstract partial class StgObject
{
    /// <summary>A speed cap that means none, for the axis patterns: a cap of 0 stops the object at once.</summary>
    public const double Uncapped = 0x1000000;

    // ---- changing the movement an object has. The engine cannot report these back, so they are methods. ----
    // A movement of another kind is turned into the kind that has the value, keeping the motion it had.

    /// <summary>ObjMove_SetAcceleration: added to the speed every frame (up to the maximum speed).</summary>
    public void SetAcceleration(double acceleration) => Stg_Move_SetAcceleration(Handle, acceleration);

    /// <summary>ObjMove_SetMaxSpeed: where acceleration stops.</summary>
    public void SetMaxSpeed(double speed) => Stg_Move_SetMaxSpeed(Handle, speed);

    /// <summary>ObjMove_SetAngularVelocity: degrees added to the heading every frame.</summary>
    public void SetAngularVelocity(double degrees) => Stg_Move_SetAngularVelocity(Handle, degrees);

    /// <summary>ObjMove_SetAngularAcceleration: degrees added to the angular velocity every frame.</summary>
    public void SetAngularAcceleration(double degrees) => Stg_Move_SetAngularAcceleration(Handle, degrees);

    /// <summary>ObjMove_SetAngularMaxVelocity: where angular acceleration stops, in degrees a frame.</summary>
    public void SetAngularMaxVelocity(double degrees) => Stg_Move_SetAngularMaxVelocity(Handle, degrees);

    // ---- the velocity along the axes. Setting it keeps an object that moves by heading and speed (as most do) moving that way:
    // ---- the heading and speed are turned to match. One with no movement gets one by axis velocities. ----

    /// <summary>ObjMove_GetSpeedX / SetSpeedX: pixels a frame to the right.</summary>
    public double SpeedX
    {
        get => Stg_Move_GetSpeedX(Handle);
        set => Stg_Move_SetSpeedX(Handle, value);
    }

    /// <summary>ObjMove_GetSpeedY / SetSpeedY: pixels a frame downwards.</summary>
    public double SpeedY
    {
        get => Stg_Move_GetSpeedY(Handle);
        set => Stg_Move_SetSpeedY(Handle, value);
    }

    /// <summary>ObjMove_SetSpeedXY: both at once.</summary>
    public void SetSpeedXY(double x, double y) => Stg_Move_SetSpeedXY(Handle, x, y);

    // ---- going somewhere (see also MoveTo, which takes a number of frames) ----

    /// <summary>ObjMove_SetDestAtSpeed: replaces the movement with one to (x, y) at this speed.</summary>
    public void MoveToAtSpeed(double x, double y, double speed) => Stg_Move_SetDestAtSpeed(Handle, x, y, speed);

    /// <summary>
    /// ObjMove_SetDestAtWeight: replaces the movement with one to (x, y) that slows down as it gets there:
    /// <paramref name="weight"/> is how quickly, <paramref name="maxSpeed"/> the top speed.
    /// </summary>
    public void MoveToWeighted(double x, double y, double weight, double maxSpeed) =>
        Stg_Move_SetDestAtWeight(Handle, x, y, weight, maxSpeed);

    // ---- more queued patterns (see AddPattern for movement by speed and angle) ----

    /// <summary>
    /// ObjMove_AddPatternB1..B3: after <paramref name="frame"/> frames, move by a velocity along each axis. A value left at
    /// <see cref="NoChange"/> stays as it is. <paramref name="reset"/> (what B1 does) first zeroes the accelerations and the
    /// caps. A cap of 0 caps at once: give <see cref="Uncapped"/> for none.
    /// </summary>
    public void AddPatternXY(
        int frame,
        double speedX = NoChange, double speedY = NoChange,
        double accelerationX = NoChange, double accelerationY = NoChange,
        double maxSpeedX = NoChange, double maxSpeedY = NoChange,
        int shotDataId = (int)NoChange,
        bool reset = false) =>
        Stg_Move_AddPatternXY(
            Handle, frame, reset ? 1 : 0, speedX, speedY, accelerationX, accelerationY, maxSpeedX, maxSpeedY, shotDataId);

    /// <summary>
    /// ObjMove_AddPatternC1..C4: <see cref="AddPatternXY"/> with the whole velocity turned by an angle (degrees) that can
    /// itself turn.
    /// </summary>
    public void AddPatternXYAngle(
        int frame,
        double speedX = NoChange, double speedY = NoChange,
        double accelerationX = NoChange, double accelerationY = NoChange,
        double maxSpeedX = NoChange, double maxSpeedY = NoChange,
        double angle = NoChange, double angularVelocity = NoChange,
        double angularAcceleration = NoChange, double angularMax = NoChange,
        int shotDataId = (int)NoChange,
        bool reset = false) =>
        Stg_Move_AddPatternXYAngle(
            Handle, frame, reset ? 1 : 0, speedX, speedY, accelerationX, accelerationY, maxSpeedX, maxSpeedY,
            angle, angularVelocity, angularAcceleration, angularMax, shotDataId);

    /// <summary>ObjMove_AddPatternD1: after <paramref name="frame"/> frames, go to (x, y) at this speed.</summary>
    public void AddPatternMoveToAtSpeed(int frame, double x, double y, double speed) =>
        Stg_Move_AddPatternLineSpeed(Handle, frame, x, y, speed);

    /// <summary>ObjMove_AddPatternD2: after <paramref name="frame"/> frames, go to (x, y) in <paramref name="frames"/> frames.</summary>
    public void AddPatternMoveTo(int frame, double x, double y, int frames, LerpType lerp = LerpType.Linear) =>
        Stg_Move_AddPatternLineFrame(Handle, frame, x, y, frames, (int)lerp);

    /// <summary>ObjMove_AddPatternD3: after <paramref name="frame"/> frames, go to (x, y), slowing down as it gets there.</summary>
    public void AddPatternMoveToWeighted(int frame, double x, double y, double weight, double maxSpeed) =>
        Stg_Move_AddPatternLineWeight(Handle, frame, x, y, weight, maxSpeed);

    // ---- about the movement ----

    /// <summary>ObjMove_GetMoveFrame: the frames the object has moved (not counting those with <see cref="ProcessMovement"/> off).</summary>
    public int MoveFrame => Stg_Move_GetMoveFrame(Handle);

    /// <summary>ObjMove_GetMovementType.</summary>
    public MovementType MovementType => (MovementType)Stg_Move_GetMovementType(Handle);

    /// <summary>ObjMove_SetProcessMovement: false keeps the object where it is; its speed and patterns are kept.</summary>
    public bool ProcessMovement
    {
        get => Stg_Move_GetProcessMovement(Handle) != 0;
        set => Stg_Move_SetProcessMovement(Handle, value ? 1 : 0);
    }

    /// <summary>ObjMove_CancelMovement: the object has no movement any more; it stands still until given one.</summary>
    public void CancelMovement() => Stg_Move_Cancel(Handle);

    /// <summary>Obj_GetExistFrame: the frames the object has lived.</summary>
    public int ExistFrame => Stg_Object_GetExistFrame(Handle);

    // The engine's TypeObject of this handle; Invalid (255) once it is gone
    private protected StageObjectKind NativeKind => (StageObjectKind)Stg_Object_GetType(Handle);

    // ---- how the object is drawn (the engine cannot report these back) ----
    // The engine draws the built-in kinds of item (power, point ...) all the same way: of these, only SetVisible works on them.
    // Custom items (Item.CreateCustomA1/A2) take them all.

    /// <summary>ObjRender_SetAlpha: 0 invisible to 255 opaque.</summary>
    public void SetAlpha(int alpha) => Stg_Object_SetAlpha(Handle, alpha);

    /// <summary>ObjRender_SetColor: multiplies the picture's colour.</summary>
    public void SetColor(Rgb color) => Stg_Object_SetColor(Handle, color.R, color.G, color.B);

    /// <summary>Obj_SetVisible. A hidden object still moves and still collides.</summary>
    public void SetVisible(bool visible) => Stg_Object_SetVisible(Handle, visible ? 1 : 0);

    /// <summary>ObjRender_SetBlendType.</summary>
    public void SetBlendMode(BlendMode mode) => Stg_Object_SetBlendMode(Handle, (int)mode);

    /// <summary>ObjRender_SetScale.</summary>
    public virtual void SetScale(float x, float y) => Stg_Object_SetScale(Handle, x, y);

    /// <summary>The same scale both ways.</summary>
    public void SetScale(float scale) => SetScale(scale, scale);

    /// <summary>ObjRender_SetAngleZ, in degrees: turns the picture, not the heading.</summary>
    public virtual void SetAngleZ(float degrees) => Stg_Object_SetAngleZ(Handle, degrees);
}
