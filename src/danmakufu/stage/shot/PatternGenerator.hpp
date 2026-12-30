#pragma once

#include "danmakufu/core/Types.hpp"
#include "danmakufu/graphics/Types.hpp"
#include "danmakufu/script/ScriptObject.hpp"
#include "danmakufu/stage/Movement.hpp"
#include "danmakufu/stage/shot/ShotObject.hpp"
#include "danmakufu/stage/StageObject.hpp"

namespace danmakufu::stage {
//*******************************************************************
// ShotPatternGenerator (ECL-style bullets firing)
//*******************************************************************
class ShotPatternGenerator : public script::ObjectBase, public StageObject {
public:
  enum {
    PATTERN_TYPE_FAN = 0,
    PATTERN_TYPE_FAN_AIMED,
    PATTERN_TYPE_RING,
    PATTERN_TYPE_RING_AIMED,
    PATTERN_TYPE_ARROW,
    PATTERN_TYPE_ARROW_AIMED,
    PATTERN_TYPE_POLYGON,
    PATTERN_TYPE_POLYGON_AIMED,
    PATTERN_TYPE_ELLIPSE,
    PATTERN_TYPE_ELLIPSE_AIMED,
    PATTERN_TYPE_SCATTER_ANGLE,
    PATTERN_TYPE_SCATTER_SPEED,
    PATTERN_TYPE_SCATTER,
    PATTERN_TYPE_LINE,
    PATTERN_TYPE_LINE_AIMED,
    PATTERN_TYPE_ROSE,
    PATTERN_TYPE_ROSE_AIMED,
  };
  static constexpr int BASEPOINT_RESET = -256 * 256; // the base point's "follow the parent", compared with floats

private:
  std::weak_ptr<MoveObject> parent_;

  int idShotData_;
  int typeOwner_;
  TypeObject typeShot_;
  int typePattern_;
  BlendMode iniBlendType_;

  size_t shotWay_;
  size_t shotStack_;

  // Calculate the sets in order-------------------------------------
  // Set 1
  float basePointX_;
  float basePointY_;
  // Set 2
  float basePointOffsetX_;
  float basePointOffsetY_;
  // Set 4
  float fireRadiusOffset_;
  //-----------------------------------------------------------------

  double speedBase_;
  double speedArgument_;
  double angleBase_;
  double angleArgument_;

  int delay_;
  // bool delayMove_;

  int laserWidth_;
  int laserLength_;

  Vec<ShotPatternTransform> listTransformation_;

public:
  ShotPatternGenerator(StageController *stageController);

  virtual void Clone(script::ObjectBase *src);

  virtual void Render() {}

  virtual void SetRenderState() {}

  void AddTransformation(ShotPatternTransform &entry) { listTransformation_.push_back(entry); }

  void SetTransformation(size_t off, ShotPatternTransform &entry);

  void ClearTransformation() { listTransformation_.clear(); }

  void SetParent(Rc<MoveObject> obj) { parent_ = obj; }

  void FireSet(void *scriptData, StageController *controller, Vec<int> *idVector);

  void SetGraphic(int id) { idShotData_ = id; }

  void SetTypeOwner(int type) { typeOwner_ = type; }

  void SetTypePattern(int type) { typePattern_ = type; }

  void SetTypeShot(TypeObject type) { typeShot_ = type; }

  void SetBlendType(BlendMode type) { iniBlendType_ = type; }

  void SetWayStack(size_t way, size_t stack) {
    shotWay_ = way;
    shotStack_ = stack;
  };

  void SetBasePoint(float bx, float by) {
    basePointX_ = bx;
    basePointY_ = by;
  }

  void SetOffsetFromBasePoint(float ox, float oy) {
    basePointOffsetX_ = ox;
    basePointOffsetY_ = oy;
  }

  void SetRadiusFromFirePoint(float r) { fireRadiusOffset_ = r; }

  void SetSpeed(double base, double arg) {
    speedBase_ = base;
    speedArgument_ = arg;
  }

  void SetAngle(double base, double arg) {
    angleBase_ = base;
    angleArgument_ = arg;
  }

  void SetDelay(int delay) { delay_ = delay; }

  // void SetDelayMotion(bool b) { delayMove_ = b; }
  void SetLaserArgument(int width, int length) {
    laserWidth_ = width;
    laserLength_ = length;
  }
};
} // namespace danmakufu::stage
