#include "danmakufu/stage/shot/ShotObject.hpp"

#include "danmakufu/core/Math.hpp"
#include "danmakufu/core/Types.hpp"
#include "danmakufu/Engine.hpp"
#include "danmakufu/geometry/Intersect.hpp"
#include "danmakufu/graphics/ArgbColor.hpp"
#include "danmakufu/graphics/FrameRenderer.hpp"
#include "danmakufu/graphics/RenderLayer.hpp"
#include "danmakufu/graphics/RenderObject.hpp"
#include "danmakufu/graphics/Texture.hpp"
#include "danmakufu/script/ColorMath.hpp"
#include "danmakufu/script/ScriptObject.hpp"
#include "danmakufu/stage/Enemy.hpp"
#include "danmakufu/stage/Events.hpp"
#include "danmakufu/stage/Intersection.hpp"
#include "danmakufu/stage/item/ItemManager.hpp"
#include "danmakufu/stage/Movement.hpp"
#include "danmakufu/stage/MovePatterns.hpp"
#include "danmakufu/stage/Player.hpp"
#include "danmakufu/stage/ProgramRunner.hpp"
#include "danmakufu/stage/shot/NormalShot.hpp"
#include "danmakufu/stage/shot/ShotData.hpp"
#include "danmakufu/stage/shot/ShotManager.hpp"
#include "danmakufu/stage/StageController.hpp"

#include <numbers>

using namespace danmakufu;
using namespace danmakufu::stage;

//****************************************************************************
// ShotObject
//****************************************************************************
ShotObject::ShotObject(StageController *stageController) : MoveObject(stageController) {
  frameWork_ = 0;
  position = {};
  idShotData_ = 0;
  SetBlendType(BlendMode::NONE);

  bRequestedPlayerDeleteEvent_ = false;
  damage_ = 1;
  life_ = 1;

  bAutoDelete_ = true;
  bEraseShot_ = false;
  bSpellFactor_ = false;
  bSpellResist_ = false;

  color_ = argb(255, 255, 255, 255);

  frameGrazeInvalid_ = 0;
  frameGrazeInvalidStart_ = -1;

  bPenetrateShot_ = true;
  frameEnemyHitInvalid_ = 0;

  frameFadeDelete_ = -1;
  frameAutoDelete_ = INT_MAX;
  typeAutoDelete_ = ShotManager::TO_TYPE_FADE;

  typeOwner_ = OWNER_ENEMY;

  bUserIntersectionMode_ = false;
  bIntersectionEnable_ = true;
  bChangeItemEnable_ = true;

  bEnableMotionDelay_ = false;
  bRoundingPosition_ = false;
  roundingAngle_ = 0;

  hitboxScale_ = vec2(1.0f, 1.0f);

  timerTransform_ = 0;
  timerTransformNext_ = 0;

  SetRenderLayer(RenderLayer::World);
  SetRenderSubLayer(stageController_->GetStageInformation()->GetShotObjectSubLayer());
}

ShotObject::~ShotObject() {}

void ShotObject::SetProgram(Box<danmakufu::stage::ProgramBinding> program) { program_ = MOVE(program); }

void ShotObject::NotifyGrazed() {
  if (program_) program_->grazed = true;
}

void ShotObject::Clone(script::ObjectBase *_src) {
  script::ShaderObject::Clone(_src);

  auto src = (ShotObject *)_src;
  MoveObject::Copy((MoveObject *)src);
  IntersectionObject::Copy((IntersectionObject *)src);

  frameWork_ = src->frameWork_;
  idShotData_ = src->idShotData_;
  typeOwner_ = src->typeOwner_;

  move_ = src->move_;
  lastAngle_ = src->lastAngle_;

  hitboxScale_ = src->hitboxScale_;
  delay_ = src->delay_;

  frameGrazeInvalid_ = src->frameGrazeInvalid_;
  frameGrazeInvalidStart_ = src->frameGrazeInvalidStart_;
  frameFadeDelete_ = src->frameFadeDelete_;
  bPenetrateShot_ = src->bPenetrateShot_;

  renderTarget_ = src->renderTarget_;

  frameEnemyHitInvalid_ = src->frameEnemyHitInvalid_;
  mapEnemyHitCooldown_ = src->mapEnemyHitCooldown_;

  bRequestedPlayerDeleteEvent_ = src->bRequestedPlayerDeleteEvent_;
  damage_ = src->damage_;
  life_ = src->life_;

  bAutoDelete_ = src->bAutoDelete_;
  bEraseShot_ = src->bEraseShot_;
  bSpellFactor_ = src->bSpellFactor_;
  bSpellResist_ = src->bSpellResist_;
  frameAutoDelete_ = src->frameAutoDelete_;
  typeAutoDelete_ = src->typeAutoDelete_;

  listIntersectionTarget_ = src->listIntersectionTarget_;
  bUserIntersectionMode_ = src->bUserIntersectionMode_;
  bIntersectionEnable_ = src->bIntersectionEnable_;
  bChangeItemEnable_ = src->bChangeItemEnable_;

  bEnableMotionDelay_ = src->bEnableMotionDelay_;
  bRoundingPosition_ = src->bRoundingPosition_;
  roundingAngle_ = src->roundingAngle_;

  listTransformationShotAct_ = src->listTransformationShotAct_;
  timerTransform_ = src->timerTransform_;
  timerTransformNext_ = src->timerTransformNext_;
}

void ShotObject::SetOwnObjectReference() {
  auto ptr = std::dynamic_pointer_cast<ShotObject>(stageController_->GetMainRenderObject(idObject_));
  pOwnReference_ = ptr;
}

void ShotObject::Work() {}

void ShotObject::_Move() {
  if (delay_.time == 0 || bEnableMotionDelay_) MoveObject::_Move();

  SetX(static_cast<float>(position[0]));
  SetY(static_cast<float>(position[1]));
}

void ShotObject::_DeleteInLife() {
  if (IsDeleted() || life_ > 0) return;

  _SendDeleteEvent(TypeDelete::Immediate);
  _RequestPlayerDeleteEvent(script::ID_INVALID);

  auto objectManager = stageController_->GetMainObjectManager();
  objectManager->DeleteObject(this);
}

// Tells the stage's scripts that a shot of the player ended (only once per shot).
void ShotObject::_RequestPlayerDeleteEvent(int hitObjectID) {
  if (bRequestedPlayerDeleteEvent_) return;
  bRequestedPlayerDeleteEvent_ = true;

  if (typeOwner_ != ShotObject::OWNER_PLAYER) return;

  stageController_->GetEvents().push(Event{
    .type = EventType::PlayerShotDeleted,
    .hitType = stageController_->GetEventObjectType(hitObjectID),
    .objectId = idObject_,
    .a = GetShotDataID(),
    .b = hitObjectID,
    .x = static_cast<float>(position[0]),
    .y = static_cast<float>(position[1]),
  });
}

// Queues the removal of an enemy shot at (x, y), and drops the default bonus item there when the shot turns into items
// (laser shots call this once per item position along their length).
void ShotObject::_NotifyShotDeleted(TypeDelete type, double x, double y, bool bMakeItem) {
  stageController_->GetEvents().push(Event{
    .type = ShotManager::_TypeDeleteToEventType(type),
    .objectId = idObject_,
    .a = GetShotDataID(),
    .x = static_cast<float>(x),
    .y = static_cast<float>(y),
  });

  if (bMakeItem && type == TypeDelete::Item) stageController_->GetItemManager()->DropBonusItem(x, y);
}

void ShotObject::_DeleteInAutoClip() {
  if (IsDeleted() || !IsAutoDelete()) return;

  irect *const rcStgFrame = stageController_->GetStageInformation()->GetStgFrameRect();
  irect *const rcClipBase = stageController_->GetShotManager()->GetShotDeleteClip();
  irect rcDeleteClip = script::ColorMath::ComputeAutoDeleteClip(*rcStgFrame, *rcClipBase);

  const bool outside = !rcDeleteClip.contains(ivec2{static_cast<int>(position[0]), static_cast<int>(position[1])});
  if (_LeaveByProgram(outside) || !outside) return;
  auto objectManager = stageController_->GetMainObjectManager();
  objectManager->DeleteObject(this);
}

bool ShotObject::_LeaveByProgram(const bool outside) {
  if (!program_ || program_->controlled) return false;
  if (!outside) {
    program_->outside = false;
    return false;
  }
  // A program with a leave() hook decides after collision (ProgramRunner::afterCollision), once per exit
  if (!program_->hasLeave) return false;
  if (!program_->outside) program_->leaving = true;
  return true;
}

void ShotObject::_DeleteInFadeDelete() {
  if (IsDeleted()) return;
  if (frameFadeDelete_ == 0) {
    _SendDeleteEvent(TypeDelete::Fade);

    auto objectManager = stageController_->GetMainObjectManager();
    objectManager->DeleteObject(this);
  }
}

void ShotObject::_DeleteInAutoDeleteFrame() {
  if (IsDeleted() || delay_.time > 0) return;

  if (frameAutoDelete_ <= 0) {
    switch (typeAutoDelete_) {
    case ShotManager::TO_TYPE_IMMEDIATE:
      DeleteImmediate();
      break;
    case ShotManager::TO_TYPE_FADE:
      SetFadeDelete();
      break;
    case ShotManager::TO_TYPE_ITEM:
      ConvertToItem();
      break;
    }
  } else
    --frameAutoDelete_;
}

void ShotObject::_CommonWorkTask() {
  if (enableMovement) {
    ++frameWork_;
    if (frameFadeDelete_ >= 0) --frameFadeDelete_;
    _DeleteInLife();
    _DeleteInAutoClip();
    _DeleteInAutoDeleteFrame();
    _DeleteInFadeDelete();
  }
  --frameGrazeInvalid_;

  //----------------------------------------------------------

  for (auto itr = mapEnemyHitCooldown_.begin(); itr != mapEnemyHitCooldown_.end();) {
    auto enemy = itr->first.lock();
    if (!enemy || enemy->IsDeleted() || (--(itr->second) == 0))
      itr = mapEnemyHitCooldown_.erase(itr);
    else
      ++itr;
  }
}

bool ShotObject::CheckEnemyHitCooldownExists(std::weak_ptr<EnemyObject> obj) {
  if (mapEnemyHitCooldown_.empty()) return false;
  return mapEnemyHitCooldown_.find(obj) != mapEnemyHitCooldown_.end();
}

void ShotObject::AddEnemyHitCooldown(std::weak_ptr<EnemyObject> obj, uint32_t time) {
  if (!obj.expired()) {
    mapEnemyHitCooldown_[obj] = time;
  }
}

void ShotObject::Intersect(IntersectionTarget *ownTarget, IntersectionTarget *otherTarget) {
  std::weak_ptr<IntersectionObject> obj = otherTarget->GetObject();

  IntersectionTarget::Type otherType = otherTarget->GetTargetType();
  switch (otherType) {
  case IntersectionTarget::TYPE_PLAYER: {
    if (frameGrazeInvalid_ <= 0) frameGrazeInvalid_ = frameGrazeInvalidStart_ > 0 ? frameGrazeInvalidStart_ : INT_MAX;
    break;
  }
  case IntersectionTarget::TYPE_PLAYER_SHOT: {
    if (auto _obj = obj.lock()) {
      if (ShotObject *shot = dynamic_cast<ShotObject *>(_obj.get())) {
        bool bEraseShot = shot->IsEraseShot();
        if (bEraseShot && !bSpellResist_) ConvertToItem();
      }
    }
    break;
  }
  case IntersectionTarget::TYPE_PLAYER_SPELL: {
    if (auto _obj = obj.lock()) {
      if (PlayerSpellObject *spell = dynamic_cast<PlayerSpellObject *>(_obj.get())) {
        bool bEraseShot = spell->IsEraseShot();
        if (bEraseShot && !bSpellResist_) ConvertToItem();
      }
    }
    break;
  }
  case IntersectionTarget::TYPE_ENEMY: {
    stageController_->GetStageInformation()->AddPlayerShotHit();
    ++hitCount_;
    // A shot that resists spells (SetSpellResist) still spends its penetration on an enemy: only bombs cannot clear it. A shot does not
    // spend any on an enemy it has a hit cooldown with.
    if (!CheckEnemyHitCooldownExists(
            std::weak_ptr<EnemyObject>(std::dynamic_pointer_cast<EnemyObject>(obj.lock())))) {
      const bool alive = life_ > 0;
      --life_;
      if (alive && life_ <= 0 && typeOwner_ == OWNER_PLAYER && HasOwnShapes()) staleHit_ = true;
    }
    break;
  }
  case IntersectionTarget::TYPE_ENEMY_SHOT: {
    if (!bSpellResist_ && bPenetrateShot_) --life_;
    break;
  }
  }

  if (life_ == 0) {
    auto _obj = obj.lock();
    _RequestPlayerDeleteEvent(_obj ? _obj->GetDxScriptObjectID() : script::ID_INVALID);
  }
}

ShotData *ShotObject::_GetShotData(int id) {
  ShotManager *shotManager = stageController_->GetShotManager();
  ShotDataList *dataList =
      (typeOwner_ == OWNER_PLAYER) ? shotManager->GetPlayerShotDataList() : shotManager->GetEnemyShotDataList();
  return dataList ? dataList->GetData(id) : nullptr;
}

void ShotObject::SetAlpha(int alpha) {
  color_ = (color_ & 0x00ffffff) | (static_cast<ArgbColor>(script::ColorMath::ClampColorByte(static_cast<float>(alpha))) << 24);
}

void ShotObject::SetColor(int r, int g, int b) {
  color_ = (color_ & 0xff000000) | (static_cast<ArgbColor>(script::ColorMath::ClampColorByte(static_cast<float>(r))) << 16) |
           (static_cast<ArgbColor>(script::ColorMath::ClampColorByte(static_cast<float>(g))) << 8) | static_cast<ArgbColor>(script::ColorMath::ClampColorByte(static_cast<float>(b)));
}

void ShotObject::ConvertToItem() {
  if (IsDeleted()) return;

  _SendDeleteEvent(bChangeItemEnable_ ? TypeDelete::Item : TypeDelete::Immediate);

  auto objectManager = stageController_->GetMainObjectManager();
  objectManager->DeleteObject(this);
}

void ShotObject::DeleteImmediate() {
  if (IsDeleted()) return;

  _SendDeleteEvent(TypeDelete::Immediate);

  auto objectManager = stageController_->GetMainObjectManager();
  objectManager->DeleteObject(this);
}

void ShotObject::_ProcessTransformAct() {
  if (listTransformationShotAct_.size() == 0) return;

  if (timerTransform_ == 0) {
    timerTransform_ = delay_.time;
  }

  while (timerTransform_ == frameWork_ && listTransformationShotAct_.size() > 0) {
    auto &[act, param] = listTransformationShotAct_.front();

    switch (act) {
    case ShotPatternTransform::TRANSFORM_WAIT:
      timerTransform_ += std::max((int)param[0], 0);
      break;
    case ShotPatternTransform::TRANSFORM_ADD_SPEED_ANGLE: {
      int duration = static_cast<int>(param[0]);
      int delay = static_cast<int>(param[1]);
      double accel = param[2];
      double agvel = param[3];

      {
        auto pattern = std::make_unique<AnglePattern>(this);

        pattern->AddCommand(AnglePattern::SET_ACCEL, accel);
        pattern->AddCommand(AnglePattern::SET_AGVEL, Math::DegreeToRadian(agvel));
        pattern->AddCommand(AnglePattern::SET_SPMAX2, accel * duration);

        AddPattern(delay, MOVE(pattern), true);
      }
      {
        auto pattern = std::make_unique<AnglePattern>(this);

        pattern->AddCommand(AnglePattern::SET_ACCEL, 0);
        pattern->AddCommand(AnglePattern::SET_AGVEL, 0);

        AddPattern(delay + duration, MOVE(pattern), true);
      }
      break;
    }
    case ShotPatternTransform::TRANSFORM_ANGULAR_MOVE: {
      int duration = static_cast<int>(param[0]);
      double agvel = param[1];
      double spin = param[2];

      if (auto shot = dynamic_cast<NormalShotObject *>(this)) shot->angularVelocity_ = Math::DegreeToRadian(spin);

      {
        auto pattern = std::make_unique<AnglePattern>(this);

        pattern->AddCommand(AnglePattern::SET_AGVEL, Math::DegreeToRadian(agvel));

        AddPattern(0, MOVE(pattern), true);
      }
      {
        auto pattern = std::make_unique<AnglePattern>(this);

        pattern->AddCommand(AnglePattern::SET_AGVEL, 0);

        AddPattern(duration, MOVE(pattern), true);
      }

      break;
    }
    case ShotPatternTransform::TRANSFORM_N_DECEL_CHANGE: {
      int timer = static_cast<int>(param[0]);
      int countRep = static_cast<int>(param[1]);
      int typeChange = static_cast<int>(param[2]);
      double changeSpeed = param[3];
      double changeAngle = param[4];

      timerTransform_ += timer * countRep;

      for (int framePattern = 0; countRep > 0; --countRep, framePattern += timer) {
        double nowSpeed = GetSpeed();

        {
          auto pattern = std::make_unique<AnglePattern>(this);

          pattern->AddCommand(AnglePattern::SET_SPEED, nowSpeed);
          pattern->AddCommand(AnglePattern::SET_ACCEL, -nowSpeed / timer);
          pattern->AddCommand(AnglePattern::SET_SPMAX, 0);

          AddPattern(framePattern, MOVE(pattern), true);
        }

        {
          Box<AnglePattern> pattern(new AnglePattern(this));

          pattern->AddCommand(AnglePattern::SET_SPEED, changeSpeed);
          pattern->AddCommand(AnglePattern::SET_ACCEL, 0);
          pattern->AddCommand(AnglePattern::SET_SPMAX, 0);

          double angleArgument = Math::NormalizeAngleRad(Math::DegreeToRadian(changeAngle));
          switch (typeChange) {
          case 0:
            pattern->AddCommand(AnglePattern::SET_ANGLE, angleArgument);
            break;
          case 1:
            pattern->AddCommand(AnglePattern::ADD_ANGLE, angleArgument);
            break;
          case 2: {
            if (auto objPlayer = stageController_->GetPlayerObject()) pattern->SetRelativeObject(objPlayer);

            auto rand = stageController_->GetStageInformation()->GetRandProvider();

            pattern->AddCommand(AnglePattern::SET_ANGLE, rand->getReal(-angleArgument, angleArgument));

            break;
          }
          case 3: {
            if (auto objPlayer = stageController_->GetPlayerObject()) pattern->SetRelativeObject(objPlayer);

            pattern->AddCommand(AnglePattern::SET_ANGLE, angleArgument);

            break;
          }
          case 4: {
            auto rand = stageController_->GetStageInformation()->GetRandProvider();

            pattern->AddCommand(AnglePattern::SET_ANGLE, rand->getReal(0, (2.0 * std::numbers::pi)));

            break;
          }
          default:
            // pattern->SetDirectionAngle(MovePattern::NO_CHANGE);
            break;
          }

          AddPattern(framePattern + timer, MOVE(pattern), true);
        }
      }

      break;
    }
    case ShotPatternTransform::TRANSFORM_GRAPHIC_CHANGE: {
      idShotData_ = static_cast<int>(param[0]);
      break;
    }
    case ShotPatternTransform::TRANSFORM_BLEND_CHANGE: {
      SetBlendType((BlendMode)param[0]);
      break;
    }
    case ShotPatternTransform::TRANSFORM_TO_SPEED_ANGLE: {
      int duration = static_cast<int>(param[0]);
      double targetSpeed = param[1];
      double targetAngle = param[2];

      double nowSpeed = GetSpeed();
      double nowAngle = GetDirectionAngle();

      if (targetAngle == MovePattern::TOPLAYER_CHANGE) {
        if (auto objPlayer = stageController_->GetPlayerObject()) {
          targetAngle = atan2(objPlayer->GetY() - position[1], objPlayer->GetX() - position[0]);
        }
      } else if (targetAngle == MovePattern::NO_CHANGE) {
        targetAngle = nowAngle;
      } else {
        targetAngle = Math::DegreeToRadian(targetAngle);
      }

      {
        auto pattern = std::make_unique<AnglePattern>(this);

        if (targetSpeed != MovePattern::NO_CHANGE) {
          pattern->AddCommand(AnglePattern::SET_ACCEL, (targetSpeed - nowSpeed) / duration);
          pattern->AddCommand(AnglePattern::SET_SPMAX, targetSpeed);
        }
        pattern->AddCommand(AnglePattern::SET_AGVEL,
                            Math::AngleDifferenceRad(nowAngle, targetAngle) / duration);

        AddPattern(0, MOVE(pattern), true);
      }
      {
        auto pattern = std::make_unique<AnglePattern>(this);

        pattern->AddCommand(AnglePattern::SET_ACCEL, 0);
        pattern->AddCommand(AnglePattern::SET_AGVEL, 0);

        AddPattern(duration, MOVE(pattern), true);
      }

      break;
    }
    case ShotPatternTransform::TRANSFORM_ADDPATTERN_A1: {
      int time = static_cast<int>(param[0]);

      double speed = param[1];
      double angle = param[2];

      auto pattern = std::make_unique<AnglePattern>(this);
      pattern->AddCommand(AnglePattern::SET_ZERO, 0);

      pattern->AddCommandChecked(AnglePattern::SET_SPEED, speed);
      pattern->AddCommandChecked(AnglePattern::SET_ANGLE, angle, Math::DegreeToRadian(angle));

      AddPattern(time, MOVE(pattern), true);
      break;
    }
    case ShotPatternTransform::TRANSFORM_ADDPATTERN_A2: {
      int time = static_cast<int>(param[0]);

      double speed = param[1];
      double angle = param[2];

      double accel = param[3];
      double maxsp = param[4];
      double agvel = param[5];

      int shotID = static_cast<int>(param[6]);
      int relativeObj = static_cast<int>(param[7]);

      auto pattern = std::make_unique<AnglePattern>(this);

      pattern->AddCommandChecked(AnglePattern::SET_SPEED, speed);
      pattern->AddCommandChecked(AnglePattern::SET_ANGLE, angle, Math::DegreeToRadian(angle));
      pattern->AddCommandChecked(AnglePattern::SET_ACCEL, accel);
      pattern->AddCommandChecked(AnglePattern::SET_SPMAX, maxsp);
      pattern->AddCommandChecked(AnglePattern::SET_AGVEL, agvel, Math::DegreeToRadian(agvel));

      pattern->shotDataId = shotID;

      if (auto patternAng = dynamic_cast<AnglePattern *>(pattern.get()))
        patternAng->SetRelativeObject(relativeObj);

      AddPattern(time, MOVE(pattern), true);
      break;
    }
    case ShotPatternTransform::TRANSFORM_ADDPATTERN_B1: {
      int time = static_cast<int>(param[0]);

      double speedX = param[1];
      double speedY = param[2];

      auto pattern = std::make_unique<XYPattern>(this);

      pattern->AddCommand(XYPattern::SET_ZERO, 0);

      pattern->AddCommandChecked(XYPattern::SET_S_X, speedX);
      pattern->AddCommandChecked(XYPattern::SET_S_Y, speedY);

      AddPattern(time, MOVE(pattern), true);
      break;
    }
    case ShotPatternTransform::TRANSFORM_ADDPATTERN_B2: {
      int time = static_cast<int>(param[0]);

      double speedX = param[1];
      double speedY = param[2];
      double accelX = param[3];
      double accelY = param[4];
      double maxspX = param[5];
      double maxspY = param[6];

      int shotID = static_cast<int>(param[7]);

      auto pattern = std::make_unique<XYPattern>(this);

      pattern->AddCommandChecked(XYPattern::SET_S_X, speedX);
      pattern->AddCommandChecked(XYPattern::SET_S_Y, speedY);
      pattern->AddCommandChecked(XYPattern::SET_A_X, accelX);
      pattern->AddCommandChecked(XYPattern::SET_A_Y, accelY);
      pattern->AddCommandChecked(XYPattern::SET_M_X, maxspX);
      pattern->AddCommandChecked(XYPattern::SET_M_Y, maxspY);

      pattern->shotDataId = shotID;

      AddPattern(time, MOVE(pattern), true);
      break;
    }
    case ShotPatternTransform::TRANSFORM_ADDPATTERN_C1: {
      int time = static_cast<int>(param[0]);

      double speedX = param[1];
      double speedY = param[2];
      double angOff = param[3];

      auto pattern = std::make_unique<XYAnglePattern>(this);

      pattern->AddCommand(XYAnglePattern::SET_ZERO, 0);

      pattern->AddCommandChecked(XYAnglePattern::SET_S_X, speedX);
      pattern->AddCommandChecked(XYAnglePattern::SET_S_Y, speedY);
      pattern->AddCommandChecked(XYAnglePattern::SET_ANGLE, angOff, Math::DegreeToRadian(angOff));

      AddPattern(time, MOVE(pattern), true);
      break;
    }
    case ShotPatternTransform::TRANSFORM_ADDPATTERN_C2: {
      int time = static_cast<int>(param[0]);

      double speedX = param[1];
      double speedY = param[2];
      double accelX = param[3];
      double accelY = param[4];
      double maxspX = param[5];
      double maxspY = param[6];
      double angOff = param[7];
      double angVel = param[8];

      int shotID = static_cast<int>(param[9]);

      auto pattern = std::make_unique<XYAnglePattern>(this);

      pattern->AddCommandChecked(XYAnglePattern::SET_S_X, speedX);
      pattern->AddCommandChecked(XYAnglePattern::SET_S_Y, speedY);
      pattern->AddCommandChecked(XYAnglePattern::SET_A_X, accelX);
      pattern->AddCommandChecked(XYAnglePattern::SET_A_Y, accelY);
      pattern->AddCommandChecked(XYAnglePattern::SET_M_X, maxspX);
      pattern->AddCommandChecked(XYAnglePattern::SET_M_Y, maxspY);
      pattern->AddCommandChecked(XYAnglePattern::SET_ANGLE, angOff, Math::DegreeToRadian(angOff));
      pattern->AddCommandChecked(XYAnglePattern::SET_AGVEL, angVel, Math::DegreeToRadian(angVel));

      pattern->shotDataId = shotID;

      AddPattern(time, MOVE(pattern), true);
      break;
    }
    default:
      break;
    }

    listTransformationShotAct_.pop_front();
  }
}

// ShotObject::DelayParameter
float ShotObject::DelayParameter::_CalculateValue(vec3 *param, DelayParameter::lerp_func func) {
  switch (type) {
  case DELAY_LERP:
    return func(param->x, param->y, time / param->z);
  case DELAY_DEFAULT:
  default:
    return std::min(param->x + time / param->z, param->y);
  }
}

void ShotObject::_DefaultShotRender(ShotData *shotData, ShotDataFrame *shotFrame, float posX, float posY,
                                       float angleZ, float scaleX, float scaleY, ArgbColor color, BlendMode blend) {
  if (shotFrame == nullptr) return;

  ShotVertexBufferContainer *pVB = shotFrame->GetVertexBufferContainer();
  static const Rc<Texture> noTexture;
  ShotManager *shotManager = stageController_->GetShotManager();

  // (a shot has no parent object, so its matrix is its own transform's)
  Transform transform;
  transform.position = vec3(posX, posY, position_.z);
  transform.angle = vec3(0.f, 0.f, angleZ);
  transform.scale = vec3(scaleX, scaleY, 1.f);

  shotManager->GetQuadBatches().draw(engine().frameRenderer().layers(), {
    .texture = pVB ? pVB->GetTexture() : noTexture,
    .shader = shader_,
    .blend = blend,
    .minFilter = shotManager->GetTextureFilterMin(),
    .magFilter = shotManager->GetTextureFilterMag(),
    .layer = layer_,
    .subLayer = subLayer_,
    .sourceRect = shotFrame->rcSrc_,
    .destinationRect = shotFrame->rcDst_,
    .model = transform.toMatrix(),
    .color = script::ColorMath::ARGBToColor(color),
  });
}
