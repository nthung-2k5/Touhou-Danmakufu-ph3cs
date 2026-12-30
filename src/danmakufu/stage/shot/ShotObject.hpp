#pragma once

#include "danmakufu/core/Types.hpp"
#include "danmakufu/geometry/Intersect.hpp"
#include "danmakufu/geometry/Shapes.hpp"
#include "danmakufu/graphics/ArgbColor.hpp"
#include "danmakufu/graphics/Texture.hpp"
#include "danmakufu/script/ScriptObject.hpp"
#include "danmakufu/stage/Intersection.hpp"
#include "danmakufu/stage/Movement.hpp"
#include "danmakufu/stage/shot/ShotData.hpp"
#include "danmakufu/stage/shot/ShotManager.hpp"

namespace danmakufu::stage {
struct ProgramBinding;
class ShotObject;

// One step of a shot's transform list (ObjShot_SetTransform...), complete before ShotObject keeps a list of them
struct ShotPatternTransform {
  enum : uint8_t {
    TRANSFORM_WAIT,
    TRANSFORM_ADD_SPEED_ANGLE,
    TRANSFORM_ANGULAR_MOVE,
    TRANSFORM_N_DECEL_CHANGE,
    TRANSFORM_GRAPHIC_CHANGE,
    TRANSFORM_BLEND_CHANGE,
    TRANSFORM_TO_SPEED_ANGLE,
    TRANSFORM_ADDPATTERN_A1,
    TRANSFORM_ADDPATTERN_A2,
    TRANSFORM_ADDPATTERN_B1,
    TRANSFORM_ADDPATTERN_B2,
    TRANSFORM_ADDPATTERN_C1,
    TRANSFORM_ADDPATTERN_C2,
    // TRANSFORM_,
  };

  uint8_t act = 0xff;
  double param[10]{}; // TRANSFORM_ADDPATTERN_C2 takes ten
};

//*******************************************************************
// ShotObject
//*******************************************************************
class ShotObject : public script::ShaderObject, public MoveObject, public IntersectionObject {
protected:
  using TypeDelete = ShotManager::TypeDelete;

public:
  enum {
    OWNER_PLAYER = 0,
    OWNER_ENEMY,
    OWNER_NULL,
  };
  static constexpr int FRAME_FADEDELETE = 30;
  static constexpr int FRAME_FADEDELETE_LASER = 30;

public:
  struct DelayParameter {
    using lerp_func = Math::Lerp::FuncLerp<float, float>;

    enum {
      DELAY_DEFAULT,
      DELAY_LERP,
    };

    int time;
    int id;
    BlendMode blend;
    vec3 scale{}; //[end, start, factor]
    vec3 alpha{}; //[end, start, factor]
    ArgbColor colorRep;
    bool colorMix;
    bool scaleMix;
    vec2 angle{}; //[angle, spin]

    uint8_t type;            // 0 = default danmakufu, 1 = ZUN-like
    lerp_func scaleLerpFunc; // Scale interpolation
    lerp_func alphaLerpFunc; // Alpha interpolation

    DelayParameter() : time(0), id(-1), blend(BlendMode::NONE), type(0), colorMix(false), scaleMix(false) {
      scale = vec3(0.5f, 2.0f, 15.0f);
      alpha = vec3(1.0f, 1.0f, 15.0f);
      scaleLerpFunc = Math::Lerp::Linear<float, float>;
      alphaLerpFunc = Math::Lerp::Linear<float, float>;
      colorRep = 0x00000000;
      angle = vec2(0, 0);
    }

    DelayParameter(float sMin, float sMax, float rate)
        : time(0), id(-1), blend(BlendMode::NONE), type(0), colorMix(false), scaleMix(false) {
      scale = vec3(sMin, sMax, rate);
      alpha = vec3(1.0f, 1.0f, 15.0f);
      scaleLerpFunc = Math::Lerp::Linear<float, float>;
      alphaLerpFunc = Math::Lerp::Linear<float, float>;
      colorRep = 0x00000000;
      angle = vec2(0, 0);
    }

    DelayParameter &operator=(const DelayParameter &source) = default;

    inline float GetScale() { return _CalculateValue(&scale, scaleLerpFunc); }

    inline float GetAlpha() { return _CalculateValue(&alpha, alphaLerpFunc); }

    float _CalculateValue(vec3 *param, lerp_func func);
  };

protected:
  std::weak_ptr<ShotObject> pOwnReference_;

  int frameWork_;
  int idShotData_;
  int typeOwner_;

  vec2 move_{}; //[cos, sin]
  double lastAngle_;

  vec2 hitboxScale_{};

  DelayParameter delay_;

  int frameGrazeInvalid_;
  int frameGrazeInvalidStart_;
  int frameFadeDelete_;

  bool bPenetrateShot_; // Translation: Does The Shot Lose Penetration Points Upon Colliding With Another Shot And Not
                        // An Enemy

  Weak<Texture> renderTarget_;

private:
  struct _WeakPtrHasher {
    std::size_t operator()(const std::weak_ptr<EnemyObject> &k) const {
      return std::hash<EnemyObject *>{}(k.lock().get());
    }
  };

  struct _WeakPtrEqual {
    bool operator()(const std::weak_ptr<EnemyObject> &a, const std::weak_ptr<EnemyObject> &b) const {
      return a.lock().get() == b.lock().get();
    }
  };

public:
  uint32_t frameEnemyHitInvalid_;
  std::unordered_map<std::weak_ptr<EnemyObject>, uint32_t, _WeakPtrHasher, _WeakPtrEqual> mapEnemyHitCooldown_;

  bool bRequestedPlayerDeleteEvent_;
  double damage_;
  double life_;

  bool bAutoDelete_;
  bool bEraseShot_;
  bool bSpellFactor_;
  bool bSpellResist_;
  int hitCount_ = 0; // how many frames this shot touched an enemy
  bool staleHit_ = false; // see ConsumeStaleHit()
  Vec<geometry::Circle> overrideCircles_; // ObjShot_SetIntersectionCircleA1/A2: circles of the script's own instead of the graphic's
  Vec<geometry::RoundedBox> overrideBoxes_; // ... and its own rectangles and capsules; any of either replaces the graphic's shapes
  int frameAutoDelete_;
  int typeAutoDelete_;

  IntersectionListType listIntersectionTarget_;
  bool bUserIntersectionMode_;
  bool bIntersectionEnable_;
  bool bChangeItemEnable_;

  bool bEnableMotionDelay_;
  bool bRoundingPosition_;
  double roundingAngle_;

protected:
  Box<danmakufu::stage::ProgramBinding> program_;
  bool bGrazeable_ = true;

public:

public:
  ShotData *_GetShotData() { return _GetShotData(idShotData_); }

  ShotData *_GetShotData(int id);

protected:
  virtual void _DeleteInLife();
  virtual void _DeleteInAutoClip();
  virtual void _DeleteInFadeDelete();
  virtual void _DeleteInAutoDeleteFrame();
  void _CommonWorkTask();

  virtual void _Move();

  virtual void _SendDeleteEvent(TypeDelete type) {}

  void _RequestPlayerDeleteEvent(int hitObjectID);
  void _NotifyShotDeleted(TypeDelete type, double x, double y, bool bMakeItem = true);

  // Draws shotFrame's picture (its source and destination rectangles, on its sheet's texture) at the given place, turn and scale,
  // through the shot manager's batches (QuadBatchPool). The curve laser's body is a mesh of its own instead.
  void _DefaultShotRender(
    ShotData *shotData, ShotDataFrame *shotFrame, float posX, float posY, float angleZ, float scaleX,
    float scaleY, ArgbColor color, BlendMode blend
  );

protected:
  std::list<ShotPatternTransform> listTransformationShotAct_;
  int timerTransform_;
  int timerTransformNext_;

  void _ProcessTransformAct();

public:
  ShotObject(StageController *stageController);
  virtual ~ShotObject();

  virtual void Clone(script::ObjectBase *src);

  virtual bool HasNormalRendering() { return false; }

  virtual void Work();

  virtual void Activate() {}

  virtual void Render() {};
  virtual void Render(BlendMode targetBlend) = 0;
  // The blend passes (ShotManager::BlendPassBit) in which Render(BlendMode) may draw this frame. Render(BlendMode) is
  // only called for those, so a shot must never leave out one it draws in; every pass is the safe answer.
  virtual u8 GetRenderBlendMask() { return 0xff; }

  virtual void SetRenderTarget(Rc<Texture> texture) { renderTarget_ = texture; }

  virtual void DeleteImmediate();
  virtual void ConvertToItem();

  virtual void Intersect(IntersectionTarget *ownTarget, IntersectionTarget *otherTarget);

  virtual void ClearShotObject() { ClearIntersectionRelativeTarget(); }

  virtual void RegistIntersectionTarget() = 0;

  virtual void SetX(float x) {
    position[0] = x;
    script::DrawableObject::SetX(x);
  }

  virtual void SetY(float y) {
    position[1] = y;
    script::DrawableObject::SetY(y);
  }

  virtual void SetColor(int r, int g, int b);
  virtual void SetAlpha(int alpha);

  virtual void SetRenderState() {}

  void SetTransformList(const std::list<ShotPatternTransform> &listTransform) {
    listTransformationShotAct_ = listTransform;
  }

  void SetOwnObjectReference();

  int GetShotDataID() { return idShotData_; }

  virtual void SetShotDataID(int id) { idShotData_ = id; }

  int GetOwnerType() { return typeOwner_; }

  void SetOwnerType(int type) { typeOwner_ = type; }

  void SetGrazeInvalidFrame(int frame) { frameGrazeInvalidStart_ = frame; }

  int GetGrazeInvalidFrame() { return frameGrazeInvalidStart_; }

  void SetGrazeFrame(int frame) { frameGrazeInvalid_ = frame; }

  bool IsValidGraze() { return frameGrazeInvalid_ <= 0 && bGrazeable_; }

  // A bullet program (stage/ProgramRunner.hpp) drives this shot, or null
  danmakufu::stage::ProgramBinding *GetProgram() { return program_.get(); }
  // Out of the auto-delete area (or back in): true if a program's leave() hook takes over the deletion (after collision, once per exit)
  bool _LeaveByProgram(bool outside);
  void SetProgram(Box<danmakufu::stage::ProgramBinding> program);
  // The player grazed it this frame (PlayerObject counts the graze)
  void NotifyGrazed();
  // GRAZEABLE of a program: false keeps the player from grazing it
  bool IsGrazeable() const { return bGrazeable_; }
  void SetGrazeable(bool grazeable) { bGrazeable_ = grazeable; }
  // Fading out after SetFadeDelete
  bool IsFading() const { return frameFadeDelete_ >= 0; }
  ArgbColor GetColor() const { return color_; }

  void SetPenetrateShotEnable(bool enable) { bPenetrateShot_ = enable; }

  bool GetPenetrateShotEnable() { return bPenetrateShot_; }

  void SetEnemyIntersectionInvalidFrame(uint32_t frame) { frameEnemyHitInvalid_ = frame; }

  uint32_t GetEnemyIntersectionInvalidFrame() { return frameEnemyHitInvalid_; }

  // Returns true if obj is on hit cooldown
  bool CheckEnemyHitCooldownExists(std::weak_ptr<EnemyObject> obj);
  void AddEnemyHitCooldown(std::weak_ptr<EnemyObject> obj, uint32_t time);

  int GetDelay() { return delay_.time; }

  void SetDelay(int delay) { delay_.time = delay; }

  int GetShotDataDelayID() { return delay_.id; }

  void SetShotDataDelayID(int id) { delay_.id = id; }

  BlendMode GetDelayBlendType() { return delay_.blend; }

  void SetDelayBlendType(BlendMode type) { delay_.blend = type; }

  DelayParameter *GetDelayParameter() { return &delay_; }

  void SetDelayParameter(DelayParameter &param) { delay_ = param; }

  void SetEnableDelayMotion(bool b) { bEnableMotionDelay_ = b; }

  void SetDelayAngularVelocity(float av) { delay_.angle.y = av; }

  double GetLife() { return life_; }

  void SetLife(double life) { life_ = life; }

  double GetDamage() { return damage_; }

  void SetDamage(double damage) { damage_ = damage; }

  virtual void SetFadeDelete() {
    if (frameFadeDelete_ < 0) frameFadeDelete_ = FRAME_FADEDELETE;
  }

  bool IsAutoDelete() { return bAutoDelete_; }

  void SetAutoDelete(bool b) { bAutoDelete_ = b; }

  void SetAutoDeleteFrame(int frame) { frameAutoDelete_ = frame; }

  void SetAutoDeleteType(int type) { typeAutoDelete_ = type; }

  bool IsEraseShot() { return bEraseShot_; }

  void SetEraseShot(bool bErase) { bEraseShot_ = bErase; }

  bool IsSpellFactor() { return bSpellFactor_; }

  void SetSpellFactor(bool bSpell) { bSpellFactor_ = bSpell; }

  bool IsSpellResist() { return bSpellResist_; }

  int GetHitCount() const { return hitCount_; }
  // Danmakufu ph3 hurts an enemy once more with a player shot that spent its last life on it, when the shot's hit circle is the
  // script's own (ObjShot_SetIntersectionCircleA1, which scripts call every frame): the circle registered at the start of the next
  // frame is still tested, and the enemy still finds the shot, although the shot is deleted during that frame's update. True once,
  // for the enemy's damage of that hit.
  bool ConsumeStaleHit() {
    const bool pending = staleHit_;
    staleHit_ = false;
    return pending;
  }

  void SetOverrideCircle(const float x, const float y, const float radius, const bool add) {
    if (!add) ClearOverrideShapes();
    overrideCircles_.push_back(geometry::Circle(x, y, radius));
  }

  void SetOverrideBox(const geometry::RoundedBox &box, const bool add) {
    if (!add) ClearOverrideShapes();
    overrideBoxes_.push_back(box);
  }

  void ClearOverrideShapes() {
    overrideCircles_.clear();
    overrideBoxes_.clear();
  }

  // Whether the script gave the shot hit areas of its own
  bool HasOwnShapes() const { return !overrideCircles_.empty() || !overrideBoxes_.empty(); }

  void SetSpellResist(bool bSpell) { bSpellResist_ = bSpell; }

  void SetUserIntersectionMode(bool b) { bUserIntersectionMode_ = b; }

  void SetIntersectionEnable(bool b) { bIntersectionEnable_ = b; }

  bool IsIntersectionEnable() { return bIntersectionEnable_; }

  void SetItemChangeEnable(bool b) { bChangeItemEnable_ = b; }

  void SetPositionRounding(bool b) { bRoundingPosition_ = b; }

  void SetAngleRounding(double a) { roundingAngle_ = a; }

  void SetHitboxScale(vec2 &sc) { hitboxScale_ = sc; }

  void SetHitboxScaleX(float x) { hitboxScale_.x = x; }

  void SetHitboxScaleY(float y) { hitboxScale_.y = y; }

  float GetHitboxScaleX() { return hitboxScale_.x; }

  float GetHitboxScaleY() { return hitboxScale_.y; }
};
} // namespace danmakufu::stage
