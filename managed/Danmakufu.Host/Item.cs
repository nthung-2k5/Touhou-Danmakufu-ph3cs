using System.Runtime.InteropServices;

namespace Danmakufu.Host;

/// <summary>How an item moves (ObjItem_SetDefinedMovePatternA1, ObjItem_GetInfo(INFO_ITEM_MOVE_TYPE)).</summary>
public enum ItemMoveType
{
    /// <summary>The item does not move by itself.</summary>
    None = 0,
    /// <summary>Flies to the point it was given, then falls.</summary>
    ToPosition = 1,
    /// <summary>Falls down the screen (how an item moves at first).</summary>
    Down = 2,
    /// <summary>Flies to the player (being collected).</summary>
    ToPlayer = 3,
    /// <summary>A score number that floats up and fades.</summary>
    ScoreText = 4,
}

/// <summary>Which kinds of collection send an item to the player (ObjItem_SetAutoCollectEnableFlags).</summary>
[Flags]
public enum ItemAutoCollect
{
    /// <summary>Nothing collects the item: the player has to touch it.</summary>
    None = 0,
    /// <summary><see cref="Item.CollectAll"/> (CollectAllItems) collects it.</summary>
    CollectAll = 1,
    /// <summary>The player's item scope collects it (<see cref="Player.SetItemPickupRadius"/>).</summary>
    PlayerScope = 2,
    /// <summary>The player being above the collection line collects it.</summary>
    CollectionLine = 4,
    /// <summary><see cref="Item.CollectInCircle"/> (CollectItemsInCircle) collects it.</summary>
    InCircle = 8,
    /// <summary>Every kind of collection (the default).</summary>
    All = CollectAll | PlayerScope | CollectionLine | InCircle,
}

/// <summary>
/// The engine's built-in items (the old <c>ITEM_1UP</c>, <c>ITEM_SPELL</c> ...), and <see cref="User"/> for an item of an item data
/// sheet. The built-in ones are negative numbers far from 0, so they never meet the picture numbers of a sheet.
/// </summary>
public enum ItemType
{
    /// <summary>An extra life (<c>ITEM_1UP</c>).</summary>
    OneUp = -256 * 256,
    /// <summary>A piece of an extra life (<c>ITEM_1UP_S</c>).</summary>
    OneUpSmall,
    /// <summary>An extra bomb (<c>ITEM_SPELL</c>).</summary>
    Spell,
    /// <summary>A piece of a bomb (<c>ITEM_SPELL_S</c>).</summary>
    SpellSmall,
    /// <summary>Large power item (<c>ITEM_POWER</c>).</summary>
    Power,
    /// <summary>Small power item (<c>ITEM_POWER_S</c>).</summary>
    PowerSmall,
    /// <summary>Large point item (<c>ITEM_POINT</c>).</summary>
    Point,
    /// <summary>Small point item (<c>ITEM_POINT_S</c>).</summary>
    PointSmall,

    /// <summary>A score number shown where something was collected (<c>ITEM_SCORE</c>).</summary>
    ScoreText,
    /// <summary>The bonus item a cancelled shot turns into (<c>ITEM_BONUS</c>).</summary>
    Bonus,

    /// <summary>An item of the loaded item data sheet (<c>ITEM_USER</c>); its picture is its own image id.</summary>
    User = 0,
}

/// <summary>
/// An item the player picks up (the old <c>ObjItem_*</c> and <c>CreateItem*</c> functions), a stage object like <see cref="Shot"/>.
/// Once made it moves, draws, flies to the player when collected and deletes itself off screen by itself; what picking it up does
/// is the script's, through <see cref="Events.ItemGet"/>.
/// </summary>
/// <example>
/// <code>
/// Item? life = Item.CreateA1(ItemType.OneUp, Boss.X, Boss.Y, score: 1000);
/// yield return Wait.Frames(120);
/// life?.MoveToPlayer();
/// if (Player.Current is { } player) Item.CollectInCircle(player.X, player.Y, 100);
/// </code>
/// </example>
public sealed partial class Item : StgObject
{
    private Item(int handle) : base(handle) { }

    internal static Item FromHandle(int handle) => new(handle);

    /// <summary>LoadItemData: loads an item data sheet (the classic <c>#UserItemData</c> format, see docs/scripting/reference/shot-item-sheets.md) that the pictures of custom items come from; the built-in items have pictures of their own. False if it could not be read.</summary>
    public static bool LoadItemData(string path) => Stg_LoadItemData(path) != 0;

    /// <summary>CreateItemA1: makes a built-in item worth <paramref name="score"/> at (<paramref name="x"/>, <paramref name="y"/>); null at the item cap. <see cref="ItemType.Bonus"/> and <see cref="ItemType.ScoreText"/> come out as plain custom items: use <see cref="CreateScore"/> for a score number.</summary>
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

    /// <summary>
    /// SetItemAutoDeleteClip: how many pixels outside each side of the playfield an item may go before it is deleted (64 by default).
    /// There is no limit at the top, where items come back down: <paramref name="top"/> is not used.
    /// </summary>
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
