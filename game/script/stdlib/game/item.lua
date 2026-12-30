-- Items: what the player picks up - power, points, extra lives, bombs, and items of a script's own. Like a shot, an item is created
-- and driven by the stage (it falls, flies to the player when collected, is picked up ...); the script hears about it through the
-- item events (Events.itemGet, itemCollect, itemCancel). The built-in kinds are Enums.ItemType; a User item shows a picture of an
-- item data sheet (Item.loadData).
local Class = require("@std/core/class")
local StgObject = require("@std/game/stgobject")
local Enums = require("@std/core/enums")

local Item = Class.define(StgObject)

local property = Class.property

local function wrap(handle)
  if handle < 0 then return nil end -- the item cap was reached, or no stage is active
  return StgObject.wrap(Item, handle)
end

function Item.fromHandle(handle) return StgObject.wrap(Item, handle) end

Item.Type = Enums.ItemType

-- LoadItemData: loads an item data sheet (a .toml file); call it once before items refer to its ids. True if it loaded. A
-- block with the number of an Enums.ItemType gives that built-in item another look and other rules, for this stage.
function Item.loadData(path) return native.Stg_LoadItemData(path) ~= 0 end

-- CreateItemA1: a built-in item (an Enums.ItemType) at (x, y) worth `score` points, moving as items do by default. Nil if the item
-- cap was reached or no stage is active.
function Item.create(itemType, x, y, score)
  return wrap(native.Stg_CreateItemA1(itemType, x, y, score or 0))
end

-- CreateItemU1 / CreateItemU2: an item that shows picture `imageId` of the item data sheet. With `destX` and `destY` it flies to
-- that point.
function Item.createUser(imageId, x, y, score, destX, destY)
  if destX and destY then
    return wrap(native.Stg_CreateItemU2(imageId, x, y, destX, destY, score or 0))
  end
  return wrap(native.Stg_CreateItemU1(imageId, x, y, score or 0))
end

-- CreateItemScore: the number of points that floats up where an item was picked up.
function Item.createScoreText(score, x, y)
  return wrap(native.Stg_CreateItemScore(score, x, y))
end

-- CollectAllItems / CollectItemsInCircle / CancelCollectItems: send every item (or the ones inside a circle) to the player, or
-- stop the ones on their way.
function Item.collectAll() native.Stg_CollectItemsAll() end
function Item.collectInCircle(x, y, radius) native.Stg_CollectItemsInCircle(x, y, radius) end
function Item.cancelCollect() native.Stg_CancelCollectItems() end

-- SetItemAutoDeleteClip: how many pixels outside each side of the playfield an item may go before it is deleted (64 by default). There is no
-- limit at the top, where items come back down: `top` is not used.
function Item.setDeleteClip(left, top, right, bottom) native.Stg_SetItemAutoDeleteClip(left, top, right, bottom) end

-- SetItemTextureFilter: how every item picture is sampled (Enums.TextureFilter; Linear and Linear at the start).
function Item.setTextureFilter(minFilter, magFilter) native.Stg_SetItemTextureFilter(minFilter, magFilter) end

local function wrapAll(handles)
  local items = {}
  for i = 1, #handles do items[i] = Item.fromHandle(handles[i]) end
  return items
end

-- GetAllItemID: every item on the stage.
function Item.all() return wrapAll(native.Stg_GetAllItemId(10000)) end

-- GetItemIdInCircleA1 / A2: the items inside a circle, of one Enums.ItemType if `itemType` is given.
function Item.inCircle(x, y, radius, itemType)
  return wrapAll(native.Stg_GetItemIdInCircle(x, y, radius, itemType or 0, itemType ~= nil and 1 or 0, 10000))
end

-- ObjItem_SetMoveToPlayer: the item flies to the player.
function Item:moveToPlayer() native.Stg_Item_MoveToPlayer(self.handle) end

-- ObjItem_SetRenderScoreEnable: whether the score floats up when the item is picked up (on by default; write-only).
property(Item, "renderScore", nil, function(self, value) native.Stg_Item_SetRenderScoreEnable(self.handle, value and 1 or 0) end)

-- ObjItem_SetItemID / GetInfo(INFO_ITEM_TYPE): the picture of the item data sheet a User item shows. Read on a built-in item, its
-- Enums.ItemType (setting it there does nothing).
property(Item, "imageId",
  function(self) return native.Stg_Item_GetImageId(self.handle) end,
  function(self, value) native.Stg_Item_SetImageId(self.handle, value) end)

-- ObjItem_SetDefinedMovePatternA1 / GetInfo(INFO_ITEM_MOVE_TYPE): how the item moves, an Enums.ItemMoveType. Setting it replaces a
-- movement the script gave the item.
property(Item, "moveType",
  function(self) return native.Stg_Item_GetMoveType(self.handle) end,
  function(self, value) native.Stg_Item_SetMoveType(self.handle, value) end)

-- ObjItem_SetAutoCollectEnableFlags: which kinds of collection send the item to the player - Enums.ItemAutoCollect values added up
-- (All by default; None keeps it where it is whatever the player does). Write-only.
property(Item, "autoCollect", nil, function(self, value) native.Stg_Item_SetAutoCollectFlags(self.handle, value) end)

-- ObjItem_SetIntersectionRadius: how close the player has to come to pick the item up (16 by default; the player's own item radius
-- counts too). Write-only.
property(Item, "hitRadius", nil, function(self, value) native.Stg_Item_SetIntersectionRadius(self.handle, value) end)

-- ObjItem_SetIntersectionEnable / GetIntersectionEnable: whether the player picks the item up by touching it (true by default).
property(Item, "intersectionEnable",
  function(self) return native.Stg_Item_GetIntersectionEnable(self.handle) ~= 0 end,
  function(self, value) native.Stg_Item_SetIntersectionEnable(self.handle, value and 1 or 0) end)

-- ObjItem_SetMoveToPlayer / IsMoveToPlayer: whether the item is being collected - on its way to the player. Setting it true raises
-- Events.itemCollect (Enums.ItemCollectType.Single), false Events.itemCancel (Enums.ItemCancelType.Single), as collection would.
property(Item, "movingToPlayer",
  function(self) return native.Stg_Item_IsMoveToPlayer(self.handle) ~= 0 end,
  function(self, value) native.Stg_Item_SetMoveToPlayer(self.handle, value and 1 or 0) end)

-- ObjItem_Collect: the player gets the item now, wherever it is (even with intersectionEnable false).
function Item:collect() native.Stg_Item_Collect(self.handle) end

-- ObjItem_SetAutoDelete: whether the item is deleted when it leaves the item clip (true by default; write-only).
property(Item, "autoDelete", nil, function(self, value) native.Stg_Item_SetAutoDelete(self.handle, value and 1 or 0) end)

-- ObjItem_SetDefaultCollectMovement: whether an item being collected flies to the player by itself (true by default). False leaves
-- the flight to the script, which hears of the collection in Events.itemCollect. Write-only.
property(Item, "defaultCollectMovement", nil,
  function(self, value) native.Stg_Item_SetDefaultCollectMovement(self.handle, value and 1 or 0) end)

-- ObjItem_SetPositionRounding: the item is drawn at whole pixels (write-only).
property(Item, "positionRounding", nil, function(self, value) native.Stg_Item_SetPositionRounding(self.handle, value and 1 or 0) end)

return Item
