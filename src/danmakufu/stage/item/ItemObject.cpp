#include "danmakufu/stage/item/ItemObject.hpp"

#include "danmakufu/core/Exception.hpp"
#include "danmakufu/core/Math.hpp"
#include "danmakufu/core/Types.hpp"
#include "danmakufu/Engine.hpp"
#include "danmakufu/geometry/Intersect.hpp"
#include "danmakufu/graphics/ArgbColor.hpp"
#include "danmakufu/graphics/FrameRenderer.hpp"
#include "danmakufu/graphics/RenderLayer.hpp"
#include "danmakufu/graphics/RenderObject.hpp"
#include "danmakufu/graphics/Types.hpp"
#include "danmakufu/script/ColorMath.hpp"
#include "danmakufu/script/ScriptObject.hpp"
#include "danmakufu/stage/Events.hpp"
#include "danmakufu/stage/Intersection.hpp"
#include "danmakufu/stage/item/ItemData.hpp"
#include "danmakufu/stage/item/ItemManager.hpp"
#include "danmakufu/stage/ItemKind.hpp"
#include "danmakufu/stage/Movement.hpp"
#include "danmakufu/stage/Player.hpp"
#include "danmakufu/stage/shot/ShotData.hpp"
#include "danmakufu/stage/StageController.hpp"

using namespace danmakufu;
using namespace danmakufu::stage;

//*******************************************************************
// ItemObject
//*******************************************************************
ItemObject::ItemObject(StageController *stageController)
    : MoveObject(stageController), frameWork_(0), idImage_(-1), itemType(ItemType::User), score(0), useDefaultScoreText(true),
      isMovingToPlayer(false), moveToPlayerFlags(MoveToPlayerFlag_All), canAutoDelete(true), isIntersectEnable(true),
      itemIntersectRadius(16 * 16), isDefaultCollectionMove(true), isRoundingPosition(false) {
  typeObject_ = TypeObject::Item;

  pattern_.reset(new ItemPattern(this));
  SetMoveType(ItemPattern::ItemMoveType::Down);
  color_ = argb(255, 255, 255, 255);

  // Like a shot: no blend type of its own, so an item draws with the `render=` of its ItemData until a script sets one.
  SetBlendType(BlendMode::NONE);

  SetRenderLayer(RenderLayer::World);
  SetRenderSubLayer(stageController_->GetStageInformation()->GetItemObjectSubLayer());
}

void ItemObject::Clone(script::ObjectBase *_src) {
  script::ShaderObject::Clone(_src);

  auto src = (ItemObject *)_src;
  MoveObject::Copy((MoveObject *)src);
  IntersectionObject::Copy((IntersectionObject *)src);

  itemType = src->itemType;
  frameWork_ = src->frameWork_;
  score = src->score;

  isMovingToPlayer = src->isMovingToPlayer;
  moveToPlayerFlags = src->moveToPlayerFlags;

  useDefaultScoreText = src->useDefaultScoreText;
  canAutoDelete = src->canAutoDelete;
  isIntersectEnable = src->isIntersectEnable;
  itemIntersectRadius = src->itemIntersectRadius;
  isDefaultCollectionMove = src->isDefaultCollectionMove;
  isRoundingPosition = src->isRoundingPosition;

  idImage_ = src->idImage_;
  renderTarget_ = src->renderTarget_;
}

void ItemObject::Work() {
  if (enableMovement) {
    // If the item is supposed to be moving towards the player but there's no attached item move pattern,
    //    initialize a new one

    bool noMovePattern = GetPattern() == nullptr || GetPattern()->GetType() != MovePatternType::Item;

    if (noMovePattern && isDefaultCollectionMove && isMovingToPlayer) {
      auto pattern = new ItemPattern(this);
      pattern->itemMoveType = ItemPattern::ItemMoveType::ToPlayer;

      pattern_.reset(pattern);
    }
  }

  MoveObject::_Move();
  SetX(static_cast<float>(position[0]));
  SetY(static_cast<float>(position[1]));

  _DeleteInAutoClip();

  // Twice, as custom items always did: the frames of their AnimationData go by at double speed
  frameWork_ += 2;

  if (!IsDeleted() && GetKind().awardOnPlayerDown) {
    const Rc<PlayerObject> objPlayer = stageController_->GetPlayerObject();
    if (objPlayer && objPlayer->GetState() != PlayerObject::STATE_NORMAL) Intersect(nullptr, nullptr);
  }
}

void ItemObject::SetImageID(int id) {
  if (!isBuiltInItem(static_cast<int>(itemType))) idImage_ = id;
}

ItemData *ItemObject::_GetItemData() {
  ItemManager *itemManager = stageController_->GetItemManager();

  if (auto dataList = itemManager->GetItemDataList()) {
    return dataList->GetData(idImage_);
  }
  return nullptr;
}

const ItemKind &ItemObject::GetKind() {
  static const ItemKind plain;
  const ItemData *data = _GetItemData();
  return data ? data->GetKind() : plain;
}

namespace {
u8color4 multiply(const u8color4 a, const u8color4 b) {
  const auto channel = [](const int x, const int y) { return static_cast<u8>((x * y + 127) / 255); };
  return {channel(a.r(), b.r()), channel(a.g(), b.g()), channel(a.b(), b.b()), channel(a.a(), b.a())};
}
} // namespace

void ItemObject::Render(BlendMode targetBlend) {
  ItemManager *itemManager = stageController_->GetItemManager();

  if (renderBlend_ != targetBlend) return;
  ItemData *itemData = renderData_;

  vec2 rPos(position_), rScale, rAngle;
  ArgbColor rColor;

  ItemDataFrame *itemFrame = itemData->GetFrame(frameWork_);
  if (itemFrame == nullptr) return;
  ItemData *outData = itemData->GetOutData();
  const ItemKind &kind = itemData->GetKind();

  irect *rcSrc = itemFrame->GetSourceRect();

  const bool bOutY = kind.outFrom ? position_.y <= *kind.outFrom : position_.y + rcSrc->height() / 2 <= 0;

  if (!bOutY) {
    rScale = vec2(scale_) * kind.scale;
    rAngle = vec2(cosf(angle_.z), sinf(angle_.z));
  } else {
    rPos.y = kind.outY ? *kind.outY : static_cast<float>((rcSrc->bottom() - rcSrc->top()) / 2);
    rScale = vec2(kind.scale);
    rAngle = vec2(1, 0);
  }

  if (isRoundingPosition) {
    rPos.x = roundf(rPos.x);
    rPos.y = roundf(rPos.y);
  }

  rColor = color_;
  {
    float alphaRate = itemData->GetAlpha() / 255.0f;
    byte alpha = script::ColorMath::ClampColorByte(((rColor >> 24) & 0xff) * alphaRate);
    rColor = (rColor & 0x00ffffff) | (alpha << 24);
  }

  ItemDataFrame *targetFrame = bOutY ? (outData ? outData->GetFrame(0) : nullptr) : itemFrame;
  if (targetFrame == nullptr) return;

  ShotVertexBufferContainer *pVB = targetFrame->GetVertexBufferContainer();
  if (pVB == nullptr) return;

  // Drawn like the shots, many to a draw call
  Transform transform;
  transform.position = vec3(rPos.x, rPos.y, position_.z);
  transform.angle = vec3(0.f, 0.f, atan2f(rAngle.y, rAngle.x));
  transform.scale = vec3(rScale.x, rScale.y, 1.f);

  itemManager->GetQuadBatches().draw(engine().frameRenderer().layers(), {
    .texture = pVB->GetTexture(),
    .shader = shader_,
    .blend = targetBlend,
    .minFilter = itemManager->GetTextureFilterMin(),
    .magFilter = itemManager->GetTextureFilterMag(),
    .layer = layer_,
    .subLayer = subLayer_,
    .sourceRect = targetFrame->rcSrc_,
    .destinationRect = targetFrame->rcDst_,
    .model = transform.toMatrix(),
    .color = bOutY ? multiply(script::ColorMath::ARGBToColor(rColor), script::ColorMath::ARGBToColor(kind.outColor)) : script::ColorMath::ARGBToColor(rColor),
  });
}

void ItemObject::Intersect(IntersectionTarget *ownTarget, IntersectionTarget *otherTarget) {
  const ItemKind &kind = GetKind();
  if (kind.scoreText && useDefaultScoreText) _CreateScoreItem();
  if (kind.addScore) stageController_->GetStageInformation()->AddScore(score);

  if (kind.getEvent) _NotifyItemGet();

  auto objectManager = stageController_->GetMainObjectManager();
  objectManager->DeleteObject(this);
}

void ItemObject::_DeleteInAutoClip() {
  if (!canAutoDelete) return;

  irect *const rcStgFrame = stageController_->GetStageInformation()->GetStgFrameRect();
  irect *const rcClipBase = stageController_->GetItemManager()->GetItemDeleteClip();

  // No lower bound (items are allowed to travel above the top of the screen and come back) -
  // built directly rather than via irect::fromLTRB, since a LONG_MIN top would overflow when
  // fromLTRB computes size = bottom - top.
  int left = rcClipBase->left();
  int right = rcStgFrame->width() + rcClipBase->right();
  int bottom = rcStgFrame->height() + rcClipBase->bottom();

  bool bInside = position[0] >= left && position[0] <= right && position[1] <= bottom;
  if (!bInside) {
    stageController_->GetMainObjectManager()->DeleteObject(this);
  }
}

void ItemObject::_CreateScoreItem() {
  auto objectManager = stageController_->GetMainObjectManager();
  ItemManager *itemManager = stageController_->GetItemManager();

  if (itemManager->GetItemCount() < ItemManager::ITEM_MAX) {
    Rc<ScoreTextItem> obj(new ScoreTextItem(stageController_));

    obj->SetX(static_cast<float>(position[0]));
    obj->SetY(static_cast<float>(position[1]));
    obj->score = score;

    objectManager->AddObject(obj);
    itemManager->AddItem(obj);
  }
}

void ItemObject::_NotifyItemGet() {
  stageController_->GetEvents().push(Event{
    .type = EventType::ItemGet,
    .objectId = idObject_,
    .a = static_cast<int>(itemType),
    .x = static_cast<float>(position[0]),
    .y = static_cast<float>(position[1]),
  });
}

void ItemObject::SetAlpha(int alpha) {
  color_ = (color_ & 0x00ffffff) | (static_cast<ArgbColor>(script::ColorMath::ClampColorByte(static_cast<float>(alpha))) << 24);
}

void ItemObject::SetColor(int r, int g, int b) {
  color_ = (color_ & 0xff000000) | (static_cast<ArgbColor>(script::ColorMath::ClampColorByte(static_cast<float>(r))) << 16) |
           (static_cast<ArgbColor>(script::ColorMath::ClampColorByte(static_cast<float>(g))) << 8) | static_cast<ArgbColor>(script::ColorMath::ClampColorByte(static_cast<float>(b)));
}

void ItemObject::SetToPosition(const Math::DVec2 &pos) {
  if (auto pattern = dynamic_cast<ItemPattern *>(pattern_.get())) pattern->SetToPosition(pos);
}

ItemPattern::ItemMoveType ItemObject::GetMoveType() {
  if (auto pattern = dynamic_cast<ItemPattern *>(pattern_.get())) return pattern->itemMoveType;
  return ItemPattern::ItemMoveType::None;
}

void ItemObject::SetMoveType(ItemPattern::ItemMoveType type) {
  if (auto pattern = dynamic_cast<ItemPattern *>(pattern_.get())) {
    pattern->itemMoveType = type;
    return;
  }

  // The item moves by some other pattern now (a script gave it one): the defined pattern replaces it, as ObjItem_SetDefinedMovePatternA1
  // does in ph3 - otherwise an item whose script set its own fall could never be sent to the player
  auto pattern = new ItemPattern(this);
  pattern->itemMoveType = type;
  pattern_.reset(pattern);
}

void ItemObject::NotifyItemCollectEvent(CollectType type, uint64_t eventParam) {
  stageController_->GetEvents().push(Event{
    .type = EventType::ItemCollect,
    .objectId = idObject_,
    .a = static_cast<int>(itemType),
    .b = static_cast<int>(type),
    .x = static_cast<float>(position[0]),
    .y = static_cast<float>(position[1]),
    .value = static_cast<float>(eventParam),
  });
}

void ItemObject::NotifyItemCancelEvent(CancelType type) {
  stageController_->GetEvents().push(Event{
    .type = EventType::ItemCancel,
    .objectId = idObject_,
    .a = static_cast<int>(itemType),
    .b = static_cast<int>(type),
    .x = static_cast<float>(position[0]),
    .y = static_cast<float>(position[1]),
  });
}

// ScoreTextItem
ScoreTextItem::ScoreTextItem(StageController *stageController) : ItemObject(stageController) {
  itemType = ItemType::ScoreText;
  idImage_ = static_cast<int>(ItemType::ScoreText);

  SetMoveType(ItemPattern::ItemMoveType::ScoreText);

  // Disable the score text from being autocollected, since it's technically an item object
  moveToPlayerFlags = MoveToPlayerFlag_None;

  frameDelete_ = 0;
}

void ScoreTextItem::Clone(script::ObjectBase *src) { throw Exception("Object cannot be cloned: a score number"); }

void ScoreTextItem::Work() {
  ItemObject::Work();
  int alpha = 255 - frameDelete_ * 8;
  color_ = argb(alpha, alpha, alpha, alpha);

  if (frameDelete_ > 30) {
    stageController_->GetMainObjectManager()->DeleteObject(this);
    return;
  }
  ++frameDelete_;
}

void ScoreTextItem::RenderDigits() {
  SpriteList2D *renderer = stageController_->GetItemManager()->GetDigitRenderer();

  auto spos = position;
  if (isRoundingPosition) {
    spos = {
        round(spos[0]),
        round(spos[1]),
    };
  }

  renderer->spriteColor(script::ColorMath::ARGBToColor(color_));

  auto score2 = score;

  Vec<int> listNum;
  while (true) {
    listNum.push_back(score2 % 10);

    score2 /= 10;
    if (score2 == 0) break;
  }

  for (int iNum = static_cast<int>(listNum.size()) - 1; iNum >= 0; iNum--) {
    constexpr int fontSize = 14;

    irect rcSrc = irect::fromLTRB(listNum[iNum] * 36, 0, (listNum[iNum] + 1) * 36 - 1, 31);
    rect rcDest = rect::fromLTRB(static_cast<float>(spos[0] + (listNum.size() - 1 - iNum) * fontSize / 2),
                                 static_cast<float>(spos[1]),
                                 static_cast<float>(spos[0] + (listNum.size() - iNum) * fontSize / 2),
                                 static_cast<float>(spos[1] + fontSize));

    renderer->sourceRect(rect{rcSrc});
    renderer->destinationRect(rcDest);
    renderer->addSprite(vec3(0.f), 0.f, vec3(1.f));
  }
}

void ScoreTextItem::Intersect(IntersectionTarget *ownTarget, IntersectionTarget *otherTarget) {}

//*******************************************************************
// ItemPattern
//*******************************************************************
ItemPattern::ItemPattern(MoveObject *target)
    : MovePattern(target), itemMoveType(ItemMoveType::None), frame_(0), speed_(0),
      angDirection_(Math::DegreeToRadian(270)), posTo_({}) {}

void ItemPattern::Move() {
  ItemObject *itemObject = (ItemObject *)target_;
  StageController *stageController = itemObject->GetStageController();

  double speedMultiplier = stageController->GetItemManager()->defaultItemSpeedMultiplier;

  double px = target_->position[0];
  double py = target_->position[1];

  if (itemMoveType == ItemMoveType::ToPlayer || (itemObject->isDefaultCollectionMove && itemObject->isMovingToPlayer)) {
    // An item that was already falling (or flying to a position) must not carry that speed into the flight to the player
    speed_ = (frame_ == 0 || !toPlayerStarted_) ? 6 : speed_ + 0.075;
    toPlayerStarted_ = true;

    if (auto objPlayer = stageController->GetPlayerObject()) {
      double angle = atan2(objPlayer->GetY() - py, objPlayer->GetX() - px);

      angDirection_ = angle;
      c_ = cos(angDirection_);
      s_ = sin(angDirection_);
    }
  } else if (itemMoveType == ItemMoveType::ToPosition) {
    double dx = posTo_[0] - px;
    double dy = posTo_[1] - py;
    speed_ = hypot(dx, dy) / 16.0;

    double angle = atan2(dy, dx);
    angDirection_ = angle;

    if (frame_ == 0) {
      c_ = cos(angDirection_);
      s_ = sin(angDirection_);
    } else if (frame_ == 60) {
      // Then transition to float down
      itemMoveType = ItemMoveType::Down;

      speed_ = 0;

      angDirection_ = Math::DegreeToRadian(90);
      c_ = 0;
      s_ = 1;
    }
  } else if (itemMoveType == ItemMoveType::Down) {
    speed_ = std::min(speed_ + 3 / 60.0, 2.5);

    angDirection_ = Math::DegreeToRadian(90);
    c_ = 0;
    s_ = 1;
  } else if (itemMoveType == ItemMoveType::ScoreText) {
    speed_ = 1;

    angDirection_ = Math::DegreeToRadian(270);
    c_ = 0;
    s_ = -1;
  }

  if (itemMoveType != ItemMoveType::None) {
    target_->position = {
        px + speed_ * speedMultiplier * c_,
        py + speed_ * speedMultiplier * s_,
    };
  }

  ++frame_;
}
