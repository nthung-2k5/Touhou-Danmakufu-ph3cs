--!strict
-- Items: what the player picks up - power, points, extra lives, bombs, and items of a script's own. Like a shot, an item is created
-- and driven by the stage; the script hears about it through the item events (onItemGet, onItemCollect, onItemCancel). The built-in
-- kinds are Enums.ItemType; a User item shows a picture of an item data sheet (Item.loadData).
local StgObject = require("@std/stgobject")
local Enums = require("@std/enums")

export type Item = StgObject.StgObject & {
  --- ObjItem_SetMoveToPlayer: the item flies to the player.
  moveToPlayer: (self: Item) -> (),
  --- ObjItem_SetRenderScoreEnable: whether the score floats up when the item is picked up (on by default; write-only).
  renderScore: boolean,
}

local Item = {}

--- The same as Enums.ItemType.
Item.Type = Enums.ItemType

function Item.fromHandle(handle: number): Item return nil :: any end
--- LoadItemData: loads an item data sheet (#UserItemData format); call it once before items refer to its ids. True if it loaded.
function Item.loadData(path: string): boolean return true end
--- CreateItemA1: a built-in item (an Enums.ItemType) at (x, y) worth `score` points, moving as items do by default. Nil if the item cap was reached or no stage is active.
function Item.create(itemType: number, x: number, y: number, score: number?): Item? return nil end
--- CreateItemU1 / CreateItemU2: an item that shows picture `imageId` of the item data sheet. With `destX` and `destY` it flies to that point.
function Item.createUser(imageId: number, x: number, y: number, score: number?, destX: number?, destY: number?): Item? return nil end
--- CollectAllItems / CollectItemsInCircle / CancelCollectItems: send every item (or the ones inside a circle) to the player, or stop the ones on their way.
function Item.collectAll(): () end
function Item.collectInCircle(x: number, y: number, radius: number): () end
function Item.cancelCollect(): () end
--- SetItemAutoDeleteClip: how many pixels outside each side of the playfield an item may go before it is deleted.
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
