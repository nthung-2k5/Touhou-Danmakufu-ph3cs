#include "danmakufu/stage/shot/CurveLaser.hpp"

#include "danmakufu/core/Math.hpp"
#include "danmakufu/core/Types.hpp"
#include "danmakufu/Engine.hpp"
#include "danmakufu/geometry/Shapes.hpp"
#include "danmakufu/graphics/ArgbColor.hpp"
#include "danmakufu/graphics/FrameRenderer.hpp"
#include "danmakufu/graphics/Texture.hpp"
#include "danmakufu/graphics/Types.hpp"
#include "danmakufu/graphics/Vertex.hpp"
#include "danmakufu/script/ColorMath.hpp"
#include "danmakufu/script/ScriptObject.hpp"
#include "danmakufu/stage/Intersection.hpp"
#include "danmakufu/stage/Movement.hpp"
#include "danmakufu/stage/shot/Laser.hpp"
#include "danmakufu/stage/shot/ShotData.hpp"
#include "danmakufu/stage/shot/ShotManager.hpp"
#include "danmakufu/stage/shot/ShotTargets.hpp"
#include "danmakufu/stage/StageController.hpp"

using namespace danmakufu;
using namespace danmakufu::stage;

//****************************************************************************
// CurveLaserObject(曲がる型レーザー)
//****************************************************************************
CurveLaserObject::CurveLaserObject(StageController *stageController) : LaserObject(stageController) {
  typeObject_ = TypeObject::CurveLaser;
  tipDecrement_ = 0.0f;

  invalidLengthStart_ = 0.02f;
  invalidLengthEnd_ = 0.02f;

  itemDistance_ = 6.0f;

  bCap_ = false;
  posOrigin_ = vec2(0, 0);
}

void CurveLaserObject::Clone(script::ObjectBase *_src) {
  LaserObject::Clone(_src);

  auto src = (CurveLaserObject *)_src;

  listPosition_ = src->listPosition_;
  listRectIncrement_ = src->listRectIncrement_;

  posXO_ = src->posXO_;
  posYO_ = src->posYO_;
  tipDecrement_ = src->tipDecrement_;
  bCap_ = src->bCap_;
  posOrigin_ = src->posOrigin_;
}

void CurveLaserObject::Work() {
  if (frameWork_ == 0) {
    posOrigin_.x = static_cast<float>(position[0]);
    posOrigin_.y = static_cast<float>(position[1]);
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

void CurveLaserObject::_Move() {
  if (delay_.time == 0 || bEnableMotionDelay_) MoveObject::_Move();
  script::DrawableObject::SetX(static_cast<float>(position[0]));
  script::DrawableObject::SetY(static_cast<float>(position[1]));

  {
    double angleZ = GetDirectionAngle();
    if (lastAngle_ != angleZ) {
      lastAngle_ = angleZ;
      move_ = vec2(cosf(static_cast<float>(lastAngle_)), sinf(static_cast<float>(lastAngle_)));
    }

    vec2 newNodePos(position[0], position[1]);
    vec2 newNodeVertF(-move_.y, move_.x); // 90 degrees rotation
    PushNode(CreateNode(newNodePos, newNodeVertF, 1.0f));
  }
}

CurveLaserObject::LaserNode CurveLaserObject::CreateNode(const vec2 &pos, const vec2 &rFac,
                                                               float widthMul, ArgbColor col) {
  LaserNode node;
  node.parent = this;
  node.pos = pos;
  {
    float nx = rFac.x;
    float ny = rFac.y;
    node.vertOff[0] = {nx, ny};
    node.vertOff[1] = {-nx, -ny};
  }
  node.widthMul = widthMul;
  node.color = col;
  return node;
}

void CurveLaserObject::NodeRing::PushFront(const LaserNode &node, const size_t maxCount) {
  if (maxCount == 0) {
    count_ = 0;
    return;
  }
  // The oldest nodes are the last ones: dropping them is counting fewer
  if (count_ >= maxCount) count_ = maxCount - 1;

  if (count_ == slots_.size()) {
    // Full below the length: a bigger ring, the nodes in order from its first slot
    const size_t capacity = std::max(count_ + 1, std::min(maxCount, std::max<size_t>(8, slots_.size() * 2)));
    Vec<LaserNode> slots(capacity);
    for (size_t i = 0; i < count_; ++i)
      slots[i] = (*this)[i];
    slots_ = MOVE(slots);
    head_ = 0;
  }

  head_ = head_ == 0 ? slots_.size() - 1 : head_ - 1;
  slots_[head_] = node;
  ++count_;
}

CurveLaserObject::LaserNode *CurveLaserObject::GetNodeAt(size_t index) {
  return index < listPosition_.size() ? &listPosition_[index] : nullptr;
}

void CurveLaserObject::PushNode(const LaserNode &node) {
  // (a negative length keeps every node, as the list's size_t comparison did)
  listPosition_.PushFront(node, length_ < 0 ? SIZE_MAX : static_cast<size_t>(length_));
}

void CurveLaserObject::_DeleteInAutoClip() {
  if (IsDeleted() || !IsAutoDelete()) return;
  ShotManager *shotManager = stageController_->GetShotManager();

  irect *const rcStgFrame = stageController_->GetStageInformation()->GetStgFrameRect();
  irect *const rcClipBase = stageController_->GetShotManager()->GetShotDeleteClip();
  irect rcDeleteClip = script::ColorMath::ComputeAutoDeleteClip(*rcStgFrame, *rcClipBase);

  // Checks if the node is within the bounding rect
  bool anyNodeInRect = false;
  for (size_t i = 0; i < listPosition_.size() && !anyNodeInRect; ++i) {
    const LaserNode &node = listPosition_[i];
    anyNodeInRect = rcDeleteClip.contains(ivec2{static_cast<int>(node.pos.x), static_cast<int>(node.pos.y)});
  }

  // Can't find any node within the bounding rect
  if (!anyNodeInRect) {
    auto objectManager = stageController_->GetMainObjectManager();
    objectManager->DeleteObject(this);
  }
}

bool CurveLaserObject::GetIntersectionTargetList_NoVector(ShotData *shotData) {
  if (HasOwnShapes()) {
    _SetOwnShapeTargets();
    return true;
  }
  if (std::abs(hitboxScale_.x) < 0.01f || std::abs(hitboxScale_.y) < 0.01f) return false;

  IntersectionManager *intersectionManager = stageController_->GetIntersectionManager();

  size_t countPos = listPosition_.size();
  size_t countIntersection = countPos > 0U ? countPos - 1U : 0U;

  if (countIntersection == 0) return false;

  if (listIntersectionTarget_.size() < countIntersection)
    listIntersectionTarget_.resize(countIntersection, CreateEmptyIntersection());
  for (auto &i : listIntersectionTarget_)
    i.first = false;

  float iLengthS = invalidLengthStart_ * 0.5f;
  float iLengthE = 0.5f + (1.0f - invalidLengthEnd_) * 0.5f;
  int posInvalidS = (int)(countPos * iLengthS);
  int posInvalidE = (int)(countPos * iLengthE);
  float iWidth = widthIntersection_ * hitboxScale_.x;

  for (size_t iPos = 0; iPos < countIntersection; ++iPos) {
    IntersectionPairType *pPair = &listIntersectionTarget_[iPos];

    if ((int)iPos < posInvalidS || (int)iPos > posInvalidE) {
      pPair->first = false;
      continue;
    }

    auto *pTarget = targetInSlot<LineTarget>(*pPair, IntersectionTarget::SHAPE_LINE);
    pPair->first = true;

    const vec2 *nodeS = &listPosition_[iPos].pos;
    const vec2 *nodeE = &listPosition_[iPos + 1].pos;

    geometry::WidthLine *pDstLine = &pTarget->GetLine();
    *pDstLine = geometry::WidthLine(nodeS->x, nodeS->y, nodeE->x, nodeE->y, iWidth);

    pTarget->SetTargetType(typeOwner_ == OWNER_PLAYER ? IntersectionTarget::TYPE_PLAYER_SHOT
                                                      : IntersectionTarget::TYPE_ENEMY_SHOT);
    pTarget->SetOwner(this, pOwnReference_);
    pTarget->SetIntersectionSpace();
  }

  return true;
}

void CurveLaserObject::Render(BlendMode targetBlend) {
  ShotData *shotData = _GetShotData();
  if (shotData == nullptr) return;

  // Render delay
  if (delay_.time > 0) {
    BlendMode objBlendType = GetDelayBlendType();
    objBlendType = objBlendType == BlendMode::NONE ? BlendMode::ADD_ARGB : objBlendType;

    if (objBlendType == targetBlend) {
      ShotData *delayData = _GetShotData(delay_.id >= 0 ? delay_.id : shotData->GetDefaultDelayID());
      if (delayData) {
        ShotDataFrame *shotFrame = delayData->GetFrame(frameWork_);

        vec2 rScale{};
        vec2 rAngle{}; //[cos, sin]
        ArgbColor rColor;

        vec2 rPos = bEnableMotionDelay_ ? posOrigin_ : vec2(position_);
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

        _DefaultShotRender(delayData, shotFrame, rPos.x, rPos.y, atan2f(rAngle.y, rAngle.x), rScale.x, rScale.y,
                           rColor, targetBlend);
      }
    }
  }

  // Render laser
  if (listPosition_.size() > 1U) {
    BlendMode objBlendType = GetBlendType();
    objBlendType = objBlendType == BlendMode::NONE ? BlendMode::ADD_ARGB : objBlendType;

    if (objBlendType == targetBlend) {
      ShotDataFrame *shotFrame = shotData->GetFrame(frameWork_);

      size_t countPos = listPosition_.size();
      size_t countRect = countPos - 1U;
      size_t halfPos = countRect / 2U;

      const Rc<Texture> &texture = shotFrame->GetVertexBufferContainer()->GetTexture();
      vec2 texSizeInv = vec2(1.0f / texture->width(), 1.0f / texture->height());

      const irect *rcSrcOrg = shotFrame->GetSourceRect();

      float alphaRateShot = shotData->GetAlpha() / 255.0f;
      if (frameFadeDelete_ >= 0) alphaRateShot *= std::clamp<float>((float)frameFadeDelete_ / FRAME_FADEDELETE, 0, 1);

      float baseAlpha = static_cast<float>((color_ >> 24) & 0xff);
      float tipAlpha = baseAlpha * (1.0f - tipDecrement_);

      float rcLen = static_cast<float>(rcSrcOrg->bottom() - rcSrcOrg->top());
      float rcLenH = rcLen * 0.5f;

      float rcInc = (rcLen / (float)countRect) * texSizeInv.y;
      float rectV = rcSrcOrg->top() * texSizeInv.y;

      float incDistFactor = rcLen * texSizeInv.y / widthRender_;
      float rcMidPt = rcLenH * texSizeInv.y;

      listRectIncrement_.resize(countPos);
      std::fill(listRectIncrement_.begin(), listRectIncrement_.end(), 0.0f);
      {
        bool bCappable = false;
        if (bCap_) {
          // :WHAT:

          size_t i = 0;
          size_t iPos = 0;
          float remLen = rcMidPt;

          auto tryCap = [&](size_t node, size_t nodeNext) -> bool {
            if (i > halfPos) // Auto-fails if cap crosses the half-way point
              return false;

            const vec2 *pos = &listPosition_[node].pos;
            const vec2 *posNext = &listPosition_[nodeNext].pos;
            // vec2* off = &itr->vertOff[0];
            // float wid = std::max(hypotf(off->x, off->y) * 2, 1.0f);
            float incDist = hypotf(posNext->x - pos->x, posNext->y - pos->y) * incDistFactor;

            if (listRectIncrement_[iPos] == 0) // Fails if element was already written to
              listRectIncrement_[iPos] = std::min(incDist, remLen);
            else
              return false;

            remLen -= incDist;
            return true;
          };

          // From the head towards the tail, then from the tail towards the head (tryCap fails before it reaches the
          // other end, so the node after the one it caps always exists)
          bCappable = true;
          for (size_t node = 0; bCappable && remLen > 0 && node < countPos; ++node, ++i, ++iPos)
            bCappable = tryCap(node, node + 1);

          i = 0;
          iPos = countPos - 2; // Ends straight up do not work otherwise?
          remLen = rcMidPt;
          for (size_t fromTail = 0; bCappable && remLen > 0 && fromTail < countPos; ++fromTail, ++i, --iPos)
            bCappable = tryCap(countPos - 1 - fromTail, countPos - 2 - fromTail);
        }
        if (!bCappable) // If capping fails (or is disabled), just use the regular increment
          std::fill(listRectIncrement_.begin(), listRectIncrement_.end(), rcInc);
      }

      // The vertices go straight into a batch of the shot manager: the strip each laser drew on its own, with the
      // laser's colour as the batch's object colour
      ShotManager *shotManager = stageController_->GetShotManager();
      const size_t countVert = countPos * 2U;
      const Span<Vertex2D> vertices = shotManager->GetStripBatches().draw(
        engine().frameRenderer().layers(),
        {
          .texture = texture,
          .shader = shader_,
          .blend = targetBlend,
          .minFilter = shotManager->GetTextureFilterMin(),
          .magFilter = shotManager->GetTextureFilterMag(),
          .color = script::ColorMath::ARGBToColor(color_),
          .layer = layer_,
          .subLayer = subLayer_,
        },
        countVert
      );
      if (vertices.empty()) return;

      float inv_halfPos = 1.0f / halfPos, inv_halfPosDec = 1.0f / (halfPos - 1);
      float halfWidthRender = widthRender_ / 2.0f;

      for (size_t iPos = 0U; iPos < countPos; ++iPos) {
        const LaserNode &node = listPosition_[iPos];
        float nodeAlpha = baseAlpha;
        if (iPos > halfPos)
          nodeAlpha = Math::Lerp::Linear(baseAlpha, tipAlpha, (iPos - halfPos + 1) * inv_halfPos);
        else if (iPos < halfPos)
          nodeAlpha = Math::Lerp::Linear(tipAlpha, baseAlpha, iPos * inv_halfPosDec);
        nodeAlpha = std::max(0.0f, nodeAlpha);

        float renderWd = std::max(halfWidthRender * node.widthMul, 1.0f) * scale_.x;

        ArgbColor thisColor = 0xffffffff;
        {
          byte alpha = script::ColorMath::ClampColorByte(nodeAlpha * alphaRateShot);
          thisColor = (thisColor & 0x00ffffff) | (alpha << 24);
        }
        if (node.color != 0xffffffff) thisColor = script::ColorMath::MultiplyColor(thisColor, node.color);

        u8color4 vertColor = script::ColorMath::ARGBToColor(thisColor);

        for (size_t iVert = 0U; iVert < 2U; ++iVert) {
          Vertex2D *pv = &vertices[iPos * 2 + iVert];

          float u = (iVert == 0 ? rcSrcOrg->left() : rcSrcOrg->right()) * texSizeInv.x;

          // World-space absolute positions, exactly like the old baked vertex buffer - the mesh's
          // own transform is left at identity so Transform::toMatrix() doesn't disturb them.
          pv->position = vec3(node.pos.x + node.vertOff[iVert].x * renderWd, node.pos.y + node.vertOff[iVert].y * renderWd,
                              position_.z);
          pv->texCoord = vec2(u, rectV);
          pv->color = vertColor;
        }

        rectV += listRectIncrement_[iPos];
      }
    }
  }
}

void CurveLaserObject::_SendDeleteEvent(TypeDelete type) {
  if (typeOwner_ != OWNER_ENEMY) return;

  if (!stageController_->GetShotManager()->IsDeleteEventEnable(type)) return;

  {
    const bool bMakeItem = delay_.time == 0 || bEnableMotionDelay_;

    size_t countToItem = 0U;
    auto _RequestItem = [&](double ix, double iy) {
      _NotifyShotDeleted(type, ix, iy, bMakeItem);
      ++countToItem;
    };

    float lengthAcc = 0.0;
    for (size_t iPos = 0; iPos + 1 < listPosition_.size(); ++iPos) {
      const vec2 *pos = &listPosition_[iPos].pos;
      const vec2 *posNext = &listPosition_[iPos + 1].pos;
      float nodeDist = hypotf(posNext->x - pos->x, posNext->y - pos->y);
      lengthAcc += nodeDist;

      float createDist = 0U;
      while (lengthAcc >= itemDistance_) {
        float lerpMul = static_cast<float>((itemDistance_ >= nodeDist) ? 0.0 : (createDist / nodeDist));
        _RequestItem(Math::Lerp::Linear(pos->x, posNext->x, lerpMul), Math::Lerp::Linear(pos->y, posNext->y, lerpMul));
        createDist += itemDistance_;
        lengthAcc -= itemDistance_;
      }
    }
  }
}
