#pragma once

#include "Objects/ScriptObject.hpp"
#include "Stage/Movement.hpp"
#include "Stage/Intersection.hpp"
#include "Stage/ItemKind.hpp"

namespace danmakufu::stage {
// #include "Stage/Shot.hpp"

class ShotVertexBufferContainer;

class ItemDataList;
class ItemData;
struct ItemDataFrame;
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

  D3DTEXTUREFILTERTYPE filterMin_;
  D3DTEXTUREFILTERTYPE filterMag_;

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

  void SetTextureFilter(D3DTEXTUREFILTERTYPE min, D3DTEXTUREFILTERTYPE mag) {
    filterMin_ = min;
    filterMag_ = mag;
  }

  D3DTEXTUREFILTERTYPE GetTextureFilterMin() { return filterMin_; }

  D3DTEXTUREFILTERTYPE GetTextureFilterMag() { return filterMag_; }

  void CollectItemsAll();
  void CollectItemsInCircle(const geometry::Circle &circle);
  void CancelCollectItems();

  Vec<int> GetItemIdInCircle(int cx, int cy, Option<int> radius, Option<ItemType> itemType);
};

//*******************************************************************
// ItemPattern
//*******************************************************************
class ItemPattern : public MovePattern {
public:
  using ItemMoveType = danmakufu::stage::ItemMoveType;

  ItemMoveType itemMoveType;

protected:
  int frame_;
  bool toPlayerStarted_ = false; // the flight to the player begins at its own speed, whatever the item was doing before

  double speed_;
  double angDirection_;

  Math::DVec2 posTo_;

public:
  ItemPattern(MoveObject *target);

  MovePattern *Clone() const override { return new ItemPattern(*this); }

  void Activate(MovePattern *src) override {}

  void Move() override;

  double GetSpeed() const override { return speed_; }

  double GetDirectionAngle() const override { return angDirection_; }

  MovePatternType GetType() const override { return MovePatternType::Item; }

  void SetToPosition(const Math::DVec2 &pos) { posTo_ = pos; }
};

struct ItemSheet;

//*******************************************************************
// ItemDataList
//*******************************************************************
class ItemDataList {
private:
  BTreeMap<String, std::list<Box<ShotVertexBufferContainer>>> mapVertexBuffer_;
  HashMap<int, Box<ItemData>> mapData_; // by id: 0 and up, or a built-in item's

  void _AddSheet(const danmakufu::stage::ItemSheet &sheet, BTreeMap<int, Box<ItemData>> &mapData);

  void _LoadVertexBuffers(const String &name, Rc<Texture> texture, const Vec<ItemData *> &listAddData);

public:
  ItemData *GetData(int id) const {
    auto itr = mapData_.find(id);
    return itr != mapData_.end() ? itr->second.get() : nullptr;
  }

  bool AddItemDataList(const String &path, bool bReload);
};

// One frame of an item graphic, complete before ItemData keeps a list of them
struct ItemDataFrame {
  ItemDataList *listItemData_;

  // See ShotDataFrame's equivalent comment - only holds the frame's texture now.
  ShotVertexBufferContainer *pVertexBuffer_;

  irect rcSrc_;
  rect rcDst_;

  size_t frame_;

public:
  ItemDataFrame();

  irect *GetSourceRect() { return &rcSrc_; }

  rect *GetDestRect() { return &rcDst_; }

  ShotVertexBufferContainer *GetVertexBufferContainer() { return pVertexBuffer_; }

  static rect LoadDestRect(irect *src);
};

//*******************************************************************
// ItemData
//*******************************************************************
class ItemData {
  friend ItemDataList;

private:
  ItemDataList *listItemData_;

  // int typeItem_;
  BlendMode typeRender_;

  int alpha_;

  Box<ItemData> dataOut_;

  Vec<ItemDataFrame> listFrame_;
  size_t totalFrame_;

  ItemKind kind_;

public:
  ItemData(ItemDataList *listItemData);

  const ItemKind &GetKind() const { return kind_; }

  // int GetItemType() { return typeItem_; }
  BlendMode GetRenderType() const { return typeRender_; }

  int GetAlpha() const { return alpha_; }

  ItemData *GetOutData() { return dataOut_.get(); }

  ItemDataFrame *GetFrame(size_t frame);

  size_t GetFrameCount() const { return listFrame_.size(); }
};

//*******************************************************************
// ItemObject
//*******************************************************************
class ItemObject : public script::ShaderObject, public MoveObject, public IntersectionObject {
  friend ItemManager;

public:
  enum class CollectType {
    PlayerScope,
    PlayerPoc,
    InCircle,
    Single,
    CollectAll,
  };
  enum class CancelType {
    PlayerDead,
    Single,
    CancelAll,
  };

  static constexpr int MoveToPlayerFlag_None = 0;
  static constexpr int MoveToPlayerFlag_CollectAllItems = 1 << 0;
  static constexpr int MoveToPlayerFlag_PlayerScope = 1 << 1;
  static constexpr int MoveToPlayerFlag_PlayerPoc = 1 << 2;
  static constexpr int MoveToPlayerFlag_Circle = 1 << 3;
  static constexpr int MoveToPlayerFlag_All = MoveToPlayerFlag_CollectAllItems | MoveToPlayerFlag_PlayerScope |
                                              MoveToPlayerFlag_PlayerPoc | MoveToPlayerFlag_Circle;

protected:
  int frameWork_;
  int idImage_; // the block of an item sheet it goes by; -1: none
  Weak<Texture> renderTarget_;

  // Found once a frame, by ItemManager::LoadRenderQueue
  ItemData *renderData_{nullptr};
  BlendMode renderBlend_{BlendMode::NONE};

public:
  ItemType itemType;

  int64_t score;
  bool useDefaultScoreText;

  bool isMovingToPlayer; // Is the item supposed to be homing in on the player right now?
  int moveToPlayerFlags; // MoveToPlayer permissions

  bool canAutoDelete;
  bool isIntersectEnable;
  uint32_t itemIntersectRadius;

  bool isDefaultCollectionMove;
  bool isRoundingPosition;

protected:
  void _DeleteInAutoClip();
  void _CreateScoreItem();
  void _NotifyItemGet();

  ItemData *_GetItemData();

public:
  ItemObject(StageController *stageController);

  void Clone(script::ObjectBase *src) override;

  bool HasNormalRendering() override { return false; }

  void Work() override;

  void SetRenderState() override {}

  void Render() override {};

  virtual void Render(BlendMode targetBlend);
  // Adds what is not a picture of a sheet to the manager's digits
  virtual void RenderDigits() {}

  void Intersect(IntersectionTarget *ownTarget, IntersectionTarget *otherTarget) override;

  void SetRenderTarget(Rc<Texture> texture) override { renderTarget_ = texture; }

  void SetImageID(int id);
  int GetImageID() const { return idImage_; }

  // What the item's sheet says of its kind
  const ItemKind &GetKind();

  void SetX(float x) override {
    position[0] = x;
    script::DrawableObject::SetX(x);
  }

  void SetY(float y) override {
    position[1] = y;
    script::DrawableObject::SetY(y);
  }

  void SetColor(int r, int g, int b) override;
  void SetAlpha(int alpha) override;

  void SetToPosition(const Math::DVec2 &pos);

  int GetFrameWork() const { return frameWork_; }

  ItemPattern::ItemMoveType GetMoveType();
  void SetMoveType(ItemPattern::ItemMoveType type);

  void NotifyItemCollectEvent(CollectType type, uint64_t eventParam);
  void NotifyItemCancelEvent(CancelType type);
};

// The number that floats up where an item was picked up
class ScoreTextItem : public ItemObject {
  int frameDelete_;

public:
  ScoreTextItem(StageController *stageController);

  void Clone(script::ObjectBase *src) override;

  void Work() override;
  void Render(BlendMode targetBlend) override {}
  void RenderDigits() override;
  void Intersect(IntersectionTarget *ownTarget, IntersectionTarget *otherTarget) override;
};
} // namespace danmakufu::stage
