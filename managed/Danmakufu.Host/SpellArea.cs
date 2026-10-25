using System.Runtime.InteropServices;

namespace Danmakufu.Host;

/// <summary>
/// A player bomb's damage area (the old <c>ObjSpell</c>): invisible; hurts enemies it overlaps and, unless told otherwise,
/// erases the enemy shots there. The circle has to be set again every frame. Draw the bomb's looks with ordinary objects.
/// </summary>
public sealed partial class SpellArea : StgObject
{
    private SpellArea(int handle) : base(handle) { }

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

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial int Stg_Spell_Create();

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Stg_Spell_SetDamage(int handle, double damage);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Stg_Spell_SetEraseShot(int handle, int erase);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial void Stg_Spell_SetIntersectionCircle(int handle, float x, float y, float radius);
}
