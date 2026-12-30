#include "danmakufu/interop/ItemInterop.hpp"

#include "danmakufu/core/Math.hpp"
#include "danmakufu/geometry/Intersect.hpp"
#include "danmakufu/geometry/Shapes.hpp"
#include "danmakufu/interop/StageSupport.hpp"
#include "danmakufu/stage/item/ItemManager.hpp"
#include "danmakufu/stage/item/ItemObject.hpp"
#include "danmakufu/stage/ItemKind.hpp"
#include "danmakufu/stage/StageController.hpp"

using namespace danmakufu;
using namespace danmakufu::interop;
using namespace danmakufu::stage;

void Stg_CollectItemsAll() {
  if (StageController *stage = currentStage()) stage->GetItemManager()->CollectItemsAll();
}

void Stg_CollectItemsInCircle(const float x, const float y, const float radius) {
  if (StageController *stage = currentStage()) {
    stage->GetItemManager()->CollectItemsInCircle(geometry::Circle(x, y, radius));
  }
}

void Stg_CancelCollectItems() {
  if (StageController *stage = currentStage()) stage->GetItemManager()->CancelCollectItems();
}

void Stg_SetItemAutoDeleteClip(const int32_t left, const int32_t top, const int32_t right, const int32_t bottom) {
  if (StageController *stage = currentStage()) {
    stage->GetItemManager()->SetItemDeleteClip(irect::fromLTRB(-left, -top, right, bottom));
  }
}

int32_t Stg_GetAllItemId(int32_t *out, const int32_t max) {
  StageController *stage = currentStage();
  if (!stage || !out || max <= 0) return 0;
  return copyIds(stage->GetItemManager()->GetItemIdInCircle(0, 0, std::nullopt, std::nullopt), out, max);
}

int32_t Stg_GetItemIdInCircle(
  const float x, const float y, const float radius, const int32_t itemType, const int32_t hasType, int32_t *out, const int32_t max
) {
  StageController *stage = currentStage();
  if (!stage || !out || max <= 0) return 0;
  std::optional<ItemType> type;
  if (hasType) type = static_cast<ItemType>(itemType);
  return copyIds(stage->GetItemManager()->GetItemIdInCircle(static_cast<int>(x), static_cast<int>(y), static_cast<int>(radius), type), out, max);
}

int32_t Stg_LoadItemData(const char *pathUtf8) {
  StageController *stage = currentStage();
  if (!stage || !pathUtf8) return 0;

  return stage->GetItemManager()->LoadItemData(pathUtf8) ? 1 : 0;
}

int32_t Stg_CreateItemA1(const int32_t itemType, const float x, const float y, const int64_t score) {
  StageController *stage = currentStage();
  if (!stage) return -1;

  ItemManager *itemManager = stage->GetItemManager();
  if (itemManager->GetItemCount() >= ItemManager::ITEM_MAX) return -1;

  Rc<ItemObject> obj = itemManager->CreateItem(static_cast<ItemType>(itemType));
  const int id = stage->GetMainObjectManager()->AddObject(obj);
  if (id < 0) return -1;

  itemManager->AddItem(obj);

  obj->SetX(x);
  obj->SetY(y);
  obj->score = score;
  obj->SetToPosition(Math::DVec2{static_cast<double>(x), static_cast<double>(y) - 128});

  return id;
}

int32_t Stg_CreateItemU2(
  const int32_t imageId, const float x, const float y, const float destX, const float destY, const int64_t score
) {
  const int32_t id = Stg_CreateItemU1(imageId, x, y, score);
  if (id < 0) return id;

  if (auto obj = std::dynamic_pointer_cast<ItemObject>(currentStage()->GetMainObjectManager()->GetObject(id))) {
    obj->SetMoveType(ItemPattern::ItemMoveType::ToPosition); // whatever the sheet's start_move says
    obj->SetToPosition(Math::DVec2{static_cast<double>(destX), static_cast<double>(destY)});
  }
  return id;
}

void Stg_SetDefaultBonusItemEnable(const int32_t enable) {
  if (StageController *stage = currentStage()) stage->GetItemManager()->useDefaultBonusItem = enable != 0;
}

int32_t Stg_SetBonusItem(const int32_t id) {
  StageController *stage = currentStage();
  return stage && stage->GetItemManager()->SetBonusItem(id) ? 1 : 0;
}

namespace {
ItemObject *getStgItem(const int32_t handle) {
  StageController *stage = currentStage();
  if (!stage) return nullptr;
  return dynamic_cast<ItemObject *>(stage->GetMainObjectManager()->GetObject(handle).get());
}
} // namespace

void Stg_Item_SetRenderScoreEnable(const int32_t handle, const int32_t enable) {
  if (ItemObject *item = getStgItem(handle)) item->useDefaultScoreText = enable != 0;
}

void Stg_Item_SetScale(const int32_t handle, const float scale) {
  if (ItemObject *item = getStgItem(handle)) item->SetScale(vec3{scale, scale, 1.f});
}

void Stg_Item_SetAngleZ(const int32_t handle, const float degrees) {
  if (ItemObject *item = getStgItem(handle)) {
    vec3 angle = item->GetAngle();
    angle.z = glm::radians(degrees);
    item->SetAngle(angle);
  }
}

void Stg_Item_MoveToPlayer(const int32_t handle) {
  if (ItemObject *item = getStgItem(handle)) item->SetMoveType(ItemPattern::ItemMoveType::ToPlayer);
}

int32_t Stg_CreateItemU1(const int32_t imageId, const float x, const float y, const int64_t score) {
  StageController *stage = currentStage();
  if (!stage) return -1;

  ItemManager *itemManager = stage->GetItemManager();
  if (itemManager->GetItemCount() >= ItemManager::ITEM_MAX) return -1;

  Rc<ItemObject> obj = itemManager->CreateSheetItem(imageId);
  const int id = stage->GetMainObjectManager()->AddObject(obj);
  if (id < 0) return -1;

  itemManager->AddItem(obj);

  obj->SetX(x);
  obj->SetY(y);
  obj->score = score;
  obj->SetToPosition(Math::DVec2{static_cast<double>(x), static_cast<double>(y) - 128});

  return id;
}

int32_t Stg_CreateItemScore(const int64_t score, const float x, const float y) {
  StageController *stage = currentStage();
  if (!stage) return -1;

  ItemManager *itemManager = stage->GetItemManager();
  if (itemManager->GetItemCount() >= ItemManager::ITEM_MAX) return -1;

  Rc<ScoreTextItem> obj(new ScoreTextItem(stage));
  const int id = stage->GetMainObjectManager()->AddObject(obj);
  if (id < 0) return -1;

  itemManager->AddItem(obj);
  obj->SetX(x);
  obj->SetY(y);
  obj->score = score;

  return id;
}

void Stg_SetItemTextureFilter(const int32_t minFilter, const int32_t magFilter) {
  if (StageController *stage = currentStage()) stage->GetItemManager()->SetTextureFilter(toFilter(minFilter), toFilter(magFilter));
}

void Stg_Item_SetImageId(const int32_t handle, const int32_t imageId) {
  if (ItemObject *item = getStgItem(handle)) item->SetImageID(imageId);
}

int32_t Stg_Item_GetImageId(const int32_t handle) {
  ItemObject *item = getStgItem(handle);
  return item ? item->GetImageID() : 0;
}

void Stg_Item_SetMoveType(const int32_t handle, const int32_t moveType) {
  using MoveType = ItemPattern::ItemMoveType;
  if (moveType < 0 || moveType > static_cast<int32_t>(MoveType::ScoreText)) return;
  if (ItemObject *item = getStgItem(handle)) item->SetMoveType(static_cast<MoveType>(moveType));
}

int32_t Stg_Item_GetMoveType(const int32_t handle) {
  ItemObject *item = getStgItem(handle);
  return item ? static_cast<int32_t>(item->GetMoveType()) : 0;
}

void Stg_Item_SetAutoCollectFlags(const int32_t handle, const int32_t flags) {
  if (ItemObject *item = getStgItem(handle)) item->moveToPlayerFlags = flags & ItemObject::MoveToPlayerFlag_All;
}

void Stg_Item_SetIntersectionRadius(const int32_t handle, const int32_t radius) {
  // kept squared, as the pickup test compares squared distances
  const auto r = static_cast<uint32_t>(std::max(radius, 0));
  if (ItemObject *item = getStgItem(handle)) item->itemIntersectRadius = r * r;
}

void Stg_Item_SetIntersectionEnable(const int32_t handle, const int32_t enable) {
  if (ItemObject *item = getStgItem(handle)) item->isIntersectEnable = enable != 0;
}

int32_t Stg_Item_GetIntersectionEnable(const int32_t handle) {
  ItemObject *item = getStgItem(handle);
  return item && item->isIntersectEnable ? 1 : 0;
}

void Stg_Item_SetMoveToPlayer(const int32_t handle, const int32_t enable) {
  ItemObject *item = getStgItem(handle);
  if (!item || item->isMovingToPlayer == (enable != 0)) return;
  item->isMovingToPlayer = enable != 0;
  if (item->isMovingToPlayer) {
    item->NotifyItemCollectEvent(ItemObject::CollectType::Single, 0);
  } else {
    item->NotifyItemCancelEvent(ItemObject::CancelType::Single);
  }
}

int32_t Stg_Item_IsMoveToPlayer(const int32_t handle) {
  ItemObject *item = getStgItem(handle);
  return item && item->isMovingToPlayer ? 1 : 0;
}

void Stg_Item_Collect(const int32_t handle) {
  ItemObject *item = getStgItem(handle);
  if (item && !item->IsDeleted()) item->Intersect(nullptr, nullptr);
}

void Stg_Item_SetAutoDelete(const int32_t handle, const int32_t enable) {
  if (ItemObject *item = getStgItem(handle)) item->canAutoDelete = enable != 0;
}

void Stg_Item_SetDefaultCollectMovement(const int32_t handle, const int32_t enable) {
  if (ItemObject *item = getStgItem(handle)) item->isDefaultCollectionMove = enable != 0;
}

void Stg_Item_SetPositionRounding(const int32_t handle, const int32_t enable) {
  if (ItemObject *item = getStgItem(handle)) item->isRoundingPosition = enable != 0;
}
