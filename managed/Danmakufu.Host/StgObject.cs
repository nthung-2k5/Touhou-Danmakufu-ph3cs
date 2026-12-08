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
/// <see cref="Player"/>): a handle into the stage's own object space (a different handle space from
/// <see cref="DanmakufuObject"/>) plus the movement API every such object shares - the equivalent of the old
/// <c>ObjMove_*</c> functions.
/// <para>
/// A wrapper stays with its one object for good: once that is deleted, <see cref="IsDeleted"/> stays true and the wrapper does
/// nothing. Wrappers of the same object are equal (<c>==</c>, and as dictionary or set keys), whether you made the object
/// or an event handed it to you.
/// </para>
/// </summary>
public abstract partial class StgObject : IEquatable<StgObject>
{
    /// <summary>Value for "leave this parameter unchanged" in a pattern-shot transform such as <see cref="TransformType.AddPatternA1"/> (StgMovePattern::NO_CHANGE).</summary>
    public const double NoChange = -0x1000000;

    protected internal int Handle { get; }

    protected StgObject(int handle) => Handle = handle;

    public bool Equals(StgObject? other) => other is not null && other.Handle == Handle;

    public sealed override bool Equals(object? obj) => Equals(obj as StgObject);

    public sealed override int GetHashCode() => Handle;

    public static bool operator ==(StgObject? left, StgObject? right) => left is null ? right is null : left.Equals(right);

    public static bool operator !=(StgObject? left, StgObject? right) => !(left == right);

    // The wrapper for an object an event names by handle and kind; null for no object, or a kind scripts have no wrapper for
    internal static StgObject? FromEvent(int handle, StageObjectKind kind)
    {
        if (handle < 0) return null;
        return kind switch
        {
            StageObjectKind.Shot or StageObjectKind.LooseLaser or StageObjectKind.StraightLaser or StageObjectKind.CurveLaser =>
                Shot.FromHandle(handle),
            StageObjectKind.Enemy or StageObjectKind.EnemyBoss => Enemy.FromHandle(handle),
            _ => null,
        };
    }

    /// <summary>True once the object was deleted (by the script, by leaving the screen, by being shot down...). Obj_IsDeleted.</summary>
    public bool IsDeleted => Stg_Object_IsDeleted(Handle) != 0;

    public void Delete() => Stg_Object_Delete(Handle);

    /// <summary>
    /// The shader the object is drawn with (ObjRender_SetShaderO): a GLSL file following the contract at the top of the engine's
    /// Graphics/shaders/sprite2d.glsl, or "builtin:&lt;name&gt;" (see <see cref="Shader"/> for its values). True if it loaded and the object took it: a built-in
    /// item (power, point, ...) does not, an item of an item data sheet does. Shots
    /// and items with different shaders are drawn in separate batches, so give a shader to the few that need it.
    /// </summary>
    public bool SetShader(string path) => Stg_Object_SetShader(Handle, path) != 0;

    /// <summary>Back to the engine's own shader (ObjShader_ResetShader).</summary>
    public void ResetShader() => Stg_Object_ResetShader(Handle);

    /// <summary>Draws the object with a material. True if it took it (not a built-in item); <see cref="ResetShader"/> takes it off.</summary>
    public bool SetMaterial(Material material) => Stg_Object_SetMaterial(Handle, material.Handle) != 0;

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

    /// <summary>
    /// ObjMove_SetDestAtFrame: moves to (x, y) over <paramref name="frames"/> frames, replacing the current movement. Returns the wait for
    /// the move, so it can be waited for: <c>yield return Boss.MoveTo(x, y, 60);</c> (or ignored).
    /// </summary>
    public Yield MoveTo(double x, double y, int frames, LerpType lerp = LerpType.Linear)
    {
        Stg_Move_SetDestAtFrame(Handle, x, y, frames, (int)lerp);
        return Wait.Frames(frames);
    }

    /// <summary>
    /// Moves by <paramref name="motion"/> from now on, as a bullet fired with it would, in place of how it moved and of any changes
    /// still coming: the start at once (<c>aim</c> from where the object is), each <see cref="Motion.After"/> change that many frames
    /// from now. Returns the wait until the last change: <c>yield return Enemy.Move(Motion.Linear(2, 90).After(60, stop));</c>.
    /// </summary>
    public unsafe Yield Move(Motion motion)
    {
        ArgumentNullException.ThrowIfNull(motion);
        var data = new List<double>(18 * (1 + motion.Changes.Count));
        motion.Encode(data);
        double[] array = [.. data];
        fixed (double* p = array) Stg_Move_SetMotion(Handle, p, array.Length);
        int last = 0;
        foreach (Motion change in motion.Changes) last = Math.Max(last, change.Frame);
        return Wait.Frames(last);
    }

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
}
