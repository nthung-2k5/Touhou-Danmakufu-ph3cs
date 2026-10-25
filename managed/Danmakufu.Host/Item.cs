using System.Runtime.InteropServices;

namespace Danmakufu.Host;

/// <summary>
/// Mirrors danmakufu::ItemType (Common/StgItem.hpp) exactly - not a small, contiguous enum
/// (built-in types are negative offsets from -256*256), so these values are the native ones
/// verbatim, not renumbered.
/// </summary>
public enum ItemType
{
    OneUp = -256 * 256,
    OneUpSmall,
    Spell,
    SpellSmall,
    Power,
    PowerSmall,
    Point,
    PointSmall,

    ScoreText,
    Bonus,

    User = 0,
}

/// <summary>
/// A pickup item, created and driven by the native, VM-free StgHarness (Common/StgHarness.hpp) -
/// like <see cref="Shot"/> and <see cref="Player"/>, a separate native handle space from
/// <see cref="DanmakufuObject"/>. Movement (homing toward the player once collected, falling
/// otherwise), rendering, and auto-delete-off-screen all happen natively once created.
/// </summary>
public sealed partial class Item : StgObject
{
    private Item(int handle) : base(handle) { }

    /// <summary>Loads an item-data sheet (the classic #ItemData script format) - only needed before <see cref="CreateCustomA1"/>; built-in types (<see cref="ItemType"/> other than <see cref="ItemType.User"/>) render via a fixed sprite sheet baked into the native item manager.</summary>
    public static bool LoadItemData(string path) => Stg_LoadItemData(path) != 0;

    /// <summary>Spawns a built-in item type (1UP/Bomb/Power/Point/ScoreText/Bonus). Note: a native pre-existing quirk (not fixed here) means Bonus and ScoreText both actually spawn as a plain custom-graphic item rather than their own dedicated visuals.</summary>
    public static Item? CreateA1(ItemType type, float x, float y, long score)
    {
        int handle = Stg_CreateItemA1((int)type, x, y, score);
        return handle < 0 ? null : new Item(handle);
    }

    /// <summary>Spawns a custom-graphic item using imageId from the sheet loaded via <see cref="LoadItemData"/>.</summary>
    public static Item? CreateCustomA1(int imageId, float x, float y, long score)
    {
        int handle = Stg_CreateItemU1(imageId, x, y, score);
        return handle < 0 ? null : new Item(handle);
    }

    /// <summary>A floating score popup - not collectible, fades and deletes itself automatically after 30 frames.</summary>
    public static Item? CreateScore(long score, float x, float y)
    {
        int handle = Stg_CreateItemScore(score, x, y);
        return handle < 0 ? null : new Item(handle);
    }

    [LibraryImport(HostBridge.NativeLibraryName, StringMarshalling = StringMarshalling.Utf8)]
    private static partial int Stg_LoadItemData(string path);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial int Stg_CreateItemA1(int itemType, float x, float y, long score);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial int Stg_CreateItemU1(int imageId, float x, float y, long score);

    [LibraryImport(HostBridge.NativeLibraryName)]
    private static partial int Stg_CreateItemScore(long score, float x, float y);

}
