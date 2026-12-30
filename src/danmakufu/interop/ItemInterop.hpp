#pragma once

#include "danmakufu/interop/Interop.hpp"

// --- Item (ObjItem) ---
// Loads an item-data sheet (a .toml file, like the shot data) - needed before Stg_CreateItemU1; the engine loads the one of the
// built-in types itself.
DNH_INTEROP_API int32_t Stg_LoadItemData(const char *pathUtf8);

// itemType matches danmakufu::stage::ItemType's own encoding (stage/ItemKind.hpp) - not a small,
// contiguous enum (e.g. OneUp = -256*256), so the managed side mirrors the exact native values
// rather than remapping them. How each looks, moves and scores is in data/game/resource/stg/DefaultItems.toml.
// stage::ItemType::ScoreText makes an item without a picture, as in the original (Stg_CreateItemScore makes the number).
DNH_INTEROP_API int32_t Stg_CreateItemA1(int32_t itemType, float x, float y, int64_t score);

// Custom-graphic item - imageId indexes the sheet loaded via
// Stg_LoadItemData, same relationship shots have to Stg_LoadEnemyShotData/idShot.
DNH_INTEROP_API int32_t Stg_CreateItemU1(int32_t imageId, float x, float y, int64_t score);

// CreateItemU2: a custom item that first moves to (destX, destY) and then falls.
DNH_INTEROP_API int32_t Stg_CreateItemU2(
  int32_t imageId, float x, float y, float destX, float destY, int64_t score
);

// ObjItem_SetRenderScoreEnable: whether collecting the item shows its score as a floating number (on by default; a score of 0
// shows "0").
DNH_INTEROP_API void Stg_Item_SetRenderScoreEnable(int32_t handle, int32_t enable);

// SetDefaultBonusItemEnable: whether a shot that is cleared into an item makes the engine's own bonus item (off: the script
// makes its own on the shot-deleted event).
DNH_INTEROP_API void Stg_SetDefaultBonusItemEnable(int32_t enable);

// Which item a shot that is cleared into an item leaves from now on: a block of a loaded item sheet, or a built-in stage::ItemType (Bonus at
// first). 1 if there is such an item, 0 (and no change) if not or if no stage is active.
DNH_INTEROP_API int32_t Stg_SetBonusItem(int32_t id);

// An item's drawing: uniform scale, spin (degrees, around its own centre), and ITEM_MOVE_TOPLAYER.
DNH_INTEROP_API void Stg_Item_SetScale(int32_t handle, float scale);
DNH_INTEROP_API void Stg_Item_SetAngleZ(int32_t handle, float degrees);
DNH_INTEROP_API void Stg_Item_MoveToPlayer(int32_t handle);

// A floating score popup (stage::ScoreTextItem) - not collectible, fades and deletes itself
// after 30 frames (matches stage::ScoreTextItem::Work(), stage/item/ItemObject.cpp).
DNH_INTEROP_API int32_t Stg_CreateItemScore(int64_t score, float x, float y);

// CollectAllItems / CollectItemsInCircle / CancelCollectItems: send the items to the player, or stop the ones on their way.
DNH_INTEROP_API void Stg_CollectItemsAll();
DNH_INTEROP_API void Stg_CollectItemsInCircle(float x, float y, float radius);
DNH_INTEROP_API void Stg_CancelCollectItems();
// SetItemAutoDeleteClip / SetEnemyAutoDeleteClip: how many pixels outside each side of the playfield an item or an enemy may go before
// it is deleted (64 by default). Items have no limit at the top, where they come back down: their `top` is not used.
DNH_INTEROP_API void Stg_SetItemAutoDeleteClip(int32_t left, int32_t top, int32_t right, int32_t bottom);
DNH_INTEROP_API int32_t Stg_GetAllItemId(int32_t *out, int32_t max);
DNH_INTEROP_API int32_t Stg_GetItemIdInCircle(float x, float y, float radius, int32_t itemType, int32_t hasType, int32_t *out, int32_t max);
DNH_INTEROP_API void Stg_SetItemTextureFilter(int32_t minFilter, int32_t magFilter);

// --- Item objects (ObjItem_*) ---
// ObjItem_SetItemID: the picture of the item data sheet a User item shows. ObjItem_GetInfo(INFO_ITEM_TYPE): that picture for a User
// item, the Enums.stage::ItemType for a built-in one.
DNH_INTEROP_API void Stg_Item_SetImageId(int32_t handle, int32_t imageId);
DNH_INTEROP_API int32_t Stg_Item_GetImageId(int32_t handle);
// ObjItem_SetDefinedMovePatternA1 / GetInfo(INFO_ITEM_MOVE_TYPE): how the item moves, stage::ItemPattern::ItemMoveType (0 none,
// 1 to a point, 2 down, 3 to the player, 4 as score text).
DNH_INTEROP_API void Stg_Item_SetMoveType(int32_t handle, int32_t moveType);
DNH_INTEROP_API int32_t Stg_Item_GetMoveType(int32_t handle);
// ObjItem_SetAutoCollectEnableFlags: which kinds of collection send the item to the player (bits: 1 CollectAllItems, 2 the
// player's item scope, 4 the collection line, 8 CollectItemsInCircle; 15 all, the default; 0 none).
DNH_INTEROP_API void Stg_Item_SetAutoCollectFlags(int32_t handle, int32_t flags);
// ObjItem_SetIntersectionRadius: how close the player has to come to pick the item up (16 by default; the player's own item
// radius counts too).
DNH_INTEROP_API void Stg_Item_SetIntersectionRadius(int32_t handle, int32_t radius);
// ObjItem_SetIntersectionEnable / GetIntersectionEnable: whether the player can pick the item up by touching it.
DNH_INTEROP_API void Stg_Item_SetIntersectionEnable(int32_t handle, int32_t enable);
DNH_INTEROP_API int32_t Stg_Item_GetIntersectionEnable(int32_t handle);
// ObjItem_SetMoveToPlayer / IsMoveToPlayer: starts (raising the item-collect event) or stops (raising item-cancel) the item's
// flight to the player, as collection would.
DNH_INTEROP_API void Stg_Item_SetMoveToPlayer(int32_t handle, int32_t enable);
DNH_INTEROP_API int32_t Stg_Item_IsMoveToPlayer(int32_t handle);
// ObjItem_Collect: the player gets the item now, wherever it is (even with intersection off).
DNH_INTEROP_API void Stg_Item_Collect(int32_t handle);
// ObjItem_SetAutoDelete: whether the item is deleted when it leaves the item clip (on by default).
DNH_INTEROP_API void Stg_Item_SetAutoDelete(int32_t handle, int32_t enable);
// ObjItem_SetDefaultCollectMovement: whether an item being collected flies to the player by itself (on by default; off leaves the
// movement to the script, for the item-collect event).
DNH_INTEROP_API void Stg_Item_SetDefaultCollectMovement(int32_t handle, int32_t enable);
// ObjItem_SetPositionRounding: the item is drawn at whole pixels.
DNH_INTEROP_API void Stg_Item_SetPositionRounding(int32_t handle, int32_t enable);
