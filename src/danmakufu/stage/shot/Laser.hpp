#pragma once

#include "danmakufu/core/Math.hpp"
#include "danmakufu/core/Types.hpp"
#include "danmakufu/script/ScriptObject.hpp"
#include "danmakufu/stage/shot/ShotData.hpp"
#include "danmakufu/stage/shot/ShotObject.hpp"

namespace danmakufu::stage {
//*******************************************************************
// LaserObject(レーザー基本部)
//*******************************************************************
class LaserObject : public ShotObject {
protected:
  int length_;

  // Edge-to-edge
  int widthRender_;
  int widthIntersection_;

  //[0.0, 1.0] from laser head to middle
  float invalidLengthStart_;
  //[0.0, 1.0] from laser tail to middle
  float invalidLengthEnd_;
  float itemDistance_;

  void _AddIntersectionRelativeTarget();
  // A script's own hit areas (HasOwnShapes), in stage offsets from the laser's position, in place of its line or path: one target
  // for each, so the laser hits once for each that touches (the player's beams use this to hurt many times a frame)
  void _SetOwnShapeTargets();

public:
  LaserObject(StageController *stageController);

  virtual void Clone(script::ObjectBase *src);

  virtual void ClearShotObject() { ClearIntersectionRelativeTarget(); }

  virtual void RegistIntersectionTarget() {
    if (!bUserIntersectionMode_) _AddIntersectionRelativeTarget();
  }

  virtual IntersectionListType GetIntersectionTargetList();

  virtual bool GetIntersectionTargetList_NoVector(ShotData *shotData) { return false; }

  int GetLength() { return length_; }

  void SetLength(int length) { length_ = length; }

  int GetRenderWidth() { return widthRender_; }

  void SetRenderWidth(int width) {
    width = std::max(width, 0);
    widthRender_ = width;
    if (widthIntersection_ < 0) widthIntersection_ = width / 4;
  }

  int GetIntersectionWidth() { return widthIntersection_; }

  void SetIntersectionWidth(int width) { widthIntersection_ = std::max(width, 0); }

  void SetInvalidLength(float start, float end) {
    invalidLengthStart_ = start;
    invalidLengthEnd_ = end;
  }

  void SetItemDistance(float dist) { itemDistance_ = std::max(dist, 0.1f); }
};

//*******************************************************************
// LooseLaserObject
//*******************************************************************
class LooseLaserObject : public LaserObject {
protected:
  Math::DVec2 posTail_;
  vec2 posOrigin_{};

  double currentLength_;

  virtual void _DeleteInAutoClip();
  virtual void _Move();
  virtual void _SendDeleteEvent(TypeDelete type);

public:
  LooseLaserObject(StageController *stageController);

  virtual void Clone(script::ObjectBase *src);

  virtual void Work();
  virtual void Render(BlendMode targetBlend);

  virtual bool GetIntersectionTargetList_NoVector(ShotData *shotData);

  virtual void SetX(float x) {
    ShotObject::SetX(x);
    posTail_[0] = x;
  }

  virtual void SetY(float y) {
    ShotObject::SetY(y);
    posTail_[1] = y;
  }
};

//*******************************************************************
// StraightLaserObject (as opposed to CurveLaserObject)
//*******************************************************************
class StraightLaserObject : public LaserObject {
protected:
  double angLaser_;

  bool bUseSouce_;
  bool bUseEnd_;
  int idImageEnd_;

  vec2 delaySize_{};

  float scaleX_;

  bool bLaserExpand_;

  virtual void _DeleteInAutoClip();
  virtual void _SendDeleteEvent(TypeDelete type);

public:
  StraightLaserObject(StageController *stageController);

  virtual void Clone(script::ObjectBase *src);

  virtual void Work();
  virtual void Render(BlendMode targetBlend);

  virtual bool GetIntersectionTargetList_NoVector(ShotData *shotData);

  double GetLaserAngle() { return angLaser_; }

  void SetLaserAngle(double angle) { angLaser_ = angle; }

  void SetFadeDelete() {
    if (frameFadeDelete_ < 0) frameFadeDelete_ = FRAME_FADEDELETE_LASER;
  }

  void SetSourceEnable(bool bEnable) { bUseSouce_ = bEnable; }

  void SetEndEnable(bool bEnable) { bUseEnd_ = bEnable; }

  void SetEndGraphic(int gr) { idImageEnd_ = gr; }

  void SetSourceEndScale(const vec2 &s) { delaySize_ = s; }

  void SetLaserExpand(bool b) { bLaserExpand_ = b; }

  bool GetLaserExpand() { return bLaserExpand_; }
};
} // namespace danmakufu::stage
