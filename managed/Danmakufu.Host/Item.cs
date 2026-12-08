using System.Runtime.InteropServices;

namespace Danmakufu.Host;

/// <summary>
/// Mirrors danmakufu::ItemType (Stg/StgItem.hpp) exactly - not a small, contiguous enum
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
/// A pickup item, created and driven by the native stage (Stg/StgHarness.hpp) -
/// like <see cref="Shot"/> and <see cref="Player"/>, a separate native handle space from
/// <see cref="DanmakufuObject"/>. Movement (homing toward the player once collected, falling
/// otherwise), rendering, and auto-delete-off-screen all happen natively once created.
/// </summary>
public sealed partial class Item : StgObject
{
    private Item(int handle) : base(handle) { }

    internal static Item FromHandle(int handle) => new(handle);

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

    /// <summary>CreateItemU2: a custom item that first moves to (destX, destY) and then falls.</summary>
    public static Item? CreateCustomA2(int imageId, float x, float y, float destX, float destY, long score)
    {
        int handle = Stg_CreateItemU2(imageId, x, y, destX, destY, score);
        return handle < 0 ? null : new Item(handle);
    }

    // ---- finding items ----

    /// <summary>GetAllItemID: every item on the stage.</summary>
    public static unsafe Item[] All()
    {
        int count;
        fixed (int* p = StageHandles.Buffer) count = Stg_GetAllItemId(p, StageHandles.Buffer.Length);
        return StageHandles.Wrap(count, FromHandle);
    }

    /// <summary>GetItemIdInCircleA1/A2: the items inside a circle, of one type if <paramref name="type"/> is given.</summary>
    public static unsafe Item[] InCircle(float x, float y, float radius, ItemType? type = null)
    {
        int count;
        fixed (int* p = StageHandles.Buffer)
            count = Stg_GetItemIdInCircle(x, y, radius, (int)(type ?? 0), type.HasValue ? 1 : 0, p, StageHandles.Buffer.Length);
        return StageHandles.Wrap(count, FromHandle);
    }

    // ---- collecting ----

    /// <summary>CollectAllItems: every item flies to the player.</summary>
    public static void CollectAll() => Stg_CollectItemsAll();

    /// <summary>CollectItemsInCircle.</summary>
    public static void CollectInCircle(float x, float y, float radius) => Stg_CollectItemsInCircle(x, y, radius);

    /// <summary>CancelCollectItems: the items on their way to the player stop.</summary>
    public static void CancelCollect() => Stg_CancelCollectItems();

    /// <summary>ObjItem_SetMoveToPlayer: this item flies to the player.</summary>
    public void MoveToPlayer() => Stg_Item_MoveToPlayer(Handle);

    /// <summary>ObjItem_SetRenderScoreEnable: whether its score floats up when it is picked up (on by default).</summary>
    public void SetRenderScore(bool enable) => Stg_Item_SetRenderScoreEnable(Handle, enable ? 1 : 0);

    /// <summary>SetItemAutoDeleteClip: how many pixels outside each side of the playfield an item may go before it is deleted.</summary>
    public static void SetAutoDeleteClip(int left, int top, int right, int bottom) =>
        Stg_SetItemAutoDeleteClip(left, top, right, bottom);

    /// <summary>SetItemTextureFilter: how every item picture is sampled (Linear and Linear at the start).</summary>
    public static void SetTextureFilter(TextureFilter min, TextureFilter mag) => Stg_SetItemTextureFilter((int)min, (int)mag);

    /// <summary>
    /// An item scales evenly: <paramref name="y"/> is ignored in favour of <paramref name="x"/>. Custom items only: the built-in
    /// kinds are always drawn the same way.
    /// </summary>
    public override void SetScale(float x, float y) => Stg_Item_SetScale(Handle, x);

    /// <summary>Spins the item's picture about its own centre, in degrees. Custom items only.</summary>
    public override void SetAngleZ(float degrees) => Stg_Item_SetAngleZ(Handle, degrees);
}
