using System.Numerics;
using static Danmakufu.Host.Native;

namespace Danmakufu.Host;

// Where a drawn object is and how large: a Vector2 on the kinds drawn in 2D, a Vector3 on the ones drawn in the 3D scene. A 2D
// object is drawn flat, so a depth would change nothing: the engine is given z = 0 and a z scale of 1.

/// <summary>
/// A drawn object placed in 2D: <see cref="Sprite2D"/>, <see cref="SpriteList2D"/>, <see cref="Primitive2D"/>, <see cref="Text"/> and
/// <see cref="ParticleList2D"/>. Code for any of them can take an <c>IObject2D</c>; <see cref="PlacementTweens"/> tweens them.
/// </summary>
public interface IObject2D
{
    /// <summary>Where the object is drawn, in pixels of its layer (frame pixels in the stage frame). 0, 0 at first.</summary>
    Vector2 Position { get; set; }

    /// <summary>The size factor across and down (1 is the natural size). 1, 1 at first.</summary>
    Vector2 Scale { get; set; }
}

/// <summary>
/// A drawn object placed in the 3D scene: <see cref="Sprite3D"/>, <see cref="Primitive3D"/>, <see cref="Mesh"/>,
/// <see cref="Trajectory3D"/> and <see cref="ParticleList3D"/>.
/// </summary>
public interface IObject3D
{
    /// <summary>Where the object is, in world units (pixels for a <see cref="Mesh"/> drawn with <c>Coordinate2D</c>). 0, 0, 0 at first.</summary>
    Vector3 Position { get; set; }

    /// <summary>The size factor along each axis (1 is the natural size). 1, 1, 1 at first.</summary>
    Vector3 Scale { get; set; }
}

public sealed partial class Sprite2D : IObject2D
{
    /// <summary>ObjRender_SetPosition: where the object is drawn, in pixels of its layer (frame pixels in the stage frame). 0, 0 at first.</summary>
    public Vector2 Position
    {
        get;
        set
        {
            field = value;
            Dnh_Object_SetPosition(Handle, value.X, value.Y, 0);
        }
    }

    /// <summary>ObjRender_SetScaleXY: the size factor across and down (1 is the natural size). 1, 1 at first.</summary>
    public Vector2 Scale
    {
        get;
        set
        {
            field = value;
            Dnh_Object_SetScale(Handle, value.X, value.Y, 1);
        }
    } = Vector2.One;
}

public sealed partial class SpriteList2D : IObject2D
{
    /// <summary>ObjRender_SetPosition: where the object is drawn, in pixels of its layer (frame pixels in the stage frame). 0, 0 at first.</summary>
    public Vector2 Position
    {
        get;
        set
        {
            field = value;
            Dnh_Object_SetPosition(Handle, value.X, value.Y, 0);
        }
    }

    /// <summary>ObjRender_SetScaleXY: the size factor across and down (1 is the natural size). 1, 1 at first.</summary>
    public Vector2 Scale
    {
        get;
        set
        {
            field = value;
            Dnh_Object_SetScale(Handle, value.X, value.Y, 1);
        }
    } = Vector2.One;
}

public sealed partial class Primitive2D : IObject2D
{
    /// <summary>ObjRender_SetPosition: where the object is drawn, in pixels of its layer (frame pixels in the stage frame). 0, 0 at first.</summary>
    public Vector2 Position
    {
        get;
        set
        {
            field = value;
            Dnh_Object_SetPosition(Handle, value.X, value.Y, 0);
        }
    }

    /// <summary>ObjRender_SetScaleXY: the size factor across and down (1 is the natural size). 1, 1 at first.</summary>
    public Vector2 Scale
    {
        get;
        set
        {
            field = value;
            Dnh_Object_SetScale(Handle, value.X, value.Y, 1);
        }
    } = Vector2.One;
}

public sealed partial class Text : IObject2D
{
    /// <summary>ObjRender_SetPosition: where the object is drawn, in pixels of its layer (frame pixels in the stage frame). 0, 0 at first.</summary>
    public Vector2 Position
    {
        get;
        set
        {
            field = value;
            Dnh_Object_SetPosition(Handle, value.X, value.Y, 0);
        }
    }

    /// <summary>ObjRender_SetScaleXY: the size factor across and down (1 is the natural size). 1, 1 at first.</summary>
    public Vector2 Scale
    {
        get;
        set
        {
            field = value;
            Dnh_Object_SetScale(Handle, value.X, value.Y, 1);
        }
    } = Vector2.One;
}

public sealed partial class ParticleList2D : IObject2D
{
    /// <summary>ObjRender_SetPosition: where the object is drawn, in pixels of its layer (frame pixels in the stage frame). 0, 0 at first.</summary>
    public Vector2 Position
    {
        get;
        set
        {
            field = value;
            Dnh_Object_SetPosition(Handle, value.X, value.Y, 0);
        }
    }

    /// <summary>ObjRender_SetScaleXY: the size factor across and down (1 is the natural size). 1, 1 at first.</summary>
    public Vector2 Scale
    {
        get;
        set
        {
            field = value;
            Dnh_Object_SetScale(Handle, value.X, value.Y, 1);
        }
    } = Vector2.One;
}

public sealed partial class Sprite3D : IObject3D
{
    /// <summary>ObjRender_SetPosition: where the object is, in world units. 0, 0, 0 at first.</summary>
    public Vector3 Position
    {
        get;
        set
        {
            field = value;
            Dnh_Object_SetPosition(Handle, value.X, value.Y, value.Z);
        }
    }

    /// <summary>ObjRender_SetScaleXYZ: the size factor along each axis (1 is the natural size). 1, 1, 1 at first.</summary>
    public Vector3 Scale
    {
        get;
        set
        {
            field = value;
            Dnh_Object_SetScale(Handle, value.X, value.Y, value.Z);
        }
    } = Vector3.One;
}

public sealed partial class Primitive3D : IObject3D
{
    /// <summary>ObjRender_SetPosition: where the object is, in world units. 0, 0, 0 at first.</summary>
    public Vector3 Position
    {
        get;
        set
        {
            field = value;
            Dnh_Object_SetPosition(Handle, value.X, value.Y, value.Z);
        }
    }

    /// <summary>ObjRender_SetScaleXYZ: the size factor along each axis (1 is the natural size). 1, 1, 1 at first.</summary>
    public Vector3 Scale
    {
        get;
        set
        {
            field = value;
            Dnh_Object_SetScale(Handle, value.X, value.Y, value.Z);
        }
    } = Vector3.One;
}

public sealed partial class Mesh : IObject3D
{
    /// <summary>ObjRender_SetPosition: where the object is, in world units. 0, 0, 0 at first.</summary>
    public Vector3 Position
    {
        get;
        set
        {
            field = value;
            Dnh_Object_SetPosition(Handle, value.X, value.Y, value.Z);
        }
    }

    /// <summary>ObjRender_SetScaleXYZ: the size factor along each axis (1 is the natural size). 1, 1, 1 at first.</summary>
    public Vector3 Scale
    {
        get;
        set
        {
            field = value;
            Dnh_Object_SetScale(Handle, value.X, value.Y, value.Z);
        }
    } = Vector3.One;
}

public sealed partial class Trajectory3D : IObject3D
{
    /// <summary>ObjRender_SetPosition: where the object is, in world units. 0, 0, 0 at first.</summary>
    public Vector3 Position
    {
        get;
        set
        {
            field = value;
            Dnh_Object_SetPosition(Handle, value.X, value.Y, value.Z);
        }
    }

    /// <summary>ObjRender_SetScaleXYZ: the size factor along each axis (1 is the natural size). 1, 1, 1 at first.</summary>
    public Vector3 Scale
    {
        get;
        set
        {
            field = value;
            Dnh_Object_SetScale(Handle, value.X, value.Y, value.Z);
        }
    } = Vector3.One;
}

public sealed partial class ParticleList3D : IObject3D
{
    /// <summary>ObjRender_SetPosition: where the object is, in world units. 0, 0, 0 at first.</summary>
    public Vector3 Position
    {
        get;
        set
        {
            field = value;
            Dnh_Object_SetPosition(Handle, value.X, value.Y, value.Z);
        }
    }

    /// <summary>ObjRender_SetScaleXYZ: the size factor along each axis (1 is the natural size). 1, 1, 1 at first.</summary>
    public Vector3 Scale
    {
        get;
        set
        {
            field = value;
            Dnh_Object_SetScale(Handle, value.X, value.Y, value.Z);
        }
    } = Vector3.One;
}

/// <summary>
/// The tweens of <see cref="IObject2D.Position"/> and <see cref="IObject2D.Scale"/> (and their 3D twins): like the other tweens of a
/// drawn object (<see cref="DanmakufuObject.TweenAlpha"/>), they belong to the object and the latest of a property wins.
/// <code>yield return sprite.TweenPosition(new(192, 100), 60, Ease.InOutSine);</code>
/// </summary>
public static class PlacementTweens
{
    /// <summary>A tween of a 2D object's <see cref="IObject2D.Position"/>.</summary>
    /// <param name="obj">The object.</param>
    /// <param name="to">Where to go.</param>
    /// <param name="frames">How many frames it takes.</param>
    /// <param name="ease">The curve; <see cref="Ease.Linear"/> if left out.</param>
    public static Tween<Vector2> TweenPosition(this IObject2D obj, Vector2 to, int frames, Easing? ease = null) =>
        Drawn(obj).TweenOf("Position", () => obj.Position, v => obj.Position = v, to, frames, ease, Tween.Lerp);

    /// <summary>A tween of a 2D object's <see cref="IObject2D.Scale"/>: <c>yield return sprite.TweenScale(new(2, 2), 30, Ease.OutBack);</c></summary>
    /// <param name="obj">The object.</param>
    /// <param name="to">The size factor to reach across and down.</param>
    /// <param name="frames">How many frames it takes.</param>
    /// <param name="ease">The curve; <see cref="Ease.Linear"/> if left out.</param>
    public static Tween<Vector2> TweenScale(this IObject2D obj, Vector2 to, int frames, Easing? ease = null) =>
        Drawn(obj).TweenOf("Scale", () => obj.Scale, v => obj.Scale = v, to, frames, ease, Tween.Lerp);

    /// <summary>A tween of a 3D object's <see cref="IObject3D.Position"/>.</summary>
    /// <param name="obj">The object.</param>
    /// <param name="to">Where to go.</param>
    /// <param name="frames">How many frames it takes.</param>
    /// <param name="ease">The curve; <see cref="Ease.Linear"/> if left out.</param>
    public static Tween<Vector3> TweenPosition(this IObject3D obj, Vector3 to, int frames, Easing? ease = null) =>
        Drawn(obj).TweenOf("Position", () => obj.Position, v => obj.Position = v, to, frames, ease, Tween.Lerp);

    /// <summary>A tween of a 3D object's <see cref="IObject3D.Scale"/>.</summary>
    /// <param name="obj">The object.</param>
    /// <param name="to">The size factor to reach along each axis.</param>
    /// <param name="frames">How many frames it takes.</param>
    /// <param name="ease">The curve; <see cref="Ease.Linear"/> if left out.</param>
    public static Tween<Vector3> TweenScale(this IObject3D obj, Vector3 to, int frames, Easing? ease = null) =>
        Drawn(obj).TweenOf("Scale", () => obj.Scale, v => obj.Scale = v, to, frames, ease, Tween.Lerp);

    private static DanmakufuObject Drawn(object obj) =>
        obj as DanmakufuObject ?? throw new ArgumentException("only the engine's drawn objects can be tweened", nameof(obj));
}
