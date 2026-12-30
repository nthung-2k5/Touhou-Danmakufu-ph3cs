# @std/game/item

<!-- Written by tools/gen_bindings.py from the typed stubs in data/game/types/std - do not edit by hand; edit the stubs. -->

[Luau API reference](README.md)

`require("@std/game/item")`

Items: what the player picks up - power, points, extra lives, bombs, and items of a script's own. Like a shot, an item is created
and driven by the stage; the script hears about it through the item events (Events.itemGet, itemCollect, itemCancel). The built-in
kinds are Enums.ItemType; a User item shows a picture of an item data sheet (Item.loadData).

```lua
local life = Item.create(Item.Type.OneUp, boss.x, boss.y, 1000)
task.wait(120)
if life then life:moveToPlayer() end   -- nil: the stage holds no more items
Item.collectInCircle(player.x, player.y, 100)
```

## Functions

- `Item.fromHandle(handle: number): Item` - The item behind an object handle (one an event or a native call gave you).
- `Item.loadData(path: string): boolean` - LoadItemData: loads an item data sheet (a .toml file); call it once before items refer to its ids. True if it loaded.
- `Item.create(itemType: number, x: number, y: number, score: number?): Item?` - CreateItemA1: a built-in item (an Enums.ItemType) at (x, y) worth `score` points, moving as items do by default. Nil if the item cap was reached or no stage is active.
- `Item.createUser(imageId: number, x: number, y: number, score: number?, destX: number?, destY: number?): Item?` - CreateItemU1 / CreateItemU2: an item that shows picture `imageId` of the item data sheet. With `destX` and `destY` it flies to that point.
- `Item.collectAll()` - CollectAllItems / CollectItemsInCircle / CancelCollectItems: send every item (or the ones inside a circle) to the player, or stop the ones on their way.
- `Item.collectInCircle(x: number, y: number, radius: number)` - CollectItemsInCircle: sends the items inside the circle to the player.
- `Item.cancelCollect()` - CancelCollectItems: the items on their way to the player stop and fall again.
- `Item.setDeleteClip(left: number, top: number, right: number, bottom: number)` - SetItemAutoDeleteClip: how many pixels outside each side of the playfield an item may go before it is deleted (64 by default). There is no limit at the top, where items come back down: `top` is not used.
- `Item.setTextureFilter(minFilter: number, magFilter: number)` - SetItemTextureFilter: how every item picture is sampled (Enums.TextureFilter; Linear and Linear at the start).
- `Item.all(): { Item }` - GetAllItemID: every item on the stage.
- `Item.inCircle(x: number, y: number, radius: number, itemType: number?): { Item }` - GetItemIdInCircleA1 / A2: the items inside a circle, of one Enums.ItemType if `itemType` is given.
- `Item.createScoreText(score: number, x: number, y: number): Item?` - CreateItemScore: the number of points that floats up where an item was picked up.

## Type `Item` (also everything in `StgObject.StgObject`)

| field | type | |
| --- | --- | --- |
| `moveToPlayer` | `(self: Item) -> ()` | ObjItem_SetMoveToPlayer: the item flies to the player. |
| `renderScore` | `boolean` | ObjItem_SetRenderScoreEnable: whether the score floats up when the item is picked up (on by default; write-only). |
| `imageId` | `number` | ObjItem_SetItemID / GetInfo(INFO_ITEM_TYPE): the picture of the item data sheet a User item shows; on a built-in item, its Enums.ItemType. |
| `moveType` | `number` | ObjItem_SetDefinedMovePatternA1 / GetInfo(INFO_ITEM_MOVE_TYPE): how the item moves, an Enums.ItemMoveType. |
| `autoCollect` | `number` | ObjItem_SetAutoCollectEnableFlags: which kinds of collection send the item to the player, Enums.ItemAutoCollect values added up (All by default; write-only). |
| `hitRadius` | `number` | ObjItem_SetIntersectionRadius: how close the player has to come to pick the item up (16 by default; write-only). |
| `intersectionEnable` | `boolean` | ObjItem_SetIntersectionEnable / GetIntersectionEnable: whether the player picks the item up by touching it. |
| `movingToPlayer` | `boolean` | ObjItem_SetMoveToPlayer / IsMoveToPlayer: whether the item is on its way to the player. Setting it raises Events.itemCollect (true) or Events.itemCancel (false). |
| `collect` | `(self: Item) -> ()` | ObjItem_Collect: the player gets the item now, wherever it is. |
| `autoDelete` | `boolean` | ObjItem_SetAutoDelete: whether the item is deleted when it leaves the item clip (write-only). |
| `defaultCollectMovement` | `boolean` | ObjItem_SetDefaultCollectMovement: whether an item being collected flies to the player by itself (write-only). |
| `positionRounding` | `boolean` | ObjItem_SetPositionRounding: the item is drawn at whole pixels (write-only). |
