using System.Runtime.InteropServices;

namespace Danmakufu.Host;

/// <summary>How an item moves (ObjItem_SetDefinedMovePatternA1); mirrors StgMovePattern_Item::ItemMoveType.</summary>
public enum ItemMoveType
{
    None = 0,
    ToPosition = 1,
    Down = 2,
    ToPlayer = 3,
    ScoreText = 4,
}

/// <summary>Which kinds of collection send an item to the player (ObjItem_SetAutoCollectEnableFlags).</summary>
[Flags]
public enum ItemAutoCollect
{
    None = 0,
    CollectAll = 1,
    PlayerScope = 2,
    CollectionLine = 4,
    InCircle = 8,
    All = CollectAll | PlayerScope | CollectionLine | InCircle,
}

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

    /// <summary>
    /// ObjItem_SetItemID / GetInfo(INFO_ITEM_TYPE): the picture of the item data sheet a User item shows. Read on a built-in item,
    /// its <see cref="ItemType"/> (setting it there does nothing).
    /// </summary>
    public int ImageId
    {
        get => Stg_Item_GetImageId(Handle);
        set => Stg_Item_SetImageId(Handle, value);
    }

    /// <summary>ObjItem_SetDefinedMovePatternA1 / GetInfo(INFO_ITEM_MOVE_TYPE): how the item moves.</summary>
    public ItemMoveType MoveType
    {
        get => (ItemMoveType)Stg_Item_GetMoveType(Handle);
        set => Stg_Item_SetMoveType(Handle, (int)value);
    }

    /// <summary>ObjItem_SetAutoCollectEnableFlags: which kinds of collection send the item to the player (all by default).</summary>
    public void SetAutoCollect(ItemAutoCollect kinds) => Stg_Item_SetAutoCollectFlags(Handle, (int)kinds);

    /// <summary>ObjItem_SetIntersectionRadius: how close the player has to come to pick the item up (16 by default).</summary>
    public void SetHitRadius(int radius) => Stg_Item_SetIntersectionRadius(Handle, radius);

    /// <summary>ObjItem_SetIntersectionEnable / GetIntersectionEnable: whether the player picks the item up by touching it.</summary>
    public bool IntersectionEnable
    {
        get => Stg_Item_GetIntersectionEnable(Handle) != 0;
        set => Stg_Item_SetIntersectionEnable(Handle, value ? 1 : 0);
    }

    /// <summary>
    /// ObjItem_SetMoveToPlayer / IsMoveToPlayer: whether the item is on its way to the player. Setting it raises the item-collect
    /// event (true) or the item-cancel event (false), as collection would.
    /// </summary>
    public bool MovingToPlayer
    {
        get => Stg_Item_IsMoveToPlayer(Handle) != 0;
        set => Stg_Item_SetMoveToPlayer(Handle, value ? 1 : 0);
    }

    /// <summary>ObjItem_Collect: the player gets the item now, wherever it is.</summary>
    public void Collect() => Stg_Item_Collect(Handle);

    /// <summary>ObjItem_SetAutoDelete: whether the item is deleted when it leaves the item clip (on by default).</summary>
    public void SetAutoDelete(bool enable) => Stg_Item_SetAutoDelete(Handle, enable ? 1 : 0);

    /// <summary>
    /// ObjItem_SetDefaultCollectMovement: whether an item being collected flies to the player by itself (on by default). Off leaves
    /// the flight to the script.
    /// </summary>
    public void SetDefaultCollectMovement(bool enable) => Stg_Item_SetDefaultCollectMovement(Handle, enable ? 1 : 0);

    /// <summary>ObjItem_SetPositionRounding: the item is drawn at whole pixels.</summary>
    public void SetPositionRounding(bool enable) => Stg_Item_SetPositionRounding(Handle, enable ? 1 : 0);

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
