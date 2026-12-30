--!strict
-- Items: what the player picks up - power, points, extra lives, bombs, and items of a script's own. Like a shot, an item is created
-- and driven by the stage; the script hears about it through the item events (Events.itemGet, itemCollect, itemCancel). The built-in
-- kinds are Enums.ItemType; a User item shows a picture of an item data sheet (Item.loadData).
--
--     local life = Item.create(Item.Type.OneUp, boss.x, boss.y, 1000)
--     task.wait(120)
--     if life then life:moveToPlayer() end   -- nil: the stage holds no more items
--     Item.collectInCircle(player.x, player.y, 100)
local StgObject = require("@std/game/stgobject")
local Enums = require("@std/core/enums")

export type Item = StgObject.StgObject & {
  --- ObjItem_SetMoveToPlayer: the item flies to the player.
  moveToPlayer: (self: Item) -> (),
  --- ObjItem_SetRenderScoreEnable: whether the score floats up when the item is picked up (on by default; write-only).
  renderScore: boolean,
  --- ObjItem_SetItemID / GetInfo(INFO_ITEM_TYPE): the picture of the item data sheet a User item shows; on a built-in item, its Enums.ItemType.
  imageId: number,
  --- ObjItem_SetDefinedMovePatternA1 / GetInfo(INFO_ITEM_MOVE_TYPE): how the item moves, an Enums.ItemMoveType.
  moveType: number,
  --- ObjItem_SetAutoCollectEnableFlags: which kinds of collection send the item to the player, Enums.ItemAutoCollect values added up (All by default; write-only).
  autoCollect: number,
  --- ObjItem_SetIntersectionRadius: how close the player has to come to pick the item up (16 by default; write-only).
  hitRadius: number,
  --- ObjItem_SetIntersectionEnable / GetIntersectionEnable: whether the player picks the item up by touching it.
  intersectionEnable: boolean,
  --- ObjItem_SetMoveToPlayer / IsMoveToPlayer: whether the item is on its way to the player. Setting it raises Events.itemCollect (true) or Events.itemCancel (false).
  movingToPlayer: boolean,
  --- ObjItem_Collect: the player gets the item now, wherever it is.
  collect: (self: Item) -> (),
  --- ObjItem_SetAutoDelete: whether the item is deleted when it leaves the item clip (write-only).
  autoDelete: boolean,
  --- ObjItem_SetDefaultCollectMovement: whether an item being collected flies to the player by itself (write-only).
  defaultCollectMovement: boolean,
  --- ObjItem_SetPositionRounding: the item is drawn at whole pixels (write-only).
  positionRounding: boolean,
}

local Item = {}

--- The same as Enums.ItemType.
Item.Type = Enums.ItemType

--- The item behind an object handle (one an event or a native call gave you).
function Item.fromHandle(handle: number): Item return nil :: any end
--- LoadItemData: loads an item data sheet (a .toml file); call it once before items refer to its ids. True if it loaded.
function Item.loadData(path: string): boolean return true end
--- CreateItemA1: a built-in item (an Enums.ItemType) at (x, y) worth `score` points, moving as items do by default. Nil if the item cap was reached or no stage is active.
function Item.create(itemType: number, x: number, y: number, score: number?): Item? return nil end
--- CreateItemU1 / CreateItemU2: an item that shows picture `imageId` of the item data sheet. With `destX` and `destY` it flies to that point.
function Item.createUser(imageId: number, x: number, y: number, score: number?, destX: number?, destY: number?): Item? return nil end
--- CollectAllItems / CollectItemsInCircle / CancelCollectItems: send every item (or the ones inside a circle) to the player, or stop the ones on their way.
function Item.collectAll(): () end
--- CollectItemsInCircle: sends the items inside the circle to the player.
function Item.collectInCircle(x: number, y: number, radius: number): () end
--- CancelCollectItems: the items on their way to the player stop and fall again.
function Item.cancelCollect(): () end
--- SetItemAutoDeleteClip: how many pixels outside each side of the playfield an item may go before it is deleted (64 by default). There is no limit at the top, where items come back down: `top` is not used.
function Item.setDeleteClip(left: number, top: number, right: number, bottom: number): () end
--- SetItemTextureFilter: how every item picture is sampled (Enums.TextureFilter; Linear and Linear at the start).
function Item.setTextureFilter(minFilter: number, magFilter: number): () end
--- GetAllItemID: every item on the stage.
function Item.all(): { Item } return {} end
--- GetItemIdInCircleA1 / A2: the items inside a circle, of one Enums.ItemType if `itemType` is given.
function Item.inCircle(x: number, y: number, radius: number, itemType: number?): { Item } return {} end
--- CreateItemScore: the number of points that floats up where an item was picked up.
function Item.createScoreText(score: number, x: number, y: number): Item? return nil end

return Item
