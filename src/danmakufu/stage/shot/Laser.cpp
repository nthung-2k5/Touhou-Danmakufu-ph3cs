#include "danmakufu/stage/shot/Laser.hpp"

#include "danmakufu/core/Math.hpp"
#include "danmakufu/core/Types.hpp"
#include "danmakufu/geometry/Shapes.hpp"
#include "danmakufu/graphics/ArgbColor.hpp"
#include "danmakufu/graphics/Types.hpp"
#include "danmakufu/script/ColorMath.hpp"
#include "danmakufu/script/ScriptObject.hpp"
#include "danmakufu/stage/Intersection.hpp"
#include "danmakufu/stage/item/ItemManager.hpp"
#include "danmakufu/stage/Movement.hpp"
#include "danmakufu/stage/shot/ShotData.hpp"
#include "danmakufu/stage/shot/ShotObject.hpp"
#include "danmakufu/stage/shot/ShotTargets.hpp"
#include "danmakufu/stage/StageController.hpp"

using namespace danmakufu;
using namespace danmakufu::stage;

//****************************************************************************
// LaserObject(レーザー基本部)
//****************************************************************************
LaserObject::LaserObject(StageController *stageController) : ShotObject(stageController) {
  life_ = 9999999;
  bSpellResist_ = true;

  length_ = 0;
  widthRender_ = 0;
  widthIntersection_ = -1;
  invalidLengthStart_ = 0.1f;
  invalidLengthEnd_ = 0.1f;
  frameGrazeInvalidStart_ = 20;
  itemDistance_ = 24;

  delay_ = DelayParameter(0.5, 3.5, 15.0f);

  move_ = vec2(1, 0);
  lastAngle_ = 0;
}

void LaserObject::Clone(script::ObjectBase *_src) {
  ShotObject::Clone(_src);

  auto src = (LaserObject *)_src;

  length_ = src->length_;
  widthRender_ = src->widthRender_;
  widthIntersection_ = src->widthIntersection_;

  invalidLengthStart_ = src->invalidLengthStart_;
  invalidLengthEnd_ = src->invalidLengthEnd_;
  itemDistance_ = src->itemDistance_;
}

// (A laser whose render width is under four has an intersection width of 0 - width / 4 in whole numbers - and, as in the original
// engine, still hurts: it is a line. Only a laser with no width set at all, -1, has no hit.)
void LaserObject::_AddIntersectionRelativeTarget() {
  IntersectionManager *intersectionManager = stageController_->GetIntersectionManager();

  if ((IsDeleted() || (delay_.time > 0 && !bEnableMotionDelay_) || frameFadeDelete_ >= 0) ||
      (bUserIntersectionMode_ || !bIntersectionEnable_) || pOwnReference_.expired() || widthIntersection_ < 0)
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

void LaserObject::_SetOwnShapeTargets() {
  const size_t count = overrideCircles_.size() + overrideBoxes_.size();
  if (listIntersectionTarget_.size() < count) listIntersectionTarget_.resize(count, CreateEmptyIntersection());
  for (auto &i : listIntersectionTarget_)
    i.first = false;

  const auto finish = [&](IntersectionPairType &slot, IntersectionTarget *target) {
    slot.first = true;
    target->SetTargetType(typeOwner_ == OWNER_PLAYER ? IntersectionTarget::TYPE_PLAYER_SHOT
                                                     : IntersectionTarget::TYPE_ENEMY_SHOT);
    target->SetOwner(this, pOwnReference_);
    target->SetIntersectionSpace();
  };

  for (size_t i = 0; i < overrideCircles_.size(); ++i) {
    const geometry::Circle &src = overrideCircles_[i];
    if (src.GetR() <= 0) continue;
    IntersectionPairType &slot = listIntersectionTarget_[i];
    auto *pTarget = targetInSlot<CircleTarget>(slot, IntersectionTarget::SHAPE_CIRCLE);
    pTarget->GetCircle().SetX(static_cast<float>(position[0] + src.GetX()));
    pTarget->GetCircle().SetY(static_cast<float>(position[1] + src.GetY()));
    pTarget->GetCircle().SetR(src.GetR());
    finish(slot, pTarget);
  }
  for (size_t i = 0; i < overrideBoxes_.size(); ++i) {
    const geometry::RoundedBox &src = overrideBoxes_[i];
    if (!src.HasArea()) continue;
    IntersectionPairType &slot = listIntersectionTarget_[overrideCircles_.size() + i];
    auto *pTarget = targetInSlot<BoxTarget>(slot, IntersectionTarget::SHAPE_BOX);
    pTarget->GetBox() = src;
    pTarget->GetBox().SetCenter(vec2{static_cast<float>(position[0]), static_cast<float>(position[1])} + src.GetCenter());
    finish(slot, pTarget);
  }
}

IntersectionObject::IntersectionListType LaserObject::GetIntersectionTargetList() {
  if ((IsDeleted() || (delay_.time > 0 && !bEnableMotionDelay_) || frameFadeDelete_ >= 0) ||
      (bUserIntersectionMode_ || !bIntersectionEnable_) || pOwnReference_.expired() || widthIntersection_ < 0)
    return IntersectionListType();

  ShotData *shotData = _GetShotData();
  if (shotData == nullptr) return IntersectionListType();

  bool res = GetIntersectionTargetList_NoVector(shotData);
  if (res) return listIntersectionTarget_;

  return IntersectionListType();
}

//****************************************************************************
// LooseLaserObject(射出型レーザー)
//****************************************************************************
LooseLaserObject::LooseLaserObject(StageController *stageController) : LaserObject(stageController) {
  typeObject_ = TypeObject::LooseLaser;

  posTail_ = {0, 0};
  posOrigin_ = vec2(0, 0);

  currentLength_ = 0;

  listIntersectionTarget_.push_back(CreateEmptyIntersection());
}

void LooseLaserObject::Clone(script::ObjectBase *_src) {
  LaserObject::Clone(_src);

  auto src = (LooseLaserObject *)_src;

  posTail_ = src->posTail_;
  posOrigin_ = src->posOrigin_;

  currentLength_ = src->currentLength_;
}

void LooseLaserObject::Work() {
  if (frameWork_ == 0) {
    posTail_ = position;
    posOrigin_ = {
        (float)posTail_[0],
        (float)posTail_[1],
    };
  }

  if (enableMovement) {
    _ProcessTransformAct();
    _Move();

    if (delay_.time > 0) {
      --(delay_.time);
      delay_.angle.x += delay_.angle.y;
    }
  }

  _CommonWorkTask();
  //	_AddIntersectionRelativeTarget();
}

void LooseLaserObject::_Move() {
  if (delay_.time == 0 || bEnableMotionDelay_) MoveObject::_Move();
  script::DrawableObject::SetX(static_cast<float>(position[0]));
  script::DrawableObject::SetY(static_cast<float>(position[1]));

  double angleZ = GetDirectionAngle();

  if (delay_.time <= 0 || bEnableMotionDelay_) {
    currentLength_ = hypot(posTail_[0] - position[0], posTail_[1] - position[1]);
    if (currentLength_ >= length_) {
      // float speed = GetSpeed();
      posTail_[0] = position[0] - length_ * move_.x;
      posTail_[1] = position[1] - length_ * move_.y;
    }
  }
  if (lastAngle_ != angleZ) {
    lastAngle_ = angleZ;
    move_ = vec2(cosf(static_cast<float>(lastAngle_)), sinf(static_cast<float>(lastAngle_)));
  }
}

void LooseLaserObject::_DeleteInAutoClip() {
  if (IsDeleted() || !IsAutoDelete()) return;

  irect *const rcStgFrame = stageController_->GetStageInformation()->GetStgFrameRect();
  irect *const rcClipBase = stageController_->GetShotManager()->GetShotDeleteClip();
  irect rcDeleteClip = script::ColorMath::ComputeAutoDeleteClip(*rcStgFrame, *rcClipBase);

  const bool outside = !rcDeleteClip.contains(ivec2{static_cast<int>(position[0]), static_cast<int>(position[1])}) &&
                       !rcDeleteClip.contains(ivec2{static_cast<int>(posTail_[0]), static_cast<int>(posTail_[1])});
  if (_LeaveByProgram(outside) || !outside) return;
  auto objectManager = stageController_->GetMainObjectManager();
  objectManager->DeleteObject(this);
}

bool LooseLaserObject::GetIntersectionTargetList_NoVector(ShotData *shotData) {
  if (HasOwnShapes()) {
    _SetOwnShapeTargets();
    return true;
  }
  if (std::abs(hitboxScale_.x) < 0.01f) return false;

  float invLengthS = (1.0f - (1.0f - invalidLengthStart_) * hitboxScale_.y) * 0.5f;
  float invLengthE = (1.0f - (1.0f - invalidLengthEnd_) * hitboxScale_.y) * 0.5f;

  float lineXS = static_cast<float>(Math::Lerp::Linear(position[0], posTail_[0], invLengthS));
  float lineYS = static_cast<float>(Math::Lerp::Linear(position[1], posTail_[1], invLengthS));
  float lineXE = static_cast<float>(Math::Lerp::Linear(posTail_[0], position[0], invLengthE));
  float lineYE = static_cast<float>(Math::Lerp::Linear(posTail_[1], position[1], invLengthE));

  {
    // (the slots after the first held the script's own hit areas, if it ever gave some)
    for (size_t k = 1; k < listIntersectionTarget_.size(); ++k)
      listIntersectionTarget_[k].first = false;
    IntersectionPairType *pPair = &listIntersectionTarget_[0];
    auto *pTarget = targetInSlot<LineTarget>(*pPair, IntersectionTarget::SHAPE_LINE);
    pPair->first = true;

    geometry::WidthLine *pDstLine = &pTarget->GetLine();
    *pDstLine = geometry::WidthLine(lineXS, lineYS, lineXE, lineYE, widthIntersection_ * hitboxScale_.x);

    pTarget->SetTargetType(typeOwner_ == OWNER_PLAYER ? IntersectionTarget::TYPE_PLAYER_SHOT
                                                      : IntersectionTarget::TYPE_ENEMY_SHOT);
    pTarget->SetOwner(this, pOwnReference_);
    pTarget->SetIntersectionSpace();
  }

  return true;
}

void LooseLaserObject::Render(BlendMode targetBlend) {
  ShotData *shotData = _GetShotData();
  if (shotData == nullptr) return;

  vec2 rPos{};
  vec2 rScale{};
  vec2 rAngle{}; //[cos, sin]
  ArgbColor rColor;

  // Render delay
  if (delay_.time > 0) {
    BlendMode objBlendType = GetDelayBlendType();
    objBlendType = objBlendType == BlendMode::NONE ? BlendMode::ADD_ARGB : objBlendType;

    if (objBlendType == targetBlend) {
      ShotData *delayData = _GetShotData(delay_.id >= 0 ? delay_.id : shotData->GetDefaultDelayID());
      if (delayData) {
        ShotDataFrame *delayFrame = delayData ? delayData->GetFrame(frameWork_) : nullptr;

        rPos = bEnableMotionDelay_ ? posOrigin_ : vec2(position_);
        if (bRoundingPosition_) {
          rPos.x = roundf(rPos.x);
          rPos.y = roundf(rPos.y);
        }
        rScale.x = rScale.y = delay_.GetScale();
        rAngle = (delay_.angle.y != 0) ? vec2(cosf(delay_.angle.x), sinf(delay_.angle.x)) : move_;

        rColor = (delay_.colorRep != 0) ? delay_.colorRep : shotData->GetDelayColor();
        if (delay_.colorMix) rColor = script::ColorMath::MultiplyColor(rColor, color_);
        {
          byte alpha = script::ColorMath::ClampColorByte(((rColor >> 24) & 0xff) * delay_.GetAlpha());
          rColor = (rColor & 0x00ffffff) | (alpha << 24);
        }

        _DefaultShotRender(delayData, delayFrame, rPos.x, rPos.y, atan2f(rAngle.y, rAngle.x), rScale.x, rScale.y,
                           rColor, targetBlend);
      }
    }
  }

  // Render laser
  if (delay_.time == 0 || bEnableMotionDelay_) {
    BlendMode objBlendType = GetBlendType();
    objBlendType = objBlendType == BlendMode::NONE ? BlendMode::ADD_ARGB : objBlendType;

    if (objBlendType == targetBlend) {
      ShotDataFrame *shotFrame = shotData->GetFrame(frameWork_);

      float dx = static_cast<float>(posTail_[0] - position[0]);
      float dy = static_cast<float>(posTail_[1] - position[1]);

      if (currentLength_ > 0 && widthRender_ != 0) {
        rPos = vec2(position[0] + posTail_[0], position[1] + posTail_[1]);
        rPos /= 2; // Render from the laser center
        if (bRoundingPosition_) {
          rPos.x = roundf(rPos.x);
          rPos.y = roundf(rPos.y);
        }

        rect *rcDst = shotFrame->GetDestRect();
        rScale.x = widthRender_ / rcDst->width() * scale_.x;
        rScale.y = static_cast<float>(currentLength_ / rcDst->height() * scale_.y);

        rAngle = vec2(dy, -dx) / static_cast<float>(currentLength_);

        rColor = color_;
        {
          float alphaRate = shotData->GetAlpha() / 255.0f;
          if (frameFadeDelete_ >= 0) alphaRate *= std::clamp<float>((float)frameFadeDelete_ / FRAME_FADEDELETE, 0, 1);
          byte alpha = script::ColorMath::ClampColorByte(((rColor >> 24) & 0xff) * alphaRate);
          rColor = (rColor & 0x00ffffff) | (alpha << 24);
        }

        _DefaultShotRender(shotData, shotFrame, rPos.x, rPos.y, atan2f(rAngle.y, rAngle.x), rScale.x, rScale.y,
                           rColor, targetBlend);
      }
    }
  }
}

void LooseLaserObject::_SendDeleteEvent(TypeDelete type) {
  if (typeOwner_ != OWNER_ENEMY) return;
  if (!stageController_->GetShotManager()->IsDeleteEventEnable(type)) return;

  const double ex = position[0];
  const double ey = position[1];
  const bool bMakeItem = delay_.time == 0 || bEnableMotionDelay_;

  for (double itemPos = 0; itemPos < currentLength_; itemPos += itemDistance_) {
    _NotifyShotDeleted(type, ex - itemPos * move_.x, ey - itemPos * move_.y, bMakeItem);
  }
}

//****************************************************************************
// StraightLaserObject(設置型レーザー)
//****************************************************************************
StraightLaserObject::StraightLaserObject(StageController *stageController) : LaserObject(stageController) {
  typeObject_ = TypeObject::StraightLaser;

  angLaser_ = 0;
  frameFadeDelete_ = -1;

  bUseSouce_ = true;
  bUseEnd_ = false;
  idImageEnd_ = -1;

  delaySize_ = vec2(1, 1);

  scaleX_ = 0.05f;

  bLaserExpand_ = true;

  move_ = vec2(1, 0);

  listIntersectionTarget_.push_back(CreateEmptyIntersection());
}

void StraightLaserObject::Clone(script::ObjectBase *_src) {
  LaserObject::Clone(_src);

  auto src = (StraightLaserObject *)_src;

  angLaser_ = src->angLaser_;

  bUseSouce_ = src->bUseSouce_;
  bUseEnd_ = src->bUseEnd_;
  idImageEnd_ = src->idImageEnd_;

  delaySize_ = src->delaySize_;
  scaleX_ = src->scaleX_;
  bLaserExpand_ = src->bLaserExpand_;
}

void StraightLaserObject::Work() {
  if (frameWork_ == 0 && delay_.time == 0) scaleX_ = 1.0f;

  if (enableMovement) {
    _ProcessTransformAct();
    _Move();

    if (!bLaserExpand_ || delay_.time > 0) {
      if (delay_.time > 0) --(delay_.time);
      scaleX_ = std::max(0.05f, scaleX_ - 0.1f);
    } else if (bLaserExpand_)
      scaleX_ = std::min(1.0f, scaleX_ + 0.1f);

    delay_.angle.x += delay_.angle.y;

    if (lastAngle_ != angLaser_) {
      lastAngle_ = angLaser_;
      move_ = vec2(cosf(static_cast<float>(angLaser_)), sinf(static_cast<float>(angLaser_)));
    }
  }

  _CommonWorkTask();
}

void StraightLaserObject::_DeleteInAutoClip() {
  if (IsDeleted() || !IsAutoDelete()) return;

  irect *const rcStgFrame = stageController_->GetStageInformation()->GetStgFrameRect();
  irect *const rcClipBase = stageController_->GetShotManager()->GetShotDeleteClip();
  irect rcDeleteClip = script::ColorMath::ComputeAutoDeleteClip(*rcStgFrame, *rcClipBase);

  double posXE = position[0] + length_ * move_.x;
  double posYE = position[1] + length_ * move_.y;

  const bool outside = !rcDeleteClip.contains(ivec2{static_cast<int>(position[0]), static_cast<int>(position[1])}) &&
                       !rcDeleteClip.contains(ivec2{static_cast<int>(posXE), static_cast<int>(posYE)});
  if (_LeaveByProgram(outside) || !outside) return;
  auto objectManager = stageController_->GetMainObjectManager();
  objectManager->DeleteObject(this);
}

bool StraightLaserObject::GetIntersectionTargetList_NoVector(ShotData *shotData) {
  if (scaleX_ < 1 && typeOwner_ != OWNER_PLAYER) return false;

  if (HasOwnShapes()) {
    _SetOwnShapeTargets();
    return true;
  }

  float length = length_ * hitboxScale_.y;
  if (std::abs(hitboxScale_.x) < 0.01f || std::abs(length) < 0.01f) return false;

  double posXE = position[0] + length * move_.x;
  double posYE = position[1] + length * move_.y;
  float invLenHalfS = invalidLengthStart_ * 0.5f;
  float invLenHalfE = invalidLengthEnd_ * 0.5f;

  float lineXS = static_cast<float>(Math::Lerp::Linear(position[0], posXE, invLenHalfS));
  float lineYS = static_cast<float>(Math::Lerp::Linear(position[1], posYE, invLenHalfS));
  float lineXE = static_cast<float>(Math::Lerp::Linear(posXE, position[0], invLenHalfE));
  float lineYE = static_cast<float>(Math::Lerp::Linear(posYE, position[1], invLenHalfE));

  {
    IntersectionPairType *pPair = &listIntersectionTarget_[0];

    for (size_t k = 1; k < listIntersectionTarget_.size(); ++k)
      listIntersectionTarget_[k].first = false;
    LineTarget *pTarget = dynamic_cast<LineTarget *>(pPair->second.get());
    if (pTarget == nullptr) {
      pTarget = new LineTarget();
      pPair->second.reset(pTarget);
    }
    pPair->first = true;

    geometry::WidthLine *pDstLine = &pTarget->GetLine();
    *pDstLine = geometry::WidthLine(lineXS, lineYS, lineXE, lineYE, widthIntersection_ * hitboxScale_.x);

    pTarget->SetTargetType(typeOwner_ == OWNER_PLAYER ? IntersectionTarget::TYPE_PLAYER_SHOT
                                                      : IntersectionTarget::TYPE_ENEMY_SHOT);
    pTarget->SetOwner(this, pOwnReference_);
    pTarget->SetIntersectionSpace();
  }

  return true;
}

void StraightLaserObject::Render(BlendMode targetBlend) {
  ShotData *shotData = _GetShotData();
  if (shotData == nullptr) return;

  ArgbColor rColor;

  // Render laser
  {
    BlendMode objBlendType = GetBlendType();
    objBlendType = objBlendType == BlendMode::NONE ? BlendMode::ADD_ARGB : objBlendType;

    if (objBlendType == targetBlend) {
      ShotDataFrame *shotFrame = shotData->GetFrame(frameWork_);

      vec2 rAngle(move_.y, -move_.x);

      float _renderWd = std::max<float>(std::abs(widthRender_) * scaleX_, 2.0f) * scale_.x;
      float _renderLn = length_ * scale_.y;

      // Render from the laser center
      vec2 rPos = vec2(position[0] * 2 + move_.x * _renderLn, position[1] * 2 + move_.y * _renderLn) / 2.f;
      if (bRoundingPosition_) {
        rPos.x = roundf(rPos.x);
        rPos.y = roundf(rPos.y);
      }

      rect *rcDst = shotFrame->GetDestRect();
      vec2 rScale(_renderWd / rcDst->width(), _renderLn / rcDst->height());

      rColor = color_;
      {
        float alphaRate = shotData->GetAlpha() / 255.0f;
        if (frameFadeDelete_ >= 0)
          alphaRate *= std::clamp<float>((float)frameFadeDelete_ / FRAME_FADEDELETE_LASER, 0, 1);
        byte alpha = script::ColorMath::ClampColorByte(((rColor >> 24) & 0xff) * alphaRate);
        rColor = (rColor & 0x00ffffff) | (alpha << 24);
      }

      // Old matrix pattern negated rAngle relative to the usual rotate-scale shape (the laser
      // texture is authored with a 90-degree offset from the travel direction) - equivalent to
      // rotating by atan2f(-rAngle.y, -rAngle.x).
      _DefaultShotRender(shotData, shotFrame, rPos.x, rPos.y, atan2f(-rAngle.y, -rAngle.x), rScale.x, rScale.y,
                         rColor, targetBlend);
    }
  }

  // Render delay(s)
  if ((bUseSouce_ || bUseEnd_) && (frameFadeDelete_ < 0)) {
    BlendMode objBlendType = GetDelayBlendType();
    objBlendType = objBlendType == BlendMode::NONE ? BlendMode::ADD_ARGB : objBlendType;

    if (objBlendType == targetBlend) {
      rColor = (delay_.colorRep != 0) ? delay_.colorRep : shotData->GetDelayColor();
      if (delay_.colorMix) rColor = script::ColorMath::MultiplyColor(rColor, color_);

      const float delaySizeBase = widthRender_ * 4 / 3.0f;

      auto _AddDelay = [&](vec2 delayPos, int delayID, float delaySize) {
        if (bRoundingPosition_) {
          delayPos.x = roundf(delayPos.x);
          delayPos.y = roundf(delayPos.y);
        }
        delaySize *= delaySizeBase;

        ShotData *delayData = _GetShotData(delay_.id >= 0 ? delay_.id : shotData->GetDefaultDelayID());
        if (delayData) {
          ShotDataFrame *delayFrame = delayData->GetFrame(frameWork_);

          vec2 rAngle = (delay_.angle.y != 0) ? vec2(cosf(delay_.angle.x), sinf(delay_.angle.x)) : move_;
          float rScaleX = delaySize / delayFrame->GetDestRect()->width();
          float rScaleY = delaySize / delayFrame->GetDestRect()->height();

          _DefaultShotRender(delayData, delayFrame, delayPos.x, delayPos.y, atan2f(rAngle.y, rAngle.x), rScaleX,
                             rScaleY, rColor, targetBlend);
        }
      };

      if (bUseSouce_) {
        vec2 delayPos(position_);
        _AddDelay(delayPos, delay_.id, delaySize_.x);
      }
      if (bUseEnd_) {
        vec2 delayPos(position_.x + length_ * cosf(static_cast<float>(angLaser_)), position_.y + length_ * sinf(static_cast<float>(angLaser_)));
        _AddDelay(delayPos, idImageEnd_, delaySize_.y);
      }
    }
  }
}

void StraightLaserObject::_SendDeleteEvent(TypeDelete type) {
  if (typeOwner_ != OWNER_ENEMY) return;
  if (!stageController_->GetShotManager()->IsDeleteEventEnable(type)) return;

  const bool bMakeItem = delay_.time == 0;

  for (double itemPos = 0; itemPos < length_; itemPos += itemDistance_) {
    _NotifyShotDeleted(type, position[0] + itemPos * move_.x, position[1] + itemPos * move_.y, bMakeItem);
  }
}
