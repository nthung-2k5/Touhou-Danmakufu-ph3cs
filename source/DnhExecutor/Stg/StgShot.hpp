#pragma once

#include "../Objects/DxObject.hpp"
#include "StgCommon.hpp"
#include "StgEvents.hpp"
#include "StgIntersection.hpp"

// DxScript*-family types (Objects/DxObject.hpp) live in namespace danmakufu - needed unqualified
// below (StgShotObject's base class list etc.), same fix as StgItem.hpp/StgPlayer.hpp/StgEnemy.hpp.
using namespace danmakufu;

class StgShotDataList;
class StgShotData;
struct StgShotDataFrame;
class StgShotVertexBufferContainer;
class StgShotObject;

namespace danmakufu::stg {
struct ProgramBinding;
}

//*******************************************************************
// StgShotManager
//*******************************************************************
class StgShotManager {
  friend StgShotVertexBufferContainer;

public:
  enum {
    DEL_TYPE_ALL,
    DEL_TYPE_SHOT,
    DEL_TYPE_CHILD,
    TO_TYPE_IMMEDIATE,
    TO_TYPE_FADE,
    TO_TYPE_ITEM,
  };

  enum class TypeDelete {
    Immediate,
    Fade,
    Item,

    _Max,
  };
  static StgEventType _TypeDeleteToEventType(TypeDelete type);

  enum {
    SHOT_MAX = 10000,

    BLEND_COUNT = 8,
  };

protected:
  static Array<BlendMode, BLEND_COUNT> blendTypeRenderOrder;

  // The shots of one sub-layer, in list order, filed under each blend pass they may draw in (the index is the blend's in
  // blendTypeRenderOrder), so a pass visits only the shots that draw in it.
  struct RenderQueue {
    Array<Vec<StgShotObject *>, BLEND_COUNT> byBlend;
    bool empty = true;
  };

protected:
  StgStageController *stageController_;

  Box<StgShotDataList> listPlayerShotData_;
  Box<StgShotDataList> listEnemyShotData_;

  std::list<Rc<StgShotObject>> listObj_;
  Vec<RenderQueue> listRenderQueuePlayer_; // one for each render pri
  Vec<RenderQueue> listRenderQueueEnemy_;  // one for each render pri

  std::bitset<(int)TypeDelete::_Max> listDeleteEventEnable_;

  irect rcDeleteClip_;

  D3DTEXTUREFILTERTYPE filterMin_;
  D3DTEXTUREFILTERTYPE filterMag_;

  // What the shots draw (StgShotObject::_DefaultShotRender)
  danmakufu::QuadBatchPool quadBatches_;
  danmakufu::StripBatchPool stripBatches_; // curve laser bodies

public:
  StgShotManager(StgStageController *stageController);
  virtual ~StgShotManager();

  void Render(u16 subLayer);
  void LoadRenderQueue();
  size_t GetRenderQueueCount() const { return listRenderQueueEnemy_.size(); } // the sub-layers Render() knows

  // The bit of a blend's pass in StgShotObject::GetRenderBlendMask(); 0 for a blend no pass draws
  static u8 BlendPassBit(BlendMode blend);

  danmakufu::QuadBatchPool &GetQuadBatches() { return quadBatches_; }
  danmakufu::StripBatchPool &GetStripBatches() { return stripBatches_; }

  void RegistIntersectionTarget();

  void AddShot(Rc<StgShotObject> obj);

  StgShotDataList *GetPlayerShotDataList() { return listPlayerShotData_.get(); }

  StgShotDataList *GetEnemyShotDataList() { return listEnemyShotData_.get(); }

  bool LoadPlayerShotData(const String &path, bool bReload = false);
  bool LoadEnemyShotData(const String &path, bool bReload = false);

  void SetShotDeleteClip(const irect &clip) { rcDeleteClip_ = clip; }

  irect *GetShotDeleteClip() { return &rcDeleteClip_; }

  void SetTextureFilter(D3DTEXTUREFILTERTYPE min, D3DTEXTUREFILTERTYPE mag) {
    filterMin_ = min;
    filterMag_ = mag;
  }

  D3DTEXTUREFILTERTYPE GetTextureFilterMin() { return filterMin_; }

  D3DTEXTUREFILTERTYPE GetTextureFilterMag() { return filterMag_; }

  void DeleteInCircle(int typeDelete, int typeTo, int typeOwner, int cx, int cy, Option<int> radius);
  Vec<int> GetShotIdInCircle(int typeOwner, int cx, int cy, Option<int> radius);
  size_t GetShotCount(int typeOwner);

  size_t GetShotCountAll() { return listObj_.size(); }

  void SetDeleteEventEnable(TypeDelete type, bool bEnable);

  bool IsDeleteEventEnable(TypeDelete bit) { return listDeleteEventEnable_[(int)bit]; }
};

namespace danmakufu::stg {
struct ShotSheet;
}

//*******************************************************************
// StgShotDataList
//*******************************************************************
class StgShotDataList {
protected:
  BTreeMap<String, std::list<Box<StgShotVertexBufferContainer>>> mapVertexBuffer_;
  Vec<Box<StgShotData>> listData_;

  int defaultDelayData_;
  D3DCOLOR defaultDelayColor_;

  void _AddSheet(const danmakufu::stg::ShotSheet &sheet, BTreeMap<int, Box<StgShotData>> &mapData);
  void _ScanShot(BTreeMap<int, Box<StgShotData>> &mapData, Scanner &scanner);
  static void _ScanAnimation(StgShotData *shotData, Scanner &scanner);

  void _LoadVertexBuffers(const String &name, Rc<Texture> texture, const Vec<StgShotData *> &listAddData);

public:
  StgShotDataList();
  virtual ~StgShotDataList();

  StgShotData *GetData(int id) { return (id >= 0 && id < listData_.size()) ? listData_[id].get() : nullptr; }

  bool AddShotDataList(const String &path, bool bReload);
};

// One frame of a shot graphic, complete before StgShotData keeps a list of them
struct StgShotDataFrame {
  StgShotDataList *listShotData_;

  // Only holds the frame's texture now - the old baked-per-frame D3D9 vertex buffer
  // (VERTEX_TLX quads in a shared VertexBuffer, indexed by vertexOffset_) is gone; Sprite2D/
  // MeshPrimitive2D build their own vertices from rcSrc_/rcDst_ at record() time instead.
  StgShotVertexBufferContainer *pVertexBuffer_;

  irect rcSrc_;
  rect rcDst_;

  size_t frame_;

public:
  StgShotDataFrame();

  irect *GetSourceRect() { return &rcSrc_; }

  rect *GetDestRect() { return &rcDst_; }

  StgShotVertexBufferContainer *GetVertexBufferContainer() { return pVertexBuffer_; }

  static rect LoadDestRect(irect *src);
};

//*******************************************************************
// StgShotData
//*******************************************************************
class StgShotData {
  friend StgShotDataList;

private:
  StgShotDataList *listShotData_;

  BlendMode typeRender_;
  BlendMode typeDelayRender_;

  int alpha_;

  int idDefaultDelay_;
  D3DCOLOR colorDelay_;

  Vec<StgShotDataFrame> listFrame_;
  size_t totalFrame_;

  Vec<DxCircle> listCol_;
  Vec<DxRoundedBox> listBox_; // collision_rect / collision_capsule, in the same coordinates as listCol_

  double angularVelocityMin_;
  double angularVelocityMax_;
  bool bFixedAngle_;

public:
  StgShotData(StgShotDataList *listShotData);
  virtual ~StgShotData();

  StgShotDataList *GetShotDataList() { return listShotData_; }

  BlendMode GetRenderType() { return typeRender_; }

  BlendMode GetDelayRenderType() { return typeDelayRender_; }

  int GetAlpha() { return alpha_; }

  int GetDefaultDelayID() { return idDefaultDelay_; }

  D3DCOLOR GetDelayColor() { return colorDelay_; }

  StgShotDataFrame *GetFrame(size_t frame);

  size_t GetFrameCount() { return listFrame_.size(); }

  const Vec<DxCircle> &GetIntersectionCircleList() { return listCol_; }

  const Vec<DxRoundedBox> &GetIntersectionBoxList() { return listBox_; }

  double GetAngularVelocityMin() { return angularVelocityMin_; }

  double GetAngularVelocityMax() { return angularVelocityMax_; }

  bool IsFixedAngle() { return bFixedAngle_; }
};

//*******************************************************************
// StgShotVertexBufferContainer
//	Formerly a baked D3D9 vertex-buffer pool (up to MAX_DATA=2048 quads per buffer); now just
//	a named texture holder shared by every StgShotData/StgItemData frame loaded from the same
//	image file (see StgShotDataList::_LoadVertexBuffers / StgItemDataList's equivalent).
//*******************************************************************
class StgShotVertexBufferContainer {
  friend StgShotDataList;

private:
  String name_;
  Rc<Texture> texture_;

public:
  StgShotVertexBufferContainer(const String &name) : name_(name) {}

  void SetTexture(Rc<Texture> texture) { texture_ = texture; }

  const Rc<Texture> &GetTexture() const { return texture_; }
};

// One step of a shot's transform list (ObjShot_SetTransform...), complete before StgShotObject keeps a list of them
struct StgShotPatternTransform {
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
// StgShotObject
//*******************************************************************
class StgShotObject : public DxScriptShaderObject, public StgMoveObject, public StgIntersectionObject {
protected:
  using TypeDelete = StgShotManager::TypeDelete;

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
    D3DCOLOR colorRep;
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
  std::weak_ptr<StgShotObject> pOwnReference_;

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
    std::size_t operator()(const std::weak_ptr<StgEnemyObject> &k) const {
      return std::hash<StgEnemyObject *>{}(k.lock().get());
    }
  };

  struct _WeakPtrEqual {
    bool operator()(const std::weak_ptr<StgEnemyObject> &a, const std::weak_ptr<StgEnemyObject> &b) const {
      return a.lock().get() == b.lock().get();
    }
  };

public:
  uint32_t frameEnemyHitInvalid_;
  std::unordered_map<std::weak_ptr<StgEnemyObject>, uint32_t, _WeakPtrHasher, _WeakPtrEqual> mapEnemyHitCooldown_;

  bool bRequestedPlayerDeleteEvent_;
  double damage_;
  double life_;

  bool bAutoDelete_;
  bool bEraseShot_;
  bool bSpellFactor_;
  bool bSpellResist_;
  int hitCount_ = 0; // how many frames this shot touched an enemy
  bool staleHit_ = false; // see ConsumeStaleHit()
  Vec<DxCircle> overrideCircles_; // ObjShot_SetIntersectionCircleA1/A2: circles of the script's own instead of the graphic's
  Vec<DxRoundedBox> overrideBoxes_; // ... and its own rectangles and capsules; any of either replaces the graphic's shapes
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
  Box<danmakufu::stg::ProgramBinding> program_;
  bool bGrazeable_ = true;

public:

public:
  StgShotData *_GetShotData() { return _GetShotData(idShotData_); }

  StgShotData *_GetShotData(int id);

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
  inline void _DefaultShotRender(
    StgShotData *shotData, StgShotDataFrame *shotFrame, float posX, float posY, float angleZ, float scaleX,
    float scaleY, D3DCOLOR color, BlendMode blend
  );

protected:
  std::list<StgShotPatternTransform> listTransformationShotAct_;
  int timerTransform_;
  int timerTransformNext_;

  void _ProcessTransformAct();

public:
  StgShotObject(StgStageController *stageController);
  virtual ~StgShotObject();

  virtual void Clone(DxScriptObjectBase *src);

  virtual bool HasNormalRendering() { return false; }

  virtual void Work();

  virtual void Activate() {}

  virtual void Render() {};
  virtual void Render(BlendMode targetBlend) = 0;
  // The blend passes (StgShotManager::BlendPassBit) in which Render(BlendMode) may draw this frame. Render(BlendMode) is
  // only called for those, so a shot must never leave out one it draws in; every pass is the safe answer.
  virtual u8 GetRenderBlendMask() { return 0xff; }

  virtual void SetRenderTarget(Rc<Texture> texture) { renderTarget_ = texture; }

  virtual void DeleteImmediate();
  virtual void ConvertToItem();

  virtual void Intersect(StgIntersectionTarget *ownTarget, StgIntersectionTarget *otherTarget);

  virtual void ClearShotObject() { ClearIntersectionRelativeTarget(); }

  virtual void RegistIntersectionTarget() = 0;

  virtual void SetX(float x) {
    position[0] = x;
    DxScriptRenderObject::SetX(x);
  }

  virtual void SetY(float y) {
    position[1] = y;
    DxScriptRenderObject::SetY(y);
  }

  virtual void SetColor(int r, int g, int b);
  virtual void SetAlpha(int alpha);

  virtual void SetRenderState() {}

  void SetTransformList(const std::list<StgShotPatternTransform> &listTransform) {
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

  // A bullet program (Stg/StgProgram.hpp) drives this shot, or null
  danmakufu::stg::ProgramBinding *GetProgram() { return program_.get(); }
  // Out of the auto-delete area (or back in): true if a program's leave() hook takes over the deletion (after collision, once per exit)
  bool _LeaveByProgram(bool outside);
  void SetProgram(Box<danmakufu::stg::ProgramBinding> program);
  // The player grazed it this frame (StgPlayerObject counts the graze)
  void NotifyGrazed();
  // GRAZEABLE of a program: false keeps the player from grazing it
  bool IsGrazeable() const { return bGrazeable_; }
  void SetGrazeable(bool grazeable) { bGrazeable_ = grazeable; }
  // Fading out after SetFadeDelete
  bool IsFading() const { return frameFadeDelete_ >= 0; }
  D3DCOLOR GetColor() const { return color_; }

  void SetPenetrateShotEnable(bool enable) { bPenetrateShot_ = enable; }

  bool GetPenetrateShotEnable() { return bPenetrateShot_; }

  void SetEnemyIntersectionInvalidFrame(uint32_t frame) { frameEnemyHitInvalid_ = frame; }

  uint32_t GetEnemyIntersectionInvalidFrame() { return frameEnemyHitInvalid_; }

  // Returns true if obj is on hit cooldown
  bool CheckEnemyHitCooldownExists(std::weak_ptr<StgEnemyObject> obj);
  void AddEnemyHitCooldown(std::weak_ptr<StgEnemyObject> obj, uint32_t time);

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
    overrideCircles_.push_back(DxCircle(x, y, radius));
  }

  void SetOverrideBox(const DxRoundedBox &box, const bool add) {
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

//*******************************************************************
// StgNormalShotObject
//*******************************************************************
class StgNormalShotObject : public StgShotObject {
  friend StgShotObject;

protected:
  double angularVelocity_;
  bool bFixedAngle_;

  void _AddIntersectionRelativeTarget();
  // The rectangles and capsules of GetIntersectionTargetList_NoVector, in the slots from `first` on
  void _SetBoxTargets(const Vec<DxRoundedBox> &boxes, bool own, size_t first, float scale);
  // From a graphic's coordinates (x to its right, y to its top, as ph3 has them) to the stage's, as the shot is turned
  vec2 _TurnedOffset(float x, float y) const { return vec2{x * move_.x + y * move_.y, x * move_.y - y * move_.x}; }
  virtual void _SendDeleteEvent(TypeDelete type);

public:
  StgNormalShotObject(StgStageController *stageController);
  virtual ~StgNormalShotObject();

  virtual void Clone(DxScriptObjectBase *src);

  virtual void Work();
  virtual void Render(BlendMode targetBlend);
  virtual u8 GetRenderBlendMask();

  virtual void ClearShotObject() { ClearIntersectionRelativeTarget(); }

  virtual void RegistIntersectionTarget() {
    if (!bUserIntersectionMode_) _AddIntersectionRelativeTarget();
  }

  virtual IntersectionListType GetIntersectionTargetList();
  virtual bool GetIntersectionTargetList_NoVector(StgShotData *shotData);

  virtual void SetShotDataID(int id);

  void SetGraphicAngularVelocity(double agv) { angularVelocity_ = agv; }
  double GetGraphicAngularVelocity() const { return angularVelocity_; }

  void SetFixedAngle(bool fix) { bFixedAngle_ = fix; }
};

//*******************************************************************
// StgLaserObject(レーザー基本部)
//*******************************************************************
class StgLaserObject : public StgShotObject {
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
  StgLaserObject(StgStageController *stageController);

  virtual void Clone(DxScriptObjectBase *src);

  virtual void ClearShotObject() { ClearIntersectionRelativeTarget(); }

  virtual void RegistIntersectionTarget() {
    if (!bUserIntersectionMode_) _AddIntersectionRelativeTarget();
  }

  virtual IntersectionListType GetIntersectionTargetList();

  virtual bool GetIntersectionTargetList_NoVector(StgShotData *shotData) { return false; }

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
// StgLooseLaserObject
//*******************************************************************
class StgLooseLaserObject : public StgLaserObject {
protected:
  Math::DVec2 posTail_;
  vec2 posOrigin_{};

  double currentLength_;

  virtual void _DeleteInAutoClip();
  virtual void _Move();
  virtual void _SendDeleteEvent(TypeDelete type);

public:
  StgLooseLaserObject(StgStageController *stageController);

  virtual void Clone(DxScriptObjectBase *src);

  virtual void Work();
  virtual void Render(BlendMode targetBlend);

  virtual bool GetIntersectionTargetList_NoVector(StgShotData *shotData);

  virtual void SetX(float x) {
    StgShotObject::SetX(x);
    posTail_[0] = x;
  }

  virtual void SetY(float y) {
    StgShotObject::SetY(y);
    posTail_[1] = y;
  }
};

//*******************************************************************
// StgStraightLaserObject (as opposed to StgGayLaserObject)
//*******************************************************************
class StgStraightLaserObject : public StgLaserObject {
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
  StgStraightLaserObject(StgStageController *stageController);

  virtual void Clone(DxScriptObjectBase *src);

  virtual void Work();
  virtual void Render(BlendMode targetBlend);

  virtual bool GetIntersectionTargetList_NoVector(StgShotData *shotData);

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

//*******************************************************************
// StgCurveLaserObject (curvy lasers)
//*******************************************************************
class StgCurveLaserObject : public StgLaserObject {
public:
  struct LaserNode {
    StgCurveLaserObject *parent;
    vec2 pos{};
    vec2 vertOff[2];
    D3DCOLOR color;
    float widthMul = 1.0f;
  };

  // The nodes, the newest first (index 0), in one ring of storage: once the laser is at its full length a new node takes
  // the oldest one's place, so moving allocates nothing and the nodes stay next to each other in memory.
  class NodeRing {
    Vec<LaserNode> slots_; // all of them hold nodes or are free; the ring's capacity
    size_t head_ = 0;      // the newest node's slot
    size_t count_ = 0;

    [[nodiscard]] size_t _Slot(const size_t index) const {
      const size_t slot = head_ + index;
      return slot < slots_.size() ? slot : slot - slots_.size();
    }

  public:
    [[nodiscard]] size_t size() const { return count_; }
    [[nodiscard]] bool empty() const { return count_ == 0; }

    LaserNode &operator[](const size_t index) { return slots_[_Slot(index)]; }
    const LaserNode &operator[](const size_t index) const { return slots_[_Slot(index)]; }

    // `node` becomes the newest; the oldest ones past `maxCount` are dropped (as the list's push_front + pop_back did)
    void PushFront(const LaserNode &node, size_t maxCount);
  };

  enum { MAP_NORMAL, MAP_CAPPED };

protected:
  NodeRing listPosition_;
  // The body is a triangle strip (2 vertices a node) the shot manager's StripBatchPool draws, built directly in world space
  // each frame - see StgCurveLaserObject::Render. Its single-quad delay/spawn-flash effect goes through
  // StgShotObject::_DefaultShotRender like every other shot's quad.
  Vec<float> listRectIncrement_;

  float posXO_;
  float posYO_;

  float tipDecrement_;
  bool bCap_;

  vec2 posOrigin_{};

  virtual void _DeleteInAutoClip();
  virtual void _Move();
  virtual void _SendDeleteEvent(TypeDelete type);

public:
  StgCurveLaserObject(StgStageController *stageController);

  virtual void Clone(DxScriptObjectBase *src);

  virtual void Work();
  virtual void Render(BlendMode targetBlend);

  virtual bool GetIntersectionTargetList_NoVector(StgShotData *shotData);

  void SetTipDecrement(float dec) { tipDecrement_ = dec; }

  void SetTipCapping(bool enable) { bCap_ = enable; }

  LaserNode CreateNode(const vec2 &pos, const vec2 &rFac, float widthMul, D3DCOLOR col = 0xffffffff);
  [[nodiscard]] size_t GetNodeCount() const { return listPosition_.size(); }
  // The node `index` places from the head (0 = the newest); nullptr when there is no such node.
  LaserNode *GetNodeAt(size_t index);
  // `node` becomes the newest (index 0); the oldest ones past the laser's length are dropped
  void PushNode(const LaserNode &node);
};

//*******************************************************************
// StgShotPatternGeneratorObject (ECL-style bullets firing)
//*******************************************************************
class StgShotPatternGeneratorObject : public DxScriptObjectBase, public StgObjectBase {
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
  std::weak_ptr<StgMoveObject> parent_;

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

  Vec<StgShotPatternTransform> listTransformation_;

public:
  StgShotPatternGeneratorObject(StgStageController *stageController);

  virtual void Clone(DxScriptObjectBase *src);

  virtual void Render() {}

  virtual void SetRenderState() {}

  void AddTransformation(StgShotPatternTransform &entry) { listTransformation_.push_back(entry); }

  void SetTransformation(size_t off, StgShotPatternTransform &entry);

  void ClearTransformation() { listTransformation_.clear(); }

  void SetParent(Rc<StgMoveObject> obj) { parent_ = obj; }

  void FireSet(void *scriptData, StgStageController *controller, Vec<int> *idVector);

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
