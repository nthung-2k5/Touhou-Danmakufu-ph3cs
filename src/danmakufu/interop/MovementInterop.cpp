#include "danmakufu/interop/MovementInterop.hpp"

#include "danmakufu/assets/Asset.hpp"
#include "danmakufu/core/Log.hpp"
#include "danmakufu/core/Math.hpp"
#include "danmakufu/core/Types.hpp"
#include "danmakufu/graphics/ArgbColor.hpp"
#include "danmakufu/graphics/Shader.hpp"
#include "danmakufu/graphics/Texture.hpp"
#include "danmakufu/graphics/Types.hpp"
#include "danmakufu/script/MeshObject.hpp"
#include "danmakufu/script/PrimitiveObjects.hpp"
#include "danmakufu/script/ScriptObject.hpp"
#include "danmakufu/script/TextObject.hpp"
#include "danmakufu/interop/GraphicsInterop.hpp"
#include "danmakufu/interop/StageSupport.hpp"
#include "danmakufu/stage/Enemy.hpp"
#include "danmakufu/stage/Fire.hpp"
#include "danmakufu/stage/item/ItemObject.hpp"
#include "danmakufu/stage/Movement.hpp"
#include "danmakufu/stage/MovePatterns.hpp"
#include "danmakufu/stage/StageController.hpp"

#include <cmath>

using namespace danmakufu;
using namespace danmakufu::interop;
using namespace danmakufu::stage;

namespace {
script::PrimitiveObject *getStgPrimitive(const int32_t handle) {
  return dynamic_cast<script::PrimitiveObject *>(getStgObject(handle));
}

// MoveObject is a sibling of script::DrawableObject under multiple inheritance (ShotObject/
// ItemObject/EnemyObject/PlayerObject all derive both), not a base of it - this needs
// its own dynamic_cast straight from the script::ObjectBase pointer, not chained through
// getStgObject()'s script::DrawableObject*.
MoveObject *getStgMoveObject(const int32_t handle) {
  StageController *stage = currentStage();
  if (!stage) return nullptr;

  return dynamic_cast<MoveObject *>(stage->GetMainObjectManager()->GetObjectPointer(handle));
}
} // namespace

int32_t Stg_Animation_Attach(const int32_t handle, const char *pathUtf8) {
  StageController *stage = currentStage();
  if (!stage || !pathUtf8) return 0;
  return stage->GetAnimators().attach(*stage, handle, pathUtf8) ? 1 : 0;
}

void Stg_Animation_Detach(const int32_t handle) {
  if (StageController *stage = currentStage()) stage->GetAnimators().detach(handle);
}

void Stg_Animation_Set(const int32_t handle, const char *name, const double value) {
  StageController *stage = currentStage();
  if (stage && name) stage->GetAnimators().set(handle, name, value);
}

int32_t Stg_Animation_IsPlaying(const int32_t handle, const char *name) {
  StageController *stage = currentStage();
  return stage && name && stage->GetAnimators().clip(handle) == name ? 1 : 0;
}

void Stg_Object_Delete(const int32_t handle) {
  StageController *stage = currentStage();
  if (stage) stage->GetMainObjectManager()->DeleteObject(handle);
}

float Stg_Object_GetX(const int32_t handle) {
  script::DrawableObject *obj = getStgObject(handle);
  return obj ? obj->GetPosition().x : 0.f;
}

float Stg_Object_GetY(const int32_t handle) {
  script::DrawableObject *obj = getStgObject(handle);
  return obj ? obj->GetPosition().y : 0.f;
}

void Stg_Object_SetX(const int32_t handle, const float x) {
  if (script::DrawableObject *obj = getStgObject(handle)) obj->SetX(x);
}

void Stg_Object_SetY(const int32_t handle, const float y) {
  if (script::DrawableObject *obj = getStgObject(handle)) obj->SetY(y);
}

void Stg_Object_SetTexture(const int32_t handle, const char *pathUtf8) {
  script::PrimitiveObject *obj = getStgPrimitive(handle);
  if (!obj || !pathUtf8) return;

  const Rc<Texture> texture = TextureManager::instance().createFromFile(pathUtf8, true);
  if (texture && texture->state() != AssetState::Error) {
    obj->SetTexture(texture);
    if (auto *enemy = dynamic_cast<EnemyObject *>(obj)) enemy->OnTextureSet();
  }
}

void Stg_Object_SetAlpha(const int32_t handle, const int32_t alpha) {
  if (script::DrawableObject *obj = getStgObject(handle)) obj->SetAlpha(alpha);
}

void Stg_Object_SetColor(const int32_t handle, const int32_t r, const int32_t g, const int32_t b) {
  if (script::DrawableObject *obj = getStgObject(handle)) obj->SetColor(r, g, b);
}

void Stg_Object_SetVisible(const int32_t handle, const int32_t visible) {
  if (script::DrawableObject *obj = getStgObject(handle)) obj->SetVisible(visible != 0);
}

void Stg_Object_SetScale(const int32_t handle, const float x, const float y) {
  if (script::DrawableObject *obj = getStgObject(handle)) obj->SetScale(vec3{x, y, 1.f});
}

void Stg_Object_SetAngleZ(const int32_t handle, const float degrees) {
  if (script::DrawableObject *obj = getStgObject(handle)) obj->SetAngleZ(degrees);
}

int32_t Stg_Object_GetLooks(const int32_t handle, double *out) {
  script::DrawableObject *obj = getStgObject(handle);
  if (!obj || !out) return 0;
  const ArgbColor color = obj->GetColorARGB();
  const vec3 &scale = obj->GetScale();
  out[0] = static_cast<double>((color >> 24) & 0xff);
  out[1] = static_cast<double>((color >> 16) & 0xff);
  out[2] = static_cast<double>((color >> 8) & 0xff);
  out[3] = static_cast<double>(color & 0xff);
  out[4] = scale.x;
  out[5] = scale.y;
  out[6] = Math::RadianToDegree(static_cast<double>(obj->GetAngle().z));
  return 1;
}

int32_t Stg_Object_GetType(const int32_t handle) {
  script::DrawableObject *obj = getStgObject(handle);
  return obj ? static_cast<int32_t>(obj->GetObjectType()) : static_cast<int32_t>(TypeObject::Invalid);
}

int32_t Stg_Object_GetExistFrame(const int32_t handle) {
  script::DrawableObject *obj = getStgObject(handle);
  return obj ? static_cast<int32_t>(obj->GetExistFrame()) : 0;
}

void Stg_Object_SetBlendMode(const int32_t handle, const int32_t mode) {
  if (script::DrawableObject *obj = getStgObject(handle)) obj->SetBlendType(static_cast<BlendMode>(mode));
}

namespace {
// What ph3sx's ObjMove_Set* functions do: the value goes into the pattern the object moves by, and a pattern of another kind is
// turned into the kind that has it (AddPattern with no delay activates the new one from the old one, so the motion carries over).
AnglePattern *angleOf(MoveObject *obj) {
  if (auto *pattern = dynamic_cast<AnglePattern *>(obj->GetPattern())) return pattern;
  obj->AddPattern(0, std::make_unique<AnglePattern>(obj));
  return dynamic_cast<AnglePattern *>(obj->GetPattern());
}

// The vector (x, y) with the length `length`, along its own direction or, when it has none, along `heading`.
void resizeVector(double &x, double &y, const double length, const double heading) {
  const double current = std::hypot(x, y);
  if (current > 0) {
    x *= length / current;
    y *= length / current;
  } else {
    x = length * std::cos(heading);
    y = length * std::sin(heading);
  }
}

// Sets the velocity (vx, vy) of a pattern of the XY kinds, turning it back by the angle offset of an XY_Angle pattern.
void setVelocityXY(XYPattern *pattern, const double vx, const double vy) {
  if (auto *withAngle = dynamic_cast<XYAnglePattern *>(pattern)) {
    withAngle->SetSpeedXY(vx, vy);
  } else {
    pattern->SetSpeedX(vx);
    pattern->SetSpeedY(vy);
  }
}
} // namespace

void Stg_Object_SetSpeed(const int32_t handle, const double speed) {
  MoveObject *obj = getStgMoveObject(handle);
  if (!obj) return;
  if (auto *xy = dynamic_cast<XYPattern *>(obj->GetPattern())) {
    double vx = xy->GetSpeedX(), vy = xy->GetSpeedY();
    resizeVector(vx, vy, speed, xy->GetDirectionAngle());
    setVelocityXY(xy, vx, vy);
    return;
  }
  angleOf(obj)->speed = speed;
}

void Stg_Object_SetDirectionAngle(const int32_t handle, const double angleDegrees) {
  MoveObject *obj = getStgMoveObject(handle);
  if (!obj) return;
  const double angle = Math::DegreeToRadian(angleDegrees);
  if (auto *xy = dynamic_cast<XYPattern *>(obj->GetPattern())) {
    const double speed = xy->GetSpeed();
    setVelocityXY(xy, std::cos(angle) * speed, std::sin(angle) * speed);
    return;
  }
  angleOf(obj)->SetDirectionAngle(angle);
}

double Stg_Object_GetSpeed(const int32_t handle) {
  MoveObject *obj = getStgMoveObject(handle);
  return obj ? obj->GetSpeed() : 0.0;
}

int32_t Stg_Object_IsDeleted(const int32_t handle) {
  script::DrawableObject *obj = getStgObject(handle);
  return !obj || obj->IsDeleted() ? 1 : 0;
}

double Stg_Object_GetDirectionAngle(const int32_t handle) {
  MoveObject *obj = getStgMoveObject(handle);
  return obj ? Math::RadianToDegree(obj->GetDirectionAngle()) : 0.0;
}

void Stg_Move_SetDestAtFrame(
  const int32_t handle, const double x, const double y, const int32_t frames, const int32_t lerpType
) {
  MoveObject *obj = getStgMoveObject(handle);
  if (!obj) return;

  const auto type = static_cast<Math::Lerp::Type>(std::max(0, lerpType));
  auto pattern = std::make_unique<LineFramePattern>(obj);
  pattern->SetAtFrame(x, y, frames, Math::Lerp::GetFunc<double, double>(type), Math::Lerp::GetFuncDifferential<double>(type));
  obj->SetPattern(MOVE(pattern));
}

void Stg_Move_SetAcceleration(const int32_t handle, const double acceleration) {
  MoveObject *obj = getStgMoveObject(handle);
  if (!obj) return;
  if (auto *xy = dynamic_cast<XYPattern *>(obj->GetPattern())) {
    resizeVector(xy->accelerationX, xy->accelerationY, acceleration, xy->GetDirectionAngle());
    return;
  }
  angleOf(obj)->acceleration = acceleration;
}

void Stg_Move_SetMaxSpeed(const int32_t handle, const double maxSpeed) {
  MoveObject *obj = getStgMoveObject(handle);
  if (!obj) return;
  if (auto *xy = dynamic_cast<XYPattern *>(obj->GetPattern())) {
    resizeVector(xy->maxSpeedX, xy->maxSpeedY, maxSpeed, xy->GetDirectionAngle());
    return;
  }
  angleOf(obj)->maxSpeed = maxSpeed;
}

void Stg_Move_SetAngularVelocity(const int32_t handle, const double degrees) {
  MoveObject *obj = getStgMoveObject(handle);
  if (!obj) return;
  if (auto *withAngle = dynamic_cast<XYAnglePattern *>(obj->GetPattern())) {
    withAngle->angOffsetVelocity = Math::DegreeToRadian(degrees);
    return;
  }
  angleOf(obj)->angularVelocity = Math::DegreeToRadian(degrees);
}

void Stg_Move_SetAngularAcceleration(const int32_t handle, const double degrees) {
  MoveObject *obj = getStgMoveObject(handle);
  if (!obj) return;
  if (auto *withAngle = dynamic_cast<XYAnglePattern *>(obj->GetPattern())) {
    withAngle->angOffsetAcceleration = Math::DegreeToRadian(degrees);
    return;
  }
  angleOf(obj)->angularAcceleration = Math::DegreeToRadian(degrees);
}

void Stg_Move_SetAngularMaxVelocity(const int32_t handle, const double degrees) {
  MoveObject *obj = getStgMoveObject(handle);
  if (!obj) return;
  if (auto *withAngle = dynamic_cast<XYAnglePattern *>(obj->GetPattern())) {
    withAngle->angOffsetMaxVelocity = Math::DegreeToRadian(degrees);
    return;
  }
  angleOf(obj)->angularMaxVelocity = Math::DegreeToRadian(degrees);
}

namespace {
// ObjMove_SetSpeedX / SetSpeedY / SetSpeedXY: the new velocity along the axes (vx / vy set; the other one stays) on whatever pattern
// the object moves by. An angle pattern takes the velocity as a speed and a heading, a pattern with no kind that holds axis velocities
// is replaced by a fresh XY pattern.
void setAxisSpeed(MoveObject *obj, const std::optional<double> speedX, const std::optional<double> speedY) {
  MovePattern *pattern = obj->GetPattern();
  if (auto *angle = dynamic_cast<AnglePattern *>(pattern)) {
    const double vx = speedX ? *speedX : angle->GetSpeedX();
    const double vy = speedY ? *speedY : angle->GetSpeedY();
    angle->SetDirectionAngle(std::atan2(vy, vx));
    angle->speed = std::hypot(vx, vy);
  } else if (auto *xy = dynamic_cast<XYPattern *>(pattern)) {
    setVelocityXY(xy, speedX ? *speedX : xy->GetSpeedX(), speedY ? *speedY : xy->GetSpeedY());
  } else {
    if (speedX) obj->SetSpeedX(*speedX);
    if (speedY) obj->SetSpeedY(*speedY);
  }
}
} // namespace

void Stg_Move_SetSpeedX(const int32_t handle, const double speedX) {
  if (MoveObject *obj = getStgMoveObject(handle)) setAxisSpeed(obj, speedX, std::nullopt);
}

void Stg_Move_SetSpeedY(const int32_t handle, const double speedY) {
  if (MoveObject *obj = getStgMoveObject(handle)) setAxisSpeed(obj, std::nullopt, speedY);
}

void Stg_Move_SetSpeedXY(const int32_t handle, const double speedX, const double speedY) {
  if (MoveObject *obj = getStgMoveObject(handle)) setAxisSpeed(obj, speedX, speedY);
}

double Stg_Move_GetSpeedX(const int32_t handle) {
  MoveObject *obj = getStgMoveObject(handle);
  return obj && obj->GetPattern() ? obj->GetPattern()->GetSpeedX() : 0.0;
}

double Stg_Move_GetSpeedY(const int32_t handle) {
  MoveObject *obj = getStgMoveObject(handle);
  return obj && obj->GetPattern() ? obj->GetPattern()->GetSpeedY() : 0.0;
}

void Stg_Move_SetDestAtSpeed(const int32_t handle, const double x, const double y, const double speed) {
  MoveObject *obj = getStgMoveObject(handle);
  if (!obj) return;
  auto pattern = std::make_unique<LineSpeedPattern>(obj);
  pattern->SetAtSpeed(x, y, speed);
  obj->SetPattern(MOVE(pattern));
}

void Stg_Move_SetDestAtWeight(const int32_t handle, const double x, const double y, const double weight, const double maxSpeed) {
  MoveObject *obj = getStgMoveObject(handle);
  if (!obj) return;
  auto pattern = std::make_unique<LineWeightPattern>(obj);
  pattern->SetAtWeight(x, y, weight, maxSpeed);
  obj->SetPattern(MOVE(pattern));
}

int32_t Stg_Move_SetMotion(const int32_t handle, const double *motion, const int32_t count) {
  StageController *stage = currentStage();
  MoveObject *obj = getStgMoveObject(handle);
  if (!stage || !obj) return 0;
  stage::FireMotion start;
  Vec<stage::FireMotion> changes;
  String error;
  if (!stage::FireSpec::parseMotion(motion, count, start, changes, &error)) {
    DNH_LOG_ERROR("move: {}", error);
    return 0;
  }
  stage::move(*stage, *obj, start, changes);
  return 1;
}

void Stg_Move_SetProcessMovement(const int32_t handle, const int32_t enable) {
  if (MoveObject *obj = getStgMoveObject(handle)) obj->enableMovement = enable != 0;
}

int32_t Stg_Move_GetProcessMovement(const int32_t handle) {
  MoveObject *obj = getStgMoveObject(handle);
  return obj ? obj->enableMovement : 1;
}

namespace {
// The stage object `handle` if it can be drawn with a shader of its own. A score number cannot: they are all drawn together.
script::DrawableObject *shadableStgObject(const int32_t handle) {
  script::DrawableObject *obj = getStgObject(handle);
  return dynamic_cast<ScoreTextItem *>(obj) ? nullptr : obj;
}
} // namespace

int32_t Stg_Object_SetShader(const int32_t handle, const char *pathUtf8) {
  script::DrawableObject *obj = shadableStgObject(handle);
  if (!obj) return 0;
  const Rc<Program> shader = objectShader(pathUtf8);
  if (!shader) return 0;
  obj->SetShader(shader);
  return 1;
}

int32_t Stg_Object_SetMaterial(const int32_t handle, const int32_t material) {
  script::DrawableObject *obj = shadableStgObject(handle);
  Rc<Program> program = scriptMaterial(material);
  if (!obj || !program) return 0;
  obj->SetShader(MOVE(program));
  return 1;
}

void Stg_Object_ResetShader(const int32_t handle) {
  if (script::DrawableObject *obj = getStgObject(handle)) obj->SetShader(nullptr);
}
