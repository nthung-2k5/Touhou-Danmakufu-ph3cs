#pragma once

#include "danmakufu/core/Math.hpp"
#include "danmakufu/core/Types.hpp"
#include "danmakufu/geometry/Intersect.hpp"
#include "danmakufu/graphics/Texture.hpp"
#include "danmakufu/script/ScriptObject.hpp"
#include "danmakufu/stage/Intersection.hpp"
#include "danmakufu/stage/item/ItemData.hpp"
#include "danmakufu/stage/item/ItemManager.hpp"
#include "danmakufu/stage/ItemKind.hpp"
#include "danmakufu/stage/Movement.hpp"

namespace danmakufu::stage {
class ItemObject;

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
