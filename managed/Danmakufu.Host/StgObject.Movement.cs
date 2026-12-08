namespace Danmakufu.Host;

public abstract partial class StgObject
{
    /// <summary>A speed cap that means none (<see cref="Motion.Accel"/>'s max): a cap of 0 stops the object at once.</summary>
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

    // ---- about the movement ----

    /// <summary>ObjMove_SetProcessMovement: false keeps the object where it is; its speed and patterns are kept.</summary>
    public bool ProcessMovement
    {
        get => Stg_Move_GetProcessMovement(Handle) != 0;
        set => Stg_Move_SetProcessMovement(Handle, value ? 1 : 0);
    }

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
