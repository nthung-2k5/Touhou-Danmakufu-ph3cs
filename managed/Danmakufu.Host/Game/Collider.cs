namespace Danmakufu;

/// <summary>
/// A hit shape to attach to an enemy or the player (<see cref="Enemy.Collider"/>, <see cref="Player.Collider"/>). Attached once, it
/// follows the object as it moves (it does not turn with it): nothing has to be registered again every frame. Offsets are from the
/// object's position.
/// <code>Boss.Collider(hurtbox: Collider.Circle(32), body: Collider.Circle(24));</code>
/// </summary>
public readonly record struct Collider
{
    internal enum ShapeKind { Circle, Rect, Capsule }

    internal ShapeKind Kind { get; private init; }
    internal float X { get; private init; }
    internal float Y { get; private init; }
    internal float X2 { get; private init; }
    internal float Y2 { get; private init; }
    internal float Width { get; private init; }
    internal float Height { get; private init; }
    internal float Angle { get; private init; }
    internal float Radius { get; private init; }

    /// <summary>A circle of <paramref name="radius"/> at (<paramref name="offsetX"/>, <paramref name="offsetY"/>) from the object.</summary>
    public static Collider Circle(float radius, float offsetX = 0, float offsetY = 0) =>
        new() { Kind = ShapeKind.Circle, Radius = radius, X = offsetX, Y = offsetY };

    /// <summary>
    /// A rectangle centred at (<paramref name="offsetX"/>, <paramref name="offsetY"/>); <paramref name="width"/> runs along
    /// <paramref name="angle"/> (degrees); <paramref name="cornerRadius"/> rounds its corners.
    /// </summary>
    public static Collider Rect(float width, float height, float offsetX = 0, float offsetY = 0, float angle = 0, float cornerRadius = 0) =>
        new() { Kind = ShapeKind.Rect, Width = width, Height = height, X = offsetX, Y = offsetY, Angle = angle, Radius = cornerRadius };

    /// <summary>Everything within <paramref name="radius"/> of the segment (x1, y1)-(x2, y2), in offsets from the object.</summary>
    public static Collider Capsule(float x1, float y1, float x2, float y2, float radius) =>
        new() { Kind = ShapeKind.Capsule, X = x1, Y = y1, X2 = x2, Y2 = y2, Radius = radius };
}

/// <summary>Which side an enemy's hit shape meets.</summary>
public enum HitRoute
{
    /// <summary>The player's shots and spells, and the player (the old <c>ObjEnemy_AddIntersectionCircleA</c>).</summary>
    Both = 0,

    /// <summary>The player's shots and spells only: where the enemy can be hurt.</summary>
    Hurtbox = 1,

    /// <summary>The player only: where touching the enemy hurts the player.</summary>
    Body = 2,
}

public sealed partial class Enemy
{
    /// <summary>
    /// The enemy's hit shapes, attached once; they replace every shape added before. <paramref name="hurtbox"/>: where the player's
    /// shots and spells hit it; <paramref name="body"/>: where touching it hurts the player; <paramref name="both"/>: a shape that does
    /// both. They follow the enemy and sit where it is drawn in the frame. More shapes: <see cref="AddCollider"/>.
    /// </summary>
    public void Collider(Collider? hurtbox = null, Collider? body = null, Collider? both = null)
    {
        Stg_Enemy_ClearColliders(Handle);
        if (both is { } b) AddCollider(HitRoute.Both, b);
        if (hurtbox is { } h) AddCollider(HitRoute.Hurtbox, h);
        if (body is { } p) AddCollider(HitRoute.Body, p);
    }

    /// <summary>Attaches one more hit shape, meeting the side <paramref name="route"/> names.</summary>
    public void AddCollider(HitRoute route, Collider shape)
    {
        switch (shape.Kind)
        {
            case Danmakufu.Collider.ShapeKind.Circle:
                Stg_Enemy_AddColliderCircle(Handle, (int)route, shape.X, shape.Y, shape.Radius);
                break;
            case Danmakufu.Collider.ShapeKind.Rect:
                Stg_Enemy_AddColliderRect(Handle, (int)route, shape.X, shape.Y, shape.Width, shape.Height, shape.Angle, shape.Radius);
                break;
            case Danmakufu.Collider.ShapeKind.Capsule:
                Stg_Enemy_AddColliderCapsule(Handle, (int)route, shape.X, shape.Y, shape.X2, shape.Y2, shape.Radius);
                break;
        }
    }

    /// <summary>Removes every hit shape attached to the enemy (not the ones set for one frame).</summary>
    public void ClearColliders() => Stg_Enemy_ClearColliders(Handle);

    /// <summary>Something to wait for: done once the enemy's life is down to 0, or it is deleted. <c>yield return Boss.Defeated;</c></summary>
    public Yield Defeated => Wait.Until(() => IsDeleted || Life <= 0);
}

public sealed partial class Player
{
    /// <summary>
    /// The player's hit circle and the graze ring <paramref name="graze"/> pixels beyond it, attached once (they replace the ones there
    /// were). <c>Collider(Collider.Circle(1), graze: 20)</c>.
    /// </summary>
    /// <exception cref="ArgumentException"><paramref name="hitbox"/> is not a circle.</exception>
    public void Collider(Collider hitbox, float graze)
    {
        if (hitbox.Kind != Danmakufu.Collider.ShapeKind.Circle) throw new ArgumentException("A player's hitbox is a circle.", nameof(hitbox));
        Stg_Player_ClearIntersection(Handle);
        Stg_Player_AddIntersectionCircle(Handle, hitbox.X, hitbox.Y, hitbox.Radius, graze);
    }
}

public abstract partial class StgObject
{
    /// <summary>Something to wait for: done once the object is deleted. <c>yield return shot.Deleted;</c></summary>
    public Yield Deleted => Wait.Until(() => IsDeleted);

    /// <summary>
    /// The running task belongs to this object from here on (instead of the one it belonged to, if any): it ends at its next wait once
    /// the object is deleted. If the object is already gone the task ends right here.
    /// <code>
    /// yield return Frames(60);
    /// yield return ball.OwnTask(); // the rest only runs while the ball exists
    /// </code>
    /// </summary>
    public Yield OwnTask() => TaskManager.TakeOwnership(this);
}
