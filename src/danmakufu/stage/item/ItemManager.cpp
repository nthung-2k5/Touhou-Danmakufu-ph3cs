#include "danmakufu/stage/item/ItemManager.hpp"

#include "danmakufu/core/Exception.hpp"
#include "danmakufu/core/Log.hpp"
#include "danmakufu/core/Math.hpp"
#include "danmakufu/core/Types.hpp"
#include "danmakufu/Engine.hpp"
#include "danmakufu/geometry/Intersect.hpp"
#include "danmakufu/geometry/Shapes.hpp"
#include "danmakufu/graphics/FrameRenderer.hpp"
#include "danmakufu/graphics/LayerOrder.hpp"
#include "danmakufu/graphics/RenderLayer.hpp"
#include "danmakufu/graphics/RenderObject.hpp"
#include "danmakufu/graphics/RenderState.hpp"
#include "danmakufu/graphics/Texture.hpp"
#include "danmakufu/stage/item/ItemData.hpp"
#include "danmakufu/stage/item/ItemObject.hpp"
#include "danmakufu/stage/ItemKind.hpp"
#include "danmakufu/stage/Player.hpp"
#include "danmakufu/stage/StageController.hpp"
#include "danmakufu/utility/ScriptPath.hpp"

using namespace danmakufu;
using namespace danmakufu::stage;

//*******************************************************************
// ItemManager
//*******************************************************************
ItemManager::ItemManager(StageController *stageController) {
  stageController_ = stageController;

  listItemData_ = std::make_unique<ItemDataList>();

  const String dir = PathProperty::GetModuleDirectory() + "resource/img/";

  {
    listSpriteDigit_.reset(new SpriteList2D());

    String pathDigit = PathProperty::GetUnique(dir + "System_Stg_Digit.png");
    listSpriteDigit_->material.texture = TextureManager::instance().createFromFile(pathDigit, false);
  }

  rcDeleteClip_ = irect::fromLTRB(-64, 0, 64, 64);

  filterMin_ = TextureFilter::Linear;
  filterMag_ = TextureFilter::Linear;

  // The built-in items are a sheet like any other. The stage goes on without it: its built-in items are not seen then.
  const String pathDefault = PathProperty::GetUnique(PathProperty::GetModuleDirectory() + "resource/stg/DefaultItems.toml");
  bool loaded = false;
  try {
    loaded = LoadItemData(pathDefault);
  } catch (Exception &e) {
    DNH_LOG_ERROR("{}", e.what());
  }
  if (!loaded) DNH_LOG_ERROR("The built-in items have no pictures or rules: [{}] could not be loaded", pathDefault);

  bCancelToPlayer_ = false;
  bAllItemToPlayer_ = false;

  useDefaultBonusItem = true;
  defaultItemSpeedMultiplier = 1;

  {
    // One for each sub-layer (items are always RenderLayer::World); LoadRenderQueue() adds more for the layers scripts define
    listRenderQueue_.resize(LayerOrder::ENGINE_COUNT);
  }
}

void ItemManager::Work() {
  auto objPlayer = stageController_->GetPlayerObject();
  if (objPlayer == nullptr) return;

  float px = static_cast<float>(objPlayer->GetX());
  float py = static_cast<float>(objPlayer->GetY());
  int playerRadiusSq = static_cast<int>(objPlayer->GetItemIntersectionRadius() * objPlayer->GetItemIntersectionRadius());
  int playerPOC = objPlayer->GetAutoItemCollectY();

  for (auto itr = listObj_.begin(); itr != listObj_.end();) {
    auto &obj = *itr;

    if (obj->IsDeleted()) {
      // obj->Clear();
      itr = listObj_.erase(itr);
    } else {
      if (objPlayer->GetState() != PlayerObject::STATE_NORMAL) {
        // If player is dead, cancel existing move-to-player movement
        if (obj->isMovingToPlayer) {
          obj->isMovingToPlayer = false;
          obj->NotifyItemCancelEvent(ItemObject::CancelType::PlayerDead);
        }
      } else {
        float dx = static_cast<float>(px - obj->position[0]);
        float dy = static_cast<float>(py - obj->position[1]);
        int radius = static_cast<int>(dx * dx + dy * dy);

        // The player picks an item up within its own item radius (24 pixels by default, ph3's GetItemIntersectionRadius), or within the
        // item's, whichever is larger
        if (obj->isIntersectEnable && (static_cast<uint32_t>(radius) <= obj->itemIntersectRadius || radius <= playerRadiusSq)) {
          obj->Intersect(nullptr, nullptr);
        } else {
          int flags = obj->moveToPlayerFlags;

          if (bCancelToPlayer_ && obj->isMovingToPlayer) {
            // If receiving cancel event, set value to false and emit event

            obj->isMovingToPlayer = false;
            obj->NotifyItemCancelEvent(ItemObject::CancelType::CancelAll);
          } else if (flags != 0 && !obj->isMovingToPlayer) {
            struct Param {
              ItemObject::CollectType typeCollect;
              uint64_t eventParam;
            };

            Option<Param> moveToPlayer;

            if ((flags & ItemObject::MoveToPlayerFlag_PlayerScope) && radius <= playerRadiusSq) {
              // Player item scope collection

              moveToPlayer = {
                  ItemObject::CollectType::PlayerScope,
                  (uint64_t)objPlayer->GetItemIntersectionRadius(),
              };
            } else if ((flags & ItemObject::MoveToPlayerFlag_CollectAllItems) && bAllItemToPlayer_) {
              // CollectAllItems collection

              moveToPlayer = {
                  ItemObject::CollectType::CollectAll,
                  0,
              };
            } else if ((flags & ItemObject::MoveToPlayerFlag_PlayerPoc) && py <= playerPOC) {
              // POC collection

              moveToPlayer = {
                  ItemObject::CollectType::PlayerPoc,
                  (uint64_t)playerPOC,
              };
            } else if (flags & ItemObject::MoveToPlayerFlag_Circle) {
              // CollectItemsInCircle collection

              for (geometry::Circle &circle : listCircleToPlayer_) {
                float rr = circle.GetR() * circle.GetR();

                double distSq = Math::HypotSq(obj->position[0] - circle.GetX(), obj->position[1] - circle.GetY());

                if (distSq <= rr) {
                  moveToPlayer = {
                      ItemObject::CollectType::InCircle,
                      (uint64_t)circle.GetR(),
                  };
                }
              }
            }

            if (moveToPlayer) {
              obj->isMovingToPlayer = true;
              obj->NotifyItemCollectEvent(moveToPlayer->typeCollect, moveToPlayer->eventParam);
            }
          }
        }
      }

      ++itr;
    }
  }

  listCircleToPlayer_.clear();

  bAllItemToPlayer_ = false;
  bCancelToPlayer_ = false;
}

Array<BlendMode, ItemManager::BLEND_COUNT> ItemManager::blendTypeRenderOrder = {
    BlendMode::ADD_ARGB, BlendMode::ADD_RGB,     BlendMode::SHADOW, BlendMode::MULTIPLY,
    BlendMode::SUBTRACT, BlendMode::INV_DESTRGB, BlendMode::ALPHA,  BlendMode::ALPHA_INV,
};

// The score numbers all go into the one listSpriteDigit_, enqueued exactly once per frame: unlike the QuadBatchPool the items draw
// through, a SpriteList2D can't be rebuilt and enqueued again for the next sub-layer within a frame (the collect pass enqueues a
// pointer, not a snapshot). So they are drawn here, before the per-sub-layer Render() walk, at the stage's item sub-layer.
void ItemManager::LoadRenderQueue() {
  quadBatches_.reset();

  for (size_t i = 0; i < listRenderQueue_.size(); ++i) {
    listRenderQueue_[i].count = 0;
    listRenderQueue_[i].blends = 0;
  }

  listSpriteDigit_->clear();

  for (auto &obj : listObj_) {
    if (obj->IsDeleted() || !obj->IsActive() || !obj->IsVisible()) continue;

    obj->RenderDigits();

    ItemData *data = obj->_GetItemData();
    if (data == nullptr) continue;
    obj->renderData_ = data;
    obj->renderBlend_ = obj->GetBlendType() == BlendMode::NONE ? data->GetRenderType() : obj->GetBlendType();

    const size_t subLayer = obj->GetRenderSubLayer();
    if (subLayer >= listRenderQueue_.size()) listRenderQueue_.resize(subLayer + 1);
    auto &[count, blends, listItem] = listRenderQueue_[subLayer];

    if (count >= listItem.size()) listItem.resize(std::max<size_t>(32, listItem.size() * 2));
    listItem[count++] = obj.get();
    blends |= 1U << (static_cast<uint32_t>(obj->renderBlend_) & 31U);
  }

  u16 itemSubLayer = stageController_->GetStageInformation()->GetItemObjectSubLayer();

  listSpriteDigit_->blendMode = BlendMode::ADD_ARGB;
  listSpriteDigit_->layer = RenderLayer::World;
  listSpriteDigit_->subLayer = itemSubLayer;
  engine().frameRenderer().layers().enqueue(*listSpriteDigit_);
}

void ItemManager::Render(const u16 subLayer) {
  if (subLayer >= listRenderQueue_.size()) return;

  const auto &[count, blends, renderItems] = listRenderQueue_[subLayer];
  if (count == 0) return;

  for (auto blend : blendTypeRenderOrder) {
    if (!(blends & (1U << static_cast<uint32_t>(blend)))) continue;
    for (size_t i = 0; i < count; ++i) {
      ItemObject *pItem = renderItems[i];
      pItem->Render(blend);
    }
  }
}

bool ItemManager::LoadItemData(const String &path, bool bReload) {
  return listItemData_->AddItemDataList(path, bReload);
}

Rc<ItemObject> ItemManager::CreateItem(ItemType type) {
  auto res = std::make_shared<ItemObject>(stageController_);
  if (isBuiltInItem(static_cast<int>(type))) {
    res->SetImageID(static_cast<int>(type));
    res->SetMoveType(res->GetKind().startMove);
  }
  res->itemType = type;

  return res;
}

Rc<ItemObject> ItemManager::CreateSheetItem(const int id) {
  if (isBuiltInItem(id)) return CreateItem(static_cast<ItemType>(id));

  Rc<ItemObject> res = CreateItem(ItemType::User);
  res->SetImageID(id);
  res->SetMoveType(res->GetKind().startMove);
  return res;
}

bool ItemManager::SetBonusItem(const int id) {
  if (listItemData_->GetData(id) == nullptr) return false;
  bonusItem_ = id;
  return true;
}

void ItemManager::DropBonusItem(const double x, const double y) {
  if (!useDefaultBonusItem || GetItemCount() >= ITEM_MAX) return;

  Rc<ItemObject> obj = CreateSheetItem(bonusItem_);
  if (stageController_->GetMainObjectManager()->AddObject(obj) == script::ID_INVALID) return;
  AddItem(obj);

  // (both positions: it is drawn this frame, before it first moves)
  obj->SetX(static_cast<float>(x));
  obj->SetY(static_cast<float>(y));
  obj->position = {x, y};
  obj->SetToPosition(Math::DVec2{x, y - 128});

  const ItemKind &kind = obj->GetKind();
  obj->score = static_cast<int64_t>(kind.bonusBase + static_cast<double>(stageController_->GetStageInformation()->GetGraze()) * kind.bonusPerGraze);
}

void ItemManager::CollectItemsAll() { bAllItemToPlayer_ = true; }

void ItemManager::CollectItemsInCircle(const geometry::Circle &circle) { listCircleToPlayer_.push_back(circle); }

void ItemManager::CancelCollectItems() { bCancelToPlayer_ = true; }

Vec<int> ItemManager::GetItemIdInCircle(int cx, int cy, Option<int> radius, Option<ItemType> itemType) {
  int r = radius.has_value() ? *radius : 0;
  const int64_t rr = int64_t{r} * r;

  Vec<int> res;
  for (Rc<ItemObject> &obj : listObj_) {
    if (obj->IsDeleted()) continue;
    if (itemType.has_value() && (*itemType != obj->itemType)) continue;

    bool inRadius = Math::HypotSq<int64_t>(static_cast<int>(cx - obj->position[0]), static_cast<int>(cy - obj->position[1])) <= rr;
    if (!radius.has_value() || inRadius) res.push_back(obj->GetObjectID());
  }

  return res;
}
