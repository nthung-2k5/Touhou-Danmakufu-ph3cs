#pragma once

#include "danmakufu/core/Types.hpp"
#include "danmakufu/geometry/Shapes.hpp"
#include "danmakufu/script/ScriptObject.hpp"
#include "danmakufu/stage/shot/ShotData.hpp"
#include "danmakufu/stage/shot/ShotObject.hpp"

namespace danmakufu::stage {
//*******************************************************************
// NormalShotObject
//*******************************************************************
class NormalShotObject : public ShotObject {
  friend ShotObject;

protected:
  double angularVelocity_;
  bool bFixedAngle_;

  void _AddIntersectionRelativeTarget();
  // The rectangles and capsules of GetIntersectionTargetList_NoVector, in the slots from `first` on
  void _SetBoxTargets(const Vec<geometry::RoundedBox> &boxes, bool own, size_t first, float scale);
  // From a graphic's coordinates (x to its right, y to its top, as ph3 has them) to the stage's, as the shot is turned
  vec2 _TurnedOffset(float x, float y) const { return vec2{x * move_.x + y * move_.y, x * move_.y - y * move_.x}; }
  virtual void _SendDeleteEvent(TypeDelete type);

public:
  NormalShotObject(StageController *stageController);
  virtual ~NormalShotObject();

  virtual void Clone(script::ObjectBase *src);

  virtual void Work();
  virtual void Render(BlendMode targetBlend);
  virtual u8 GetRenderBlendMask();

  virtual void ClearShotObject() { ClearIntersectionRelativeTarget(); }

  virtual void RegistIntersectionTarget() {
    if (!bUserIntersectionMode_) _AddIntersectionRelativeTarget();
  }

  virtual IntersectionListType GetIntersectionTargetList();
  virtual bool GetIntersectionTargetList_NoVector(ShotData *shotData);

  virtual void SetShotDataID(int id);

  void SetGraphicAngularVelocity(double agv) { angularVelocity_ = agv; }
  double GetGraphicAngularVelocity() const { return angularVelocity_; }

  void SetFixedAngle(bool fix) { bFixedAngle_ = fix; }
};
} // namespace danmakufu::stage
