using System.Runtime.InteropServices;

namespace Danmakufu.Host;

/// <summary>
/// A player bomb's damage area (the old <c>ObjSpell</c>): invisible; hurts enemies it overlaps and, unless told otherwise,
/// erases the enemy shots there. The circle has to be set again every frame. Draw the bomb's looks with ordinary objects.
/// </summary>
/// <example>
/// <code>
/// if (SpellArea.Create() is { } blast &amp;&amp; Player.Current is { } player)
/// {
///     blast.Damage = 8;
///     blast.EraseShot = true;
///     for (int frame = 0; frame &lt; 60; frame++)
///     {
///         blast.SetCircle(player.X, player.Y, frame * 4);   // the shape holds for one frame
///         yield return Wait.Frame;
///     }
///     blast.Delete();
/// }
/// </code>
/// </example>
public sealed partial class SpellArea : StgObject
{
    private SpellArea(int handle) : base(handle) { }

    /// <summary>ObjSpell_Create: makes a bomb area (the player's, for a bomb); null if it could not be made.</summary>
    public static SpellArea? Create()
    {
        int handle = Stg_Spell_Create();
        return handle < 0 ? null : new SpellArea(handle);
    }

    /// <summary>Damage per frame to an enemy inside the area (ObjSpell_SetDamage).</summary>
    public double Damage
    {
        get;
        set
        {
            field = value;
            Stg_Spell_SetDamage(Handle, value);
        }
    }

    /// <summary>Whether enemy shots in the area are erased (ObjSpell_SetEraseShot; on by default).</summary>
    public bool EraseShot
    {
        get;
        set
        {
            field = value;
            Stg_Spell_SetEraseShot(Handle, value ? 1 : 0);
        }
    } = true;

    /// <summary>ObjSpell_SetIntersectionCircle, in playfield coordinates; valid for this frame only.</summary>
    public void SetCircle(float x, float y, float radius) => Stg_Spell_SetIntersectionCircle(Handle, x, y, radius);

    /// <summary>A rectangle, in playfield coordinates: the width runs along <paramref name="angle"/> (degrees). This frame only.</summary>
    public void SetRect(float x, float y, float width, float height, float angle = 0, float cornerRadius = 0) =>
        Stg_Spell_SetIntersectionRect(Handle, x, y, width, height, angle, cornerRadius);

    /// <summary>A capsule (everything within the radius of a segment), in playfield coordinates. This frame only.</summary>
    public void SetCapsule(float x1, float y1, float x2, float y2, float radius) =>
        Stg_Spell_SetIntersectionCapsule(Handle, x1, y1, x2, y2, radius);
}
