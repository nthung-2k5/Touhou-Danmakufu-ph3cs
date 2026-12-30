#include "danmakufu/stage/shot/NormalShot.hpp"

#include "danmakufu/core/Types.hpp"
#include "danmakufu/geometry/Shapes.hpp"
#include "danmakufu/graphics/ArgbColor.hpp"
#include "danmakufu/graphics/Types.hpp"
#include "danmakufu/script/ColorMath.hpp"
#include "danmakufu/script/ScriptObject.hpp"
#include "danmakufu/stage/Intersection.hpp"
#include "danmakufu/stage/item/ItemManager.hpp"
#include "danmakufu/stage/shot/ShotData.hpp"
#include "danmakufu/stage/shot/ShotManager.hpp"
#include "danmakufu/stage/shot/ShotObject.hpp"
#include "danmakufu/stage/shot/ShotTargets.hpp"
#include "danmakufu/stage/StageController.hpp"
#include "danmakufu/utility/RandProvider.hpp"

using namespace danmakufu;
using namespace danmakufu::stage;

//****************************************************************************
// NormalShotObject
//****************************************************************************
NormalShotObject::NormalShotObject(StageController *stageController) : ShotObject(stageController) {
  typeObject_ = TypeObject::Shot;
  angularVelocity_ = 0;
  bFixedAngle_ = false;

  move_ = vec2(1, 0);
  lastAngle_ = 0;
}

NormalShotObject::~NormalShotObject() {}

void NormalShotObject::Clone(script::ObjectBase *_src) {
  ShotObject::Clone(_src);

  auto src = (NormalShotObject *)_src;

  angularVelocity_ = src->angularVelocity_;
  bFixedAngle_ = src->bFixedAngle_;
}

void NormalShotObject::Work() {
  if (enableMovement) {
    _ProcessTransformAct();
    _Move();

    if (delay_.time > 0) {
      --(delay_.time);
      delay_.angle.x += delay_.angle.y;
    }

    {
      angle_.z = static_cast<float>(angle_.z + angularVelocity_);

      bool bDelay = delay_.time > 0 && delay_.angle.y != 0;

      double angleZ = bDelay ? delay_.angle.x : angle_.z;
      if (ShotData *shotData = _GetShotData()) {
        if (!bFixedAngle_ && !bDelay) angleZ += GetDirectionAngle() + Math::DegreeToRadian(90);
      }

      if (angleZ != lastAngle_) {
        double ang = (roundingAngle_ > 0) ? round(angleZ / roundingAngle_) * roundingAngle_ : angleZ;
        move_ = vec2(cosf(static_cast<float>(ang)), sinf(static_cast<float>(ang)));
        lastAngle_ = angleZ;
      }
    }
  }

  _CommonWorkTask();
}

void NormalShotObject::_AddIntersectionRelativeTarget() {
  IntersectionManager *intersectionManager = stageController_->GetIntersectionManager();

  if ((IsDeleted() || delay_.time > 0 || frameFadeDelete_ >= 0) || (bUserIntersectionMode_ || !bIntersectionEnable_) ||
      pOwnReference_.expired())
    return;

  ShotData *shotData = _GetShotData();
  if (shotData == nullptr) return;

  ClearIntersected();
  bool res = GetIntersectionTargetList_NoVector(shotData);
  if (res) {
    for (auto &iTarget : listIntersectionTarget_) {
      if (iTarget.first && iTarget.second != nullptr) intersectionManager->AddShotTarget(iTarget.second.get());
    }
  }
}

IntersectionObject::IntersectionListType NormalShotObject::GetIntersectionTargetList() {
  if ((IsDeleted() || delay_.time > 0 || frameFadeDelete_ >= 0) || (bUserIntersectionMode_ || !bIntersectionEnable_) ||
      pOwnReference_.expired())
    return IntersectionListType();

  ShotData *shotData = _GetShotData();
  if (shotData == nullptr) return IntersectionListType();

  bool res = GetIntersectionTargetList_NoVector(shotData);
  if (res) return listIntersectionTarget_;

  return IntersectionListType();
}

bool NormalShotObject::GetIntersectionTargetList_NoVector(ShotData *shotData) {
  float intersectionScale = (hitboxScale_.x + hitboxScale_.y) / 2.0f;
  if (std::abs(intersectionScale) < 0.01f) return false;

  // the script's own shapes (ObjShot_SetIntersectionCircleA1/A2 and the rectangles and capsules) are plain offsets in the
  // stage; only the graphic's turn with the shot
  const bool own = HasOwnShapes();
  const Vec<geometry::Circle> &listCircle = own ? overrideCircles_ : shotData->GetIntersectionCircleList();
  const Vec<geometry::RoundedBox> &listBox = own ? overrideBoxes_ : shotData->GetIntersectionBoxList();

  const size_t count = listCircle.size() + listBox.size();
  if (listIntersectionTarget_.size() < count) listIntersectionTarget_.resize(count, CreateEmptyIntersection());
  for (auto &i : listIntersectionTarget_)
    i.first = false;

  // This runs for every shot every frame, and nearly all have circles only: boxes are kept out of its way
  for (size_t i = 0; i < listCircle.size(); ++i) {
    IntersectionPairType *pPair = &listIntersectionTarget_[i];
    auto *pTarget = targetInSlot<CircleTarget>(*pPair, IntersectionTarget::SHAPE_CIRCLE);

    const geometry::Circle *pSrcCircle = &listCircle[i];
    geometry::Circle *pDstCircle = &pTarget->GetCircle();
    if (pSrcCircle->GetR() <= 0) continue;
    pPair->first = true;

    if (pSrcCircle->GetX() != 0 || pSrcCircle->GetY() != 0) {
      vec2 offset = _TurnedOffset(pSrcCircle->GetX(), pSrcCircle->GetY());
      if (own) offset = vec2{pSrcCircle->GetX(), pSrcCircle->GetY()};
      pDstCircle->SetX(static_cast<float>(position[0] + offset.x * intersectionScale));
      pDstCircle->SetY(static_cast<float>(position[1] + offset.y * intersectionScale));
    } else {
      pDstCircle->SetX(static_cast<float>(position[0]));
      pDstCircle->SetY(static_cast<float>(position[1]));
    }
    pDstCircle->SetR(pSrcCircle->GetR() * intersectionScale);

    pTarget->SetTargetType(typeOwner_ == OWNER_PLAYER ? IntersectionTarget::TYPE_PLAYER_SHOT
                                                      : IntersectionTarget::TYPE_ENEMY_SHOT);
    pTarget->SetOwner(this, pOwnReference_);
    pTarget->SetIntersectionSpace();
  }

  if (!listBox.empty()) _SetBoxTargets(listBox, own, listCircle.size(), intersectionScale);

  return true;
}

void NormalShotObject::_SetBoxTargets(const Vec<geometry::RoundedBox> &boxes, const bool own, const size_t first,
                                         const float scale) {
  for (size_t i = 0; i < boxes.size(); ++i) {
    const geometry::RoundedBox &source = boxes[i];
    if (!source.HasArea()) continue;

    IntersectionPairType &slot = listIntersectionTarget_[first + i];
    auto *pTarget = targetInSlot<BoxTarget>(slot, IntersectionTarget::SHAPE_BOX);

    const vec2 offset = own ? source.GetCenter() : _TurnedOffset(source.GetCenter().x, source.GetCenter().y);
    const vec2 axis = own ? source.GetAxis() : _TurnedOffset(source.GetAxis().x, source.GetAxis().y);
    const float size = std::abs(scale);
    pTarget->GetBox() = geometry::RoundedBox(
      vec2{static_cast<float>(position[0]), static_cast<float>(position[1])} + offset * scale, axis,
      source.GetHalf() * size, source.GetRadius() * size);

    slot.first = true;
    pTarget->SetTargetType(typeOwner_ == OWNER_PLAYER ? IntersectionTarget::TYPE_PLAYER_SHOT
                                                      : IntersectionTarget::TYPE_ENEMY_SHOT);
    pTarget->SetOwner(this, pOwnReference_);
    pTarget->SetIntersectionSpace();
  }
}

void NormalShotObject::Render(BlendMode targetBlend) {
  ShotData *shotData = _GetShotData();
  if (shotData == nullptr) return;

  float sposx = position_.x;
  float sposy = position_.y;
  if (bRoundingPosition_) {
    sposx = roundf(sposx);
    sposy = roundf(sposy);
  }

  float scaleX = 1.0f;
  float scaleY = 1.0f;
  ArgbColor color;

  // This runs for every shot once per blend mode, and only one of those draws it: what only drawing needs is worked out here
  auto _Render = [&](ShotData *pData, ShotDataFrame *pFrame) {
    if (pData == nullptr || pFrame == nullptr) return;
    _DefaultShotRender(pData, pFrame, sposx, sposy, atan2f(move_.y, move_.x), scaleX, scaleY, color, targetBlend);
  };

  if (delay_.time > 0) {
    BlendMode objBlendType = GetDelayBlendType();
    objBlendType = objBlendType == BlendMode::NONE ? shotData->GetDelayRenderType() : objBlendType;
    if (objBlendType != targetBlend) return;

    ShotData *delayData = _GetShotData(delay_.id >= 0 ? delay_.id : shotData->GetDefaultDelayID());
    if (delayData) {
      ShotDataFrame *delayFrame = delayData ? delayData->GetFrame(frameWork_) : nullptr;

      scaleX = scaleY = delay_.GetScale();
      if (delay_.scaleMix) {
        scaleX *= scale_.x;
        scaleY *= scale_.y;
      }

      color = (delay_.colorRep != 0) ? delay_.colorRep : shotData->GetDelayColor();
      if (delay_.colorMix) color = script::ColorMath::MultiplyColor(color, color_);
      {
        byte alpha = script::ColorMath::ClampColorByte(((color >> 24) & 0xff) * delay_.GetAlpha());
        color = (color & 0x00ffffff) | (alpha << 24);
      }

      _Render(delayData, delayFrame);
    }
  } else {
    BlendMode objBlendType = GetBlendType();
    objBlendType = objBlendType == BlendMode::NONE ? shotData->GetRenderType() : objBlendType;
    if (objBlendType != targetBlend) return;

    scaleX = scale_.x;
    scaleY = scale_.y;
    color = color_;

    {
      float alphaRate = shotData->GetAlpha() / 255.0f;
      if (frameFadeDelete_ >= 0) alphaRate *= std::clamp<float>((float)frameFadeDelete_ / FRAME_FADEDELETE, 0, 1);
      byte alpha = script::ColorMath::ClampColorByte(((color >> 24) & 0xff) * alphaRate);
      color = (color & 0x00ffffff) | (alpha << 24);
    }

    ShotDataFrame *shotFrame = shotData->GetFrame(frameWork_);
    _Render(shotData, shotFrame);
  }
}

// The one pass Render(BlendMode) draws in, chosen as it chooses it
u8 NormalShotObject::GetRenderBlendMask() {
  ShotData *shotData = _GetShotData();
  if (shotData == nullptr) return 0;

  BlendMode objBlendType;
  if (delay_.time > 0) {
    objBlendType = GetDelayBlendType();
    objBlendType = objBlendType == BlendMode::NONE ? shotData->GetDelayRenderType() : objBlendType;
  } else {
    objBlendType = GetBlendType();
    objBlendType = objBlendType == BlendMode::NONE ? shotData->GetRenderType() : objBlendType;
  }
  return ShotManager::BlendPassBit(objBlendType);
}

void NormalShotObject::_SendDeleteEvent(TypeDelete type) {
  if (typeOwner_ != OWNER_ENEMY) return;
  if (!stageController_->GetShotManager()->IsDeleteEventEnable(type)) return;

  _NotifyShotDeleted(type, position[0], position[1]);
}

void NormalShotObject::SetShotDataID(int id) {
  bool bPreserveSpin = id < 0; // If id is negative, preserve angle and spin

  ShotData *oldData = _GetShotData();
  ShotObject::SetShotDataID(std::abs(id));

  ShotData *shotData = _GetShotData();
  if (shotData != nullptr && oldData != shotData) {
    double newSpin = 0;

    double avMin = shotData->GetAngularVelocityMin();
    double avMax = shotData->GetAngularVelocityMax();
    if (avMin != avMax) {
      Rc<StageInfo> stageInfo = stageController_->GetStageInformation();
      Rc<RandProvider> rand = stageInfo->GetRandProvider();
      newSpin = rand->getReal(avMin, avMax);
    } else
      newSpin = avMin;

    if (!bPreserveSpin) {
      angularVelocity_ = newSpin;
      angle_.z = 0;
    }
    bFixedAngle_ = shotData->IsFixedAngle();
  }
}
