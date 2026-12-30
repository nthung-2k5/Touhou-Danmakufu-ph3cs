#include "danmakufu/stage/Movement.hpp"

#include "danmakufu/script/ScriptObject.hpp"
#include "danmakufu/stage/MovePatterns.hpp"
#include "danmakufu/stage/shot/ShotObject.hpp"
#include "danmakufu/stage/StageController.hpp"
#include "danmakufu/stage/StageObject.hpp"

using namespace danmakufu;
using namespace danmakufu::stage;

//****************************************************************************
// MoveObject
//****************************************************************************
MoveObject::MoveObject(StageController *stageController)
    : StageObject(stageController), enableMovement(true), position({}), framePattern_(0), frameMove_(0) {}

void MoveObject::Copy(MoveObject *src) {
  // Copy object then re-parent target
  auto clonePattern = [this](const MovePattern *srcPattern) {
    auto cloned = srcPattern->Clone();

    // Take ownership of pointer
    auto pattern = Box<MovePattern>(cloned);
    pattern->target_ = this;

    return pattern;
  };

  position = src->position;

  pattern_ = clonePattern(src->pattern_.get());
  frameMove_ = src->frameMove_;
  framePattern_ = src->framePattern_;

  scheduledPatterns_.clear();
  for (auto &[frame, patterns] : src->scheduledPatterns_) {
    std::list<Box<MovePattern>> listPattern;

    for (auto &pattern : patterns) {
      listPattern.push_back(clonePattern(pattern.get()));
    }

    scheduledPatterns_[frame] = MOVE(listPattern);
  }
}

void MoveObject::_Move() {
  if (!enableMovement) return;
  ++frameMove_;

  if (scheduledPatterns_.size() > 0) {
    auto itr = scheduledPatterns_.begin();

    // Process all patterns scheduled to be executed this frame
    while (framePattern_ >= itr->first) {
      for (auto &pattern : itr->second) {
        AttachPattern(MOVE(pattern));
      }

      itr = scheduledPatterns_.erase(itr);
      if (scheduledPatterns_.size() == 0) break;
    }

    // If pattern somehow became null, set to Angle as fallback
    if (pattern_ == nullptr) pattern_.reset(new AnglePattern(this));
  }

  if (pattern_) pattern_->Move();

  ++framePattern_;
}

void MoveObject::AttachPattern(Box<MovePattern> pattern) {
  // Transfer movement from previous pattern
  pattern->Activate(pattern_.get());

  // Then set as the current pattern
  pattern_ = MOVE(pattern);
}

void MoveObject::AddPattern(uint32_t frameDelay, Box<MovePattern> pattern, bool mustSchedule) {
  if (frameDelay == 0 && !mustSchedule) {
    AttachPattern(MOVE(pattern));
  } else {
    uint32_t frame = frameDelay + framePattern_;
    scheduledPatterns_[frame].push_back(MOVE(pattern));
  }
}

double MoveObject::GetSpeed() { return pattern_ ? pattern_->GetSpeed() : 0; }

double MoveObject::GetDirectionAngle() { return pattern_ ? pattern_->GetDirectionAngle() : 0; }

void MoveObject::SetSpeed(double speed) {
  auto pattern = dynamic_cast<AnglePattern *>(pattern_.get());
  if (pattern == nullptr) {
    pattern = new AnglePattern(this);
    pattern_.reset(pattern);
  }

  pattern->speed = speed;
}

void MoveObject::SetDirectionAngle(double angle) {
  auto pattern = dynamic_cast<AnglePattern *>(pattern_.get());
  if (pattern == nullptr) {
    pattern = new AnglePattern(this);
    pattern_.reset(pattern);
  }

  pattern->SetDirectionAngle(angle);
}

void MoveObject::SetSpeedX(double speedX) {
  auto pattern = dynamic_cast<XYPattern *>(pattern_.get());
  if (pattern == nullptr) {
    pattern = new XYPattern(this);
    pattern_.reset(pattern);
  }

  pattern->SetSpeedX(speedX);
}

void MoveObject::SetSpeedY(double speedY) {
  auto pattern = dynamic_cast<XYPattern *>(pattern_.get());
  if (pattern == nullptr) {
    pattern = new XYPattern(this);
    pattern_.reset(pattern);
  }

  pattern->SetSpeedY(speedY);
}

//****************************************************************************
// MovePattern
//****************************************************************************
MovePattern::MovePattern(MoveObject *target)
    : target_(target), frameWork_(0), c_(0), s_(0), direction_(0), shotDataId(NO_CHANGE) {}

Rc<MoveObject> MovePattern::_GetMoveObject(int id) {
  if (id == script::ID_INVALID) return nullptr;

  Rc<script::ObjectBase> base = _GetStageController()->GetMainRenderObject(id);
  if (base == nullptr || base->IsDeleted()) return nullptr;

  return std::dynamic_pointer_cast<MoveObject>(base);
}

void MovePattern::_RegisterShotDataID() {
  if (target_ == nullptr || shotDataId == NO_CHANGE) return;

  if (auto objShot = dynamic_cast<ShotObject *>(target_)) {
    objShot->SetShotDataID(shotDataId);
  }
}
