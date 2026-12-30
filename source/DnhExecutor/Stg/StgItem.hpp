#pragma once

#include "../Objects/DxObject.hpp"
#include "StgCommon.hpp"
#include "StgIntersection.hpp"
// #include "StgShot.hpp"

// DxScript*-family types (Objects/DxObject.hpp) live in namespace danmakufu - needed unqualified
// below (StgItemObject's base class list etc.), same fix as StgShot.hpp/StgPlayer.hpp/StgEnemy.hpp.
using namespace danmakufu;

class StgShotVertexBufferContainer;

class StgItemDataList;
class StgItemData;
struct StgItemDataFrame;
class StgItemObject;

enum class ItemType {
  OneUp = -256 * 256,
  OneUpSmall,
  Spell,
  SpellSmall,
  Power,
  PowerSmall,
  Point,
  PointSmall,

  ScoreText, // Default score text objects
  Bonus,     // Default bullet cancel items

  User = 0,
};

//*******************************************************************
// StgItemManager
//*******************************************************************
class StgItemManager {
public:
  enum {
    ITEM_MAX = 10000,

    BLEND_COUNT = 8,
  };

protected:
  static Array<BlendMode, BLEND_COUNT> blendTypeRenderOrder;

  struct RenderQueue {
    size_t count{0};
    Vec<StgItemObject *> listItem;
  };

protected:
  StgStageController *stageController_;

  Box<SpriteList2D> listSpriteItem_;
  Box<SpriteList2D> listSpriteDigit_;

  Box<StgItemDataList> listItemData_;

  std::list<Rc<StgItemObject>> listObj_;
  Vec<RenderQueue> listRenderQueue_; // one for each render pri

  std::list<DxCircle> listCircleToPlayer_;

  irect rcDeleteClip_;

  D3DTEXTUREFILTERTYPE filterMin_;
  D3DTEXTUREFILTERTYPE filterMag_;

  // What the items with a picture of their own draw (StgItemObject_User::Render)
  danmakufu::QuadBatchPool quadBatches_;

  bool bAllItemToPlayer_;
  bool bCancelToPlayer_;

public:
  bool useDefaultBonusItem;
  double defaultItemSpeedMultiplier;

public:
  StgItemManager(StgStageController *stageController);

  void Work();
  void Render(u16 subLayer);
  void LoadRenderQueue();
  size_t GetRenderQueueCount() const { return listRenderQueue_.size(); } // the sub-layers Render() knows

  danmakufu::QuadBatchPool &GetQuadBatches() { return quadBatches_; }

  void AddItem(const Rc<StgItemObject> &obj) { listObj_.push_back(obj); }

  [[nodiscard]] size_t GetItemCount() const { return listObj_.size(); }

  [[nodiscard]] SpriteList2D *GetItemRenderer() const { return listSpriteItem_.get(); }

  [[nodiscard]] SpriteList2D *GetDigitRenderer() const { return listSpriteDigit_.get(); }

  [[nodiscard]] StgItemDataList *GetItemDataList() const { return listItemData_.get(); }

  bool LoadItemData(const String &path, bool bReload = false);

  Rc<StgItemObject> CreateItem(ItemType type);

  void SetItemDeleteClip(const irect &clip) { rcDeleteClip_ = clip; }

  irect *GetItemDeleteClip() { return &rcDeleteClip_; }

  void SetTextureFilter(D3DTEXTUREFILTERTYPE min, D3DTEXTUREFILTERTYPE mag) {
    filterMin_ = min;
    filterMag_ = mag;
  }

  D3DTEXTUREFILTERTYPE GetTextureFilterMin() { return filterMin_; }

  D3DTEXTUREFILTERTYPE GetTextureFilterMag() { return filterMag_; }

  void CollectItemsAll();
  void CollectItemsInCircle(const DxCircle &circle);
  void CancelCollectItems();

  Vec<int> GetItemIdInCircle(int cx, int cy, Option<int> radius, Option<ItemType> itemType);
};

//*******************************************************************
// StgMovePattern_Item
//*******************************************************************
class StgMovePattern_Item : public StgMovePattern {
public:
  enum class ItemMoveType {
    None,
    ToPosition, // Move to the specified target position
    Down,       // Downwards, default
    ToPlayer,   // Yeet to player
    ScoreText,  // Yeet to player but score
  };

  ItemMoveType itemMoveType;

protected:
  int frame_;
  bool toPlayerStarted_ = false; // the flight to the player begins at its own speed, whatever the item was doing before

  double speed_;
  double angDirection_;

  Math::DVec2 posTo_;

public:
  StgMovePattern_Item(StgMoveObject *target);

  StgMovePattern *Clone() const override { return new StgMovePattern_Item(*this); }

  void Activate(StgMovePattern *src) override {}

  void Move() override;

  double GetSpeed() const override { return speed_; }

  double GetDirectionAngle() const override { return angDirection_; }

  MovePatternType GetType() const override { return MovePatternType::Item; }

  void SetToPosition(const Math::DVec2 &pos) { posTo_ = pos; }
};

//*******************************************************************
// StgItemDataList
//*******************************************************************
class StgItemDataList {
private:
  BTreeMap<String, std::list<Box<StgShotVertexBufferContainer>>> mapVertexBuffer_;
  Vec<Box<StgItemData>> listData_;

  void _ScanItem(BTreeMap<int, Box<StgItemData>> &mapData, Scanner &scanner);
  static void _ScanAnimation(StgItemData *itemData, Scanner &scanner);

  void _LoadVertexBuffers(const String &name, Rc<Texture> texture, const Vec<StgItemData *> &listAddData);

public:
  StgItemData *GetData(int id) { return id >= 0 && id < listData_.size() ? listData_[id].get() : nullptr; }

  bool AddItemDataList(const String &path, bool bReload);
};

// One frame of an item graphic, complete before StgItemData keeps a list of them
struct StgItemDataFrame {
  StgItemDataList *listItemData_;

  // See StgShotDataFrame's equivalent comment - only holds the frame's texture now.
  StgShotVertexBufferContainer *pVertexBuffer_;

  irect rcSrc_;
  rect rcDst_;

  size_t frame_;

public:
  StgItemDataFrame();

  irect *GetSourceRect() { return &rcSrc_; }

  rect *GetDestRect() { return &rcDst_; }

  StgShotVertexBufferContainer *GetVertexBufferContainer() { return pVertexBuffer_; }

  static rect LoadDestRect(irect *src);
};

// What a kind of item does and how it is drawn, beyond its pictures: the optional keys of an ItemData block. An item whose sheet
// says nothing, or which has none, goes by these defaults.
struct StgItemKind {
  using MoveType = StgMovePattern_Item::ItemMoveType;

  float scale{1.f};                // scale: of both pictures, before the scale a script gives the item
  D3DCOLOR outColor{0xffffffff};   // out_color: multiplies the `out` picture
  Option<float> outY;              // out_y: where the middle of the `out` picture is drawn; unset: against the top edge
  Option<float> outFrom;           // out_from: the `out` picture shows from this y up; unset: once the item is out of sight
  MoveType startMove{MoveType::ToPosition}; // start_move
  bool addScore{true};             // add_score: picking it up adds its score
  bool scoreText{true};            // score_text: and floats that score up
  bool getEvent{true};             // get_event: and raises ItemGet
  bool awardOnPlayerDown{false};   // on_player_down = award: picked up on the spot when the player is hit
  double bonusBase{0};             // bonus_score = (base, per graze): its score when a cleared shot leaves it
  double bonusPerGraze{0};
};

//*******************************************************************
// StgItemData
//*******************************************************************
class StgItemData {
  friend StgItemDataList;

private:
  StgItemDataList *listItemData_;

  // int typeItem_;
  BlendMode typeRender_;

  int alpha_;

  Box<StgItemData> dataOut_;

  Vec<StgItemDataFrame> listFrame_;
  size_t totalFrame_;

  StgItemKind kind_;

public:
  StgItemData(StgItemDataList *listItemData);

  const StgItemKind &GetKind() const { return kind_; }

  // int GetItemType() { return typeItem_; }
  BlendMode GetRenderType() const { return typeRender_; }

  int GetAlpha() const { return alpha_; }

  StgItemData *GetOutData() { return dataOut_.get(); }

  StgItemDataFrame *GetFrame(size_t frame);

  size_t GetFrameCount() const { return listFrame_.size(); }
};

//*******************************************************************
// StgItemObject
//*******************************************************************
class StgItemObject : public DxScriptShaderObject, public StgMoveObject, public StgIntersectionObject {
  friend StgItemManager;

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

public:
  StgItemObject(StgStageController *stageController);

  void Clone(DxScriptObjectBase *src) override;

  bool HasNormalRendering() override { return false; }

  void Work() override;

  void SetRenderState() override {}

  void Render() override {};

  virtual void Render(BlendMode targetBlend) {};
  virtual void RenderOnItemManager();

  void SetX(float x) override {
    position[0] = x;
    DxScriptRenderObject::SetX(x);
  }

  void SetY(float y) override {
    position[1] = y;
    DxScriptRenderObject::SetY(y);
  }

  void SetColor(int r, int g, int b) override;
  void SetAlpha(int alpha) override;

  void SetToPosition(const Math::DVec2 &pos);

  int GetFrameWork() const { return frameWork_; }

  StgMovePattern_Item::ItemMoveType GetMoveType();
  void SetMoveType(StgMovePattern_Item::ItemMoveType type);

  void NotifyItemCollectEvent(CollectType type, uint64_t eventParam);
  void NotifyItemCancelEvent(CancelType type);
};

class StgItemObject_1UP : public StgItemObject {
public:
  StgItemObject_1UP(StgStageController *stageController);

  void Intersect(StgIntersectionTarget *ownTarget, StgIntersectionTarget *otherTarget) override;
};

class StgItemObject_Bomb : public StgItemObject {
public:
  StgItemObject_Bomb(StgStageController *stageController);

  void Intersect(StgIntersectionTarget *ownTarget, StgIntersectionTarget *otherTarget) override;
};

class StgItemObject_Power : public StgItemObject {
public:
  StgItemObject_Power(StgStageController *stageController);

  void Intersect(StgIntersectionTarget *ownTarget, StgIntersectionTarget *otherTarget) override;
};

class StgItemObject_Point : public StgItemObject {
public:
  StgItemObject_Point(StgStageController *stageController);

  void Intersect(StgIntersectionTarget *ownTarget, StgIntersectionTarget *otherTarget) override;
};

class StgItemObject_Bonus : public StgItemObject {
public:
  StgItemObject_Bonus(StgStageController *stageController);

  void Work() override;
  void Intersect(StgIntersectionTarget *ownTarget, StgIntersectionTarget *otherTarget) override;
};

class StgItemObject_ScoreText : public StgItemObject {
  int frameDelete_;

public:
  StgItemObject_ScoreText(StgStageController *stageController);

  void Work() override;
  void Intersect(StgIntersectionTarget *ownTarget, StgIntersectionTarget *otherTarget) override;
};

class StgItemObject_User : public StgItemObject {
  int idImage_;

  // Was a stray Weak<Texture> at file scope (outside any class) - SetRenderTarget below was
  // silently writing through a single global instead of a per-object member. Fixed as a genuine
  // pre-existing bug found while porting Render() onto the new renderer.
  Weak<Texture> renderTarget_;

protected:
  inline StgItemData *_GetItemData();

public:
  StgItemObject_User(StgStageController *stageController);

  void Clone(DxScriptObjectBase *src) override;

  void Work() override;

  void Render(BlendMode targetBlend) override;

  void RenderOnItemManager() override {};

  void SetRenderTarget(Rc<Texture> texture) override { renderTarget_ = texture; }

  void Intersect(StgIntersectionTarget *ownTarget, StgIntersectionTarget *otherTarget) override;

  void SetImageID(int id);

  // What the item's sheet says of its kind
  const StgItemKind &GetKind();

  int GetImageID() const { return idImage_; }
};
