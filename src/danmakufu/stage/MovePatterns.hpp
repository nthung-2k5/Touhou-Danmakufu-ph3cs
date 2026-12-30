#pragma once

#include "danmakufu/core/Math.hpp"
#include "danmakufu/geometry/Shapes.hpp"
#include "danmakufu/stage/Movement.hpp"

namespace danmakufu::stage {
class AnglePattern;
class XYPattern;
class XYAnglePattern;
class LinePattern;

class AnglePattern : public MovePattern {
  friend MoveObject;
  friend XYPattern;
  friend XYAnglePattern;

public:
  enum : int8_t {
    SET_SPEED,
    SET_ANGLE,
    SET_ACCEL,
    SET_AGVEL,
    SET_SPMAX,
    SET_SPMAX2,
    SET_AGACC,
    SET_AGMAX,
    ADD_SPEED,
    ADD_ANGLE,
    ADD_ACCEL,
    ADD_AGVEL,
    ADD_SPMAX,
    ADD_AGACC,
    ADD_AGMAX
  };

public:
  double speed;
  double acceleration;
  double maxSpeed;
  double angularVelocity;
  double angularAcceleration;
  double angularMaxVelocity;

protected:
  std::weak_ptr<MoveObject> objRelative_;

public:
  AnglePattern(MoveObject *target);

  MovePattern *Clone() const override { return new AnglePattern(*this); }

  void Activate(MovePattern *src) override;
  void Move() override;

  MovePatternType GetType() const override { return MovePatternType::Angle; }

  double GetSpeed() const override { return speed; }

  void SetDirectionAngle(double angle);

  void SetRelativeObject(std::weak_ptr<MoveObject> obj) { objRelative_ = obj; }

  void SetRelativeObject(int id) { objRelative_ = _GetMoveObject(id); }

  double GetSpeedX() const override { return speed * c_; }

  double GetSpeedY() const override { return speed * s_; }
};

class XYPattern : public MovePattern {
  friend MoveObject;
  friend AnglePattern;
  friend XYAnglePattern;

public:
  enum : int8_t {
    SET_S_X,
    SET_S_Y,
    SET_A_X,
    SET_A_Y,
    SET_M_X,
    SET_M_Y,
  };

public:
  double accelerationX;
  double accelerationY;
  double maxSpeedX;
  double maxSpeedY;

public:
  XYPattern(MoveObject *target);

  MovePattern *Clone() const override { return new XYPattern(*this); }

  void Activate(MovePattern *src) override;
  void Move() override;

  MovePatternType GetType() const override { return MovePatternType::XY; }

  double GetSpeed() const override { return hypot(c_, s_); }

  double GetDirectionAngle() const override { return c_ != 0 || s_ != 0 ? atan2(s_, c_) : direction_; }

  double GetSpeedX() const override { return c_; }

  double GetSpeedY() const override { return s_; }

  void SetSpeedX(double x) { c_ = x; }

  void SetSpeedY(double y) { s_ = y; }

  virtual void SetSpeedXY(double x, double y) {
    SetSpeedX(x);
    SetSpeedY(y);
  }

  static double GetDirectionSignRelative(double baseAngle, double sx, double sy);
};

class XYAnglePattern : public XYPattern {
  friend MoveObject;
  friend AnglePattern;

public:
  enum : int8_t {
    SET_S_X,
    SET_S_Y,
    SET_A_X,
    SET_A_Y,
    SET_M_X,
    SET_M_Y,
    SET_ANGLE,
    SET_AGVEL,
    SET_AGACC,
    SET_AGMAX,
  };

public:
  double angOffset;
  double angOffsetVelocity;
  double angOffsetAcceleration;
  double angOffsetMaxVelocity;

public:
  XYAnglePattern(MoveObject *target);

  MovePattern *Clone() const override { return new XYAnglePattern(*this); }

  void Activate(MovePattern *src) override;
  void Move() override;

  MovePatternType GetType() const override { return MovePatternType::XY_WithAngle; }

  double GetDirectionAngle() const override { return c_ != 0 || s_ != 0 ? atan2(s_, c_) + angOffset : direction_; }

  double GetSpeedX() const override { return c_ * cos(angOffset) - s_ * sin(angOffset); }

  double GetSpeedY() const override { return c_ * sin(angOffset) + s_ * cos(angOffset); }

  void SetSpeedXY(double x, double y) override { // For proper de-rotation
    double c = cos(-angOffset), s = sin(-angOffset);
    c_ = x * c - y * s;
    s_ = x * s + y * c;
  }
};

class LinePattern : public MovePattern {
  friend MoveObject;

public:
  enum : int8_t {
    SET_DX,
    SET_DY,
    SET_SP,
    SET_FR,
    SET_WG,
    SET_MS,
    SET_LP,
  };

  enum class LineType {
    Speed,
    Frame,
    Weight,
    Other,
  };

protected:
  uint32_t maxFrame_;
  double speed_;

  Math::DVec2 iniPos_;
  Math::DVec2 targetPos_;

public:
  LinePattern(MoveObject *target);

  void Activate(MovePattern *src) override;
  void Move() override;

  MovePatternType GetType() const override { return MovePatternType::Line; }

  virtual LineType GetLineType() const = 0;

  double GetSpeed() const override { return speed_; }

  // virtual inline double GetDirectionAngle() { return angDirection_; }

  double GetSpeedX() const override { return speed_ * c_; }

  double GetSpeedY() const override { return speed_ * s_; }
};

class LineSpeedPattern : public LinePattern {
  friend MoveObject;

public:
  LineSpeedPattern(MoveObject *target);

  MovePattern *Clone() const override { return new LineSpeedPattern(*this); }

  LineType GetLineType() const override { return LineType::Speed; }

  void SetAtSpeed(double tx, double ty, double speed);
};

class LineFramePattern : public LinePattern {
  friend MoveObject;

public:
  using lerp_func = Math::Lerp::FuncLerp<double, double>;
  using lerp_diff_func = Math::Lerp::FuncLerpDiff<double>;

protected:
  double speedRate_;
  lerp_func moveLerpFunc;
  lerp_diff_func diffLerpFunc;

public:
  LineFramePattern(MoveObject *target);

  MovePattern *Clone() const override { return new LineFramePattern(*this); }

  void Move() override;

  LineType GetLineType() const override { return LineType::Frame; }

  void SetAtFrame(double tx, double ty, uint32_t frame, lerp_func lerpFunc, lerp_diff_func diffFunc);
};

class LineWeightPattern : public LinePattern {
  friend MoveObject;

protected:
  double dist_;
  double weight_;
  double maxSpeed_;

public:
  LineWeightPattern(MoveObject *target);

  MovePattern *Clone() const override { return new LineWeightPattern(*this); }

  void Move() override;

  LineType GetLineType() const override { return LineType::Weight; }

  void SetAtWeight(double tx, double ty, double weight, double maxSpeed);
};
} // namespace danmakufu::stage
