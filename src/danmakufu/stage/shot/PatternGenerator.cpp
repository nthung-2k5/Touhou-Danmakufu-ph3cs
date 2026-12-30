#include "danmakufu/stage/shot/PatternGenerator.hpp"

#include "danmakufu/core/Types.hpp"
#include "danmakufu/graphics/Types.hpp"
#include "danmakufu/script/ScriptObject.hpp"
#include "danmakufu/stage/Player.hpp"
#include "danmakufu/stage/shot/CurveLaser.hpp"
#include "danmakufu/stage/shot/Laser.hpp"
#include "danmakufu/stage/shot/NormalShot.hpp"
#include "danmakufu/stage/shot/ShotManager.hpp"
#include "danmakufu/stage/shot/ShotObject.hpp"
#include "danmakufu/stage/StageController.hpp"
#include "danmakufu/stage/StageObject.hpp"
#include "danmakufu/utility/RandProvider.hpp"

#include <numbers>

using namespace danmakufu;
using namespace danmakufu::stage;

//****************************************************************************
// ShotPatternGenerator (ECL-style bullets firing)
//****************************************************************************
ShotPatternGenerator::ShotPatternGenerator(StageController *stageController)
    : StageObject(stageController) {
  typeObject_ = TypeObject::ShotPattern;

  idShotData_ = -1;
  typeOwner_ = ShotObject::OWNER_ENEMY;
  typePattern_ = PATTERN_TYPE_FAN;
  typeShot_ = TypeObject::Shot;
  iniBlendType_ = BlendMode::NONE;

  shotWay_ = 1U;
  shotStack_ = 1U;

  basePointX_ = BASEPOINT_RESET;
  basePointY_ = BASEPOINT_RESET;
  basePointOffsetX_ = 0;
  basePointOffsetY_ = 0;
  fireRadiusOffset_ = 0;

  speedBase_ = 1;
  speedArgument_ = 1;
  angleBase_ = 0;
  angleArgument_ = 0;

  delay_ = 0;
  // delayMove_ = false;

  laserWidth_ = 16;
  laserLength_ = 64;
}

void ShotPatternGenerator::Clone(script::ObjectBase *_src) {
  script::ObjectBase::Clone(_src);

  auto src = (ShotPatternGenerator *)_src;

  parent_ = src->parent_;

  idShotData_ = src->idShotData_;
  typeOwner_ = src->typeOwner_;
  typeShot_ = src->typeShot_;
  typePattern_ = src->typePattern_;
  iniBlendType_ = src->iniBlendType_;

  shotWay_ = src->shotWay_;
  shotStack_ = src->shotStack_;

  basePointX_ = src->basePointX_;
  basePointY_ = src->basePointY_;
  basePointOffsetX_ = src->basePointOffsetX_;
  basePointOffsetY_ = src->basePointOffsetY_;
  fireRadiusOffset_ = src->fireRadiusOffset_;

  speedBase_ = src->speedBase_;
  speedArgument_ = src->speedArgument_;
  angleBase_ = src->angleBase_;
  angleArgument_ = src->angleArgument_;

  delay_ = src->delay_;
  // delayMove_ = src->delayMove_;

  laserWidth_ = src->laserWidth_;
  laserLength_ = src->laserLength_;

  listTransformation_ = src->listTransformation_;
}

void ShotPatternGenerator::SetTransformation(size_t off, ShotPatternTransform &entry) {
  if (off >= listTransformation_.size()) listTransformation_.resize(off + 1);
  listTransformation_[off] = entry;
}

void ShotPatternGenerator::FireSet(void *scriptData, StageController *controller,
                                            Vec<int> *idVector) {
  if (idVector) idVector->clear();

  // scriptData is unused: shots register straight into the stage's object manager.
  (void)scriptData;

  Rc<PlayerObject> objPlayer = controller->GetPlayerObject();
  auto objManager = controller->GetMainObjectManager();
  ShotManager *shotManager = controller->GetShotManager();

  Rc<RandProvider> randGenerator = controller->GetStageInformation()->GetRandProvider();

  if (idShotData_ < 0) return;
  if (shotWay_ == 0U || shotStack_ == 0U) return;

  float basePosX = basePointX_;
  float basePosY = basePointY_;
  if (auto parent = parent_.lock()) {
    if (basePointX_ == BASEPOINT_RESET) basePosX = static_cast<float>(parent->position[0]);
    if (basePointY_ == BASEPOINT_RESET) basePosY = static_cast<float>(parent->position[1]);
  }
  basePosX += basePointOffsetX_;
  basePosY += basePointOffsetY_;

  std::list<ShotPatternTransform> transformAsList;
  for (ShotPatternTransform &iTransform : listTransformation_)
    transformAsList.push_back(iTransform);

  auto CreateShot = [&](float _x, float _y, double _ss, double _sa) -> bool {
    if (shotManager->GetShotCountAll() >= ShotManager::SHOT_MAX) return false;

    Rc<ShotObject> objShot;
    switch (typeShot_) {
    case TypeObject::Shot: {
      Rc<NormalShotObject> ptrShot(new NormalShotObject(controller));
      objShot = ptrShot;
      break;
    }
    case TypeObject::LooseLaser: {
      Rc<LooseLaserObject> ptrShot(new LooseLaserObject(controller));
      ptrShot->SetLength(laserLength_);
      ptrShot->SetRenderWidth(laserWidth_);
      objShot = ptrShot;
      break;
    }
    case TypeObject::StraightLaser: {
      Rc<StraightLaserObject> ptrShot(new StraightLaserObject(controller));
      ptrShot->SetLength(laserLength_);
      ptrShot->SetRenderWidth(laserWidth_);
      objShot = ptrShot;
      break;
    }
    case TypeObject::CurveLaser: {
      Rc<CurveLaserObject> ptrShot(new CurveLaserObject(controller));
      ptrShot->SetLength(laserLength_);
      ptrShot->SetRenderWidth(laserWidth_);
      objShot = ptrShot;
      break;
    }
    default:
      break;
    }

    if (objShot == nullptr) return false;

    objShot->SetX(_x);
    objShot->SetY(_y);
    objShot->SetSpeed(_ss);
    objShot->SetDirectionAngle(_sa);
    objShot->SetShotDataID(idShotData_);
    objShot->SetDelay(delay_);
    objShot->SetOwnerType(typeOwner_);

    objShot->SetTransformList(transformAsList);

    objShot->SetBlendType(iniBlendType_);
    // objShot->SetEnableDelayMotion(delayMove_);

    const int idRes = objManager->AddObject(objShot);
    if (idRes < 0) return false;

    shotManager->AddShot(objShot);

    if (idVector) idVector->push_back(idRes);
    return true;
  };

  {
    switch (typePattern_) {
    case PATTERN_TYPE_FAN:
    case PATTERN_TYPE_FAN_AIMED: {
      double ini_angle = angleBase_;
      if (objPlayer != nullptr && typePattern_ == PATTERN_TYPE_FAN_AIMED)
        ini_angle += atan2(objPlayer->GetY() - basePosY, objPlayer->GetX() - basePosX);
      double ang_off_way = (double)(shotWay_ / 2) - (shotWay_ % 2 == 0 ? 0.5 : 0.0);

      for (size_t iWay = 0; iWay < shotWay_; ++iWay) {
        double sa = ini_angle + (iWay - ang_off_way) * angleArgument_;
        double r_fac[2] = {cos(sa), sin(sa)};

        for (size_t iStack = 0; iStack < shotStack_; ++iStack) {
          double ss = speedBase_;
          if (shotStack_ > 1) ss += (speedArgument_ - speedBase_) * (iStack / ((double)shotStack_ - 1));

          float sx = static_cast<float>(basePosX + fireRadiusOffset_ * r_fac[0]);
          float sy = static_cast<float>(basePosY + fireRadiusOffset_ * r_fac[1]);

          CreateShot(sx, sy, ss, sa);
        }
      }
      break;
    }
    case PATTERN_TYPE_RING:
    case PATTERN_TYPE_RING_AIMED: {
      double ini_angle = angleBase_;
      if (objPlayer != nullptr && typePattern_ == PATTERN_TYPE_RING_AIMED)
        ini_angle += atan2(objPlayer->GetY() - basePosY, objPlayer->GetX() - basePosX);

      for (size_t iWay = 0; iWay < shotWay_; ++iWay) {
        double sa_b = ini_angle + ((2.0 * std::numbers::pi) / (double)shotWay_) * iWay;

        for (size_t iStack = 0; iStack < shotStack_; ++iStack) {
          double ss = speedBase_;
          if (shotStack_ > 1) ss += (speedArgument_ - speedBase_) * (iStack / ((double)shotStack_ - 1));

          double sa = sa_b + iStack * angleArgument_;
          float sx = static_cast<float>(basePosX + fireRadiusOffset_ * cos(sa));
          float sy = static_cast<float>(basePosY + fireRadiusOffset_ * sin(sa));

          CreateShot(sx, sy, ss, sa);
        }
      }
      break;
    }
    case PATTERN_TYPE_ARROW:
    case PATTERN_TYPE_ARROW_AIMED: {
      double ini_angle = angleBase_;
      if (objPlayer != nullptr && typePattern_ == PATTERN_TYPE_ARROW_AIMED)
        ini_angle += atan2(objPlayer->GetY() - basePosY, objPlayer->GetX() - basePosX);
      size_t stk_cen = shotStack_ / 2;

      for (size_t iStack = 0U; iStack < shotStack_; ++iStack) {
        double ss = speedBase_;
        if (shotStack_ > 1) {
          if (shotStack_ % 2 == 0) {
            if (shotStack_ > 2) {
              double tmp = static_cast<double>((iStack < stk_cen) ? (stk_cen - iStack - 1) : (iStack - stk_cen));
              ss = speedBase_ + (speedArgument_ - speedBase_) * (tmp / (stk_cen - 1));
            }
          } else {
            double tmp = std::abs((double)iStack - stk_cen);
            ss = speedBase_ + (speedArgument_ - speedBase_) * (tmp / std::max<size_t>(1U, stk_cen - 1));
          }
        }

        for (size_t iWay = 0; iWay < shotWay_; ++iWay) {
          double sa = ini_angle + ((2.0 * std::numbers::pi) / (double)shotWay_) * iWay;
          if (shotStack_ > 1) {
            sa += (double)((shotStack_ % 2 == 0) ? ((double)iStack - (stk_cen - 0.5)) : ((double)iStack - stk_cen)) *
                  angleArgument_;
          }

          float sx = static_cast<float>(basePosX + fireRadiusOffset_ * cos(sa));
          float sy = static_cast<float>(basePosY + fireRadiusOffset_ * sin(sa));

          CreateShot(sx, sy, ss, sa);
        }
      }
      break;
    }
    case PATTERN_TYPE_POLYGON:
    case PATTERN_TYPE_POLYGON_AIMED: {
      double ini_angle = angleBase_;
      if (objPlayer != nullptr && typePattern_ == PATTERN_TYPE_POLYGON_AIMED)
        ini_angle += atan2(objPlayer->GetY() - basePosY, objPlayer->GetX() - basePosX);

      size_t numEdges = shotWay_;
      size_t numShotPerEdge = shotStack_;
      int edgeSkip = static_cast<int>(std::round(Math::RadianToDegree(angleArgument_)));

      double r_fac[2] = {cos(ini_angle), sin(ini_angle)};

      for (size_t iEdge = 0; iEdge < numEdges; ++iEdge) {
        double from_ang = ((2.0 * std::numbers::pi) / numEdges) * (double)iEdge;
        double to_ang = ((2.0 * std::numbers::pi) / numEdges) * (double)((int)iEdge + edgeSkip);
        double from_pos[2] = {cos(from_ang), sin(from_ang)};
        double to_pos[2] = {cos(to_ang), sin(to_ang)};

        for (size_t iShot = 0; iShot < numShotPerEdge; ++iShot) {
          // Will always be just a little short of a full 1, intentional.
          double rate = iShot / (double)numShotPerEdge;

          double _sx_b = Math::Lerp::Linear(from_pos[0], to_pos[0], rate);
          double _sy_b = Math::Lerp::Linear(from_pos[1], to_pos[1], rate);
          double _sx = _sx_b * r_fac[0] + _sy_b * r_fac[1];
          double _sy = _sx_b * r_fac[1] - _sy_b * r_fac[0];
          float sx = static_cast<float>(basePosX + fireRadiusOffset_ * _sx);
          float sy = static_cast<float>(basePosY + fireRadiusOffset_ * _sy);

          double sa = atan2(_sy, _sx);
          double ss = hypot(_sx, _sy) * speedBase_;

          CreateShot(sx, sy, ss, sa);
        }
      }
      break;
    }
    case PATTERN_TYPE_ELLIPSE:
    case PATTERN_TYPE_ELLIPSE_AIMED: {
      double el_pointing_angle = angleBase_;
      if (objPlayer != nullptr && typePattern_ == PATTERN_TYPE_ELLIPSE_AIMED)
        el_pointing_angle += atan2(objPlayer->GetY() - basePosY, objPlayer->GetX() - basePosX);

      double r_eccentricity = speedArgument_ / speedBase_;

      for (size_t iWay = 0; iWay < shotWay_; ++iWay) {
        double angle_cur = (2.0 * std::numbers::pi) / (double)shotWay_ * iWay + angleArgument_;

        double rpos[2] = {1 * cos(angle_cur), r_eccentricity * sin(angle_cur)};
        Math::Rotate2D(rpos, el_pointing_angle, 0, 0);

        double sa = atan2(rpos[1], rpos[0]);
        double ss = hypot(rpos[0], rpos[1]) * speedBase_;
        float sx = static_cast<float>(basePosX + fireRadiusOffset_ * rpos[0]);
        float sy = static_cast<float>(basePosY + fireRadiusOffset_ * rpos[1]);

        CreateShot(sx, sy, ss, sa);
      }
      break;
    }
    case PATTERN_TYPE_SCATTER_ANGLE:
    case PATTERN_TYPE_SCATTER_SPEED:
    case PATTERN_TYPE_SCATTER: {
      double ini_angle = angleBase_;

      for (size_t iWay = 0; iWay < shotWay_; ++iWay) {
        for (size_t iStack = 0; iStack < shotStack_; ++iStack) {
          double ss = speedBase_ +
                      (speedArgument_ - speedBase_) * ((shotStack_ > 1 && typePattern_ == PATTERN_TYPE_SCATTER_ANGLE)
                                                           ? (iStack / ((double)shotStack_ - 1))
                                                           : randGenerator->getReal());

          double sa = ini_angle + ((typePattern_ == PATTERN_TYPE_SCATTER_SPEED)
                                       ? ((2.0 * std::numbers::pi) / (double)shotWay_ * iWay) + angleArgument_ * iStack
                                       : randGenerator->getReal(-angleArgument_, angleArgument_));

          float sx = static_cast<float>(basePosX + fireRadiusOffset_ * cos(sa));
          float sy = static_cast<float>(basePosY + fireRadiusOffset_ * sin(sa));

          CreateShot(sx, sy, ss, sa);
        }
      }
      break;
    }
    case PATTERN_TYPE_LINE:
    case PATTERN_TYPE_LINE_AIMED: {
      double ini_angle = angleBase_;
      double angle_off = angleArgument_ / 2;
      if (objPlayer != nullptr && typePattern_ == PATTERN_TYPE_LINE_AIMED)
        ini_angle += atan2(objPlayer->GetY() - basePosY, objPlayer->GetX() - basePosX);

      double from_ang = ini_angle + angle_off;
      double to_ang = ini_angle - angle_off;

      double from_pos[2] = {cos(from_ang), sin(from_ang)};
      double to_pos[2] = {cos(to_ang), sin(to_ang)};

      for (size_t iWay = 0U; iWay < shotWay_; ++iWay) {
        // Will always be just a little short of a full 1, intentional.
        double rate = shotWay_ > 1 ? (iWay / ((double)shotWay_ - 1)) : 0.5;

        double _sx = Math::Lerp::Linear(from_pos[0], to_pos[0], rate);
        double _sy = Math::Lerp::Linear(from_pos[1], to_pos[1], rate);
        float sx = static_cast<float>(basePosX + fireRadiusOffset_ * _sx);
        float sy = static_cast<float>(basePosY + fireRadiusOffset_ * _sy);

        double sa = atan2(_sy, _sx);
        double _ss = hypot(_sx, _sy);

        for (size_t iStack = 0; iStack < shotStack_; ++iStack) {
          double ss = speedBase_;
          if (shotStack_ > 1) ss += (speedArgument_ - speedBase_) * (iStack / ((double)shotStack_ - 1));

          CreateShot(sx, sy, ss * _ss, sa);
        }
      }
      break;
    }
    case PATTERN_TYPE_ROSE:
    case PATTERN_TYPE_ROSE_AIMED: {
      double ini_angle = angleBase_;
      if (objPlayer != nullptr && typePattern_ == PATTERN_TYPE_ROSE_AIMED)
        ini_angle += atan2(objPlayer->GetY() - basePosY, objPlayer->GetX() - basePosX);

      size_t numPetal = shotWay_;
      size_t numShotPerPetal = shotStack_;
      int petalSkip = static_cast<int>(std::round(Math::RadianToDegree(angleArgument_)));

      double petalGap = (2.0 * std::numbers::pi) / numPetal;
      double angGap = ((2.0 * std::numbers::pi) / (numPetal * numShotPerPetal) * petalSkip);

      for (size_t iStack = 0; iStack < numShotPerPetal; ++iStack) {
        double ss = speedBase_ + (speedArgument_ - speedBase_) * sin(std::numbers::pi / numShotPerPetal * iStack);

        for (size_t iShot = 0; iShot < numPetal; ++iShot) {
          double sa = ini_angle + iShot * petalGap + iStack * angGap;
          float sx = static_cast<float>(basePosX + fireRadiusOffset_ * cos(sa));
          float sy = static_cast<float>(basePosY + fireRadiusOffset_ * sin(sa));

          CreateShot(sx, sy, ss, sa);
        }
      }
      break;
    }
    }
  }
}
