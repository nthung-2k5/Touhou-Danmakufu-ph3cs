#pragma once

#include "danmakufu/core/Math.hpp"
#include "danmakufu/geometry/Shapes.hpp"
#include "danmakufu/stage/StageObject.hpp"

namespace danmakufu::stage {
class StageController;
class MovePattern;

//*******************************************************************
// MoveObject
//*******************************************************************
class MoveObject : public StageObject {
  friend MovePattern;

protected:
  Box<MovePattern> pattern_;

  int frameMove_;

  uint32_t framePattern_;
  BTreeMap<uint32_t, std::list<Box<MovePattern>>> scheduledPatterns_;

  void _Move();
  void AttachPattern(Box<MovePattern> pattern);

public:
  Math::DVec2 position;

  bool enableMovement;

public:
  MoveObject(StageController *stageController);
  virtual ~MoveObject() = default;

  virtual void Copy(MoveObject *src);

  double GetSpeed();
  void SetSpeed(double speed);
  double GetDirectionAngle();
  void SetDirectionAngle(double angle);

  void SetSpeedX(double speedX);
  void SetSpeedY(double speedY);

  MovePattern *GetPattern() { return pattern_.get(); }

  void SetPattern(Box<MovePattern> pattern);

  void AddPattern(uint32_t frameDelay, Box<MovePattern> pattern, bool mustSchedule = false);
  // Drops the patterns added for later frames that have not started yet
  void ClearScheduledPatterns() { scheduledPatterns_.clear(); }

  int GetMoveFrame() const { return frameMove_; }
};

//*******************************************************************
// MovePattern
//*******************************************************************
enum class MovePatternType {
  None,

  Angle,
  XY,
  XY_WithAngle,
  Line,
  Item,

  Other = -1,
};

class MovePattern {
  friend MoveObject;

public:
  // Sentinels in the commands' double arguments (constants rather than an enum: C++20 deprecates comparing an enum with
  // a floating-point value)
  static constexpr int NO_CHANGE = -0x1000000;
  static constexpr int TOPLAYER_CHANGE = 0x1000000;
  static constexpr int UNCAPPED = TOPLAYER_CHANGE;
  static constexpr int SET_ZERO = -1;

protected:
  MoveObject *target_;

  uint32_t frameWork_;

  double c_;
  double s_;
  double direction_;

  std::list<std::pair<int8_t, double>> listCommand_;

  StageController *_GetStageController() { return target_->GetStageController(); }

  Rc<MoveObject> _GetMoveObject(int id);
  void _RegisterShotDataID();

public:
  int shotDataId;

public:
  MovePattern(MoveObject *target);
  virtual ~MovePattern() = default;

  virtual MovePattern *Clone() const = 0;

  virtual void Activate(MovePattern *src) = 0;
  virtual void Move() = 0;

  virtual MovePatternType GetType() const { return MovePatternType::None; }

  void AddCommand(uint8_t command, double arg) { listCommand_.push_back({command, arg}); }

  void AddCommandChecked(uint8_t command, double arg) {
    if (arg != NO_CHANGE) listCommand_.push_back({command, arg});
  }

  void AddCommandChecked(uint8_t command, double argCheck, double arg) {
    if (argCheck != NO_CHANGE) listCommand_.push_back({command, arg});
  }

  virtual double GetSpeed() const = 0;

  virtual double GetDirectionAngle() const { return direction_; }

  virtual double GetSpeedX() const { return c_; }

  virtual double GetSpeedY() const { return s_; }
};

// Defined here, where MovePattern is complete: replacing the pattern destroys the old one
inline void MoveObject::SetPattern(Box<MovePattern> pattern) { pattern_ = MOVE(pattern); }
} // namespace danmakufu::stage
