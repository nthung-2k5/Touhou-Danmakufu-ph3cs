#pragma once

#include "danmakufu/core/Math.hpp"
#include "danmakufu/core/Types.hpp"
#include "danmakufu/geometry/Shapes.hpp"
#include "danmakufu/graphics/RenderObject.hpp"
#include "danmakufu/graphics/RenderState.hpp"
#include "danmakufu/stage/ItemKind.hpp"

namespace danmakufu::stage {
class StageController;
class ItemDataList;
class ItemObject;

//*******************************************************************
// ItemManager
//*******************************************************************
class ItemManager {
public:
  enum {
    ITEM_MAX = 10000,

    BLEND_COUNT = 8,
  };

protected:
  static Array<BlendMode, BLEND_COUNT> blendTypeRenderOrder;

  struct RenderQueue {
    size_t count{0};
    uint32_t blends{0}; // a bit for each BlendMode among them
    Vec<ItemObject *> listItem;
  };

protected:
  StageController *stageController_;

  Box<SpriteList2D> listSpriteDigit_;

  Box<ItemDataList> listItemData_;

  std::list<Rc<ItemObject>> listObj_;
  Vec<RenderQueue> listRenderQueue_; // one for each render pri

  std::list<geometry::Circle> listCircleToPlayer_;

  irect rcDeleteClip_;

  TextureFilter filterMin_;
  TextureFilter filterMag_;

  // What the items draw through (ItemObject::Render)
  danmakufu::QuadBatchPool quadBatches_;

  bool bAllItemToPlayer_;
  bool bCancelToPlayer_;

public:
  bool useDefaultBonusItem;

private:
  int bonusItem_{static_cast<int>(ItemType::Bonus)}; // the id, in the item sheets, of what a cleared shot leaves

public:
  double defaultItemSpeedMultiplier;

public:
  ItemManager(StageController *stageController);

  void Work();
  void Render(u16 subLayer);
  void LoadRenderQueue();
  size_t GetRenderQueueCount() const { return listRenderQueue_.size(); } // the sub-layers Render() knows

  danmakufu::QuadBatchPool &GetQuadBatches() { return quadBatches_; }

  void AddItem(const Rc<ItemObject> &obj) { listObj_.push_back(obj); }

  [[nodiscard]] size_t GetItemCount() const { return listObj_.size(); }

  [[nodiscard]] SpriteList2D *GetDigitRenderer() const { return listSpriteDigit_.get(); }

  [[nodiscard]] ItemDataList *GetItemDataList() const { return listItemData_.get(); }

  bool LoadItemData(const String &path, bool bReload = false);

  Rc<ItemObject> CreateItem(ItemType type);

  // An item of block `id` of the item sheets: a built-in one, or a custom one with that picture
  Rc<ItemObject> CreateSheetItem(int id);

  // Which item cleared shots leave from now on. False, and no change, if no sheet has the id.
  bool SetBonusItem(int id);

  // What a shot cleared into an item leaves at (x, y)
  void DropBonusItem(double x, double y);

  void SetItemDeleteClip(const irect &clip) { rcDeleteClip_ = clip; }

  irect *GetItemDeleteClip() { return &rcDeleteClip_; }

  void SetTextureFilter(TextureFilter min, TextureFilter mag) {
    filterMin_ = min;
    filterMag_ = mag;
  }

  TextureFilter GetTextureFilterMin() { return filterMin_; }

  TextureFilter GetTextureFilterMag() { return filterMag_; }

  void CollectItemsAll();
  void CollectItemsInCircle(const geometry::Circle &circle);
  void CancelCollectItems();

  Vec<int> GetItemIdInCircle(int cx, int cy, Option<int> radius, Option<ItemType> itemType);
};
} // namespace danmakufu::stage
