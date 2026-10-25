#pragma once

#include "StgCommon.hpp"

class StgIntersectionManager;
class StgIntersectionSpace;
class StgIntersectionCheckList;

class StgIntersectionObject;

//*******************************************************************
// StgIntersectionTarget
//*******************************************************************
class StgIntersectionTarget : public IStringInfo {
  friend StgIntersectionManager;

public:
  typedef enum : uint8_t {
    SHAPE_CIRCLE = 0,
    SHAPE_LINE = 1,
  } Shape;

  typedef enum : uint8_t {
    TYPE_PLAYER,
    TYPE_PLAYER_SHOT,
    TYPE_PLAYER_SPELL,
    TYPE_ENEMY,
    TYPE_ENEMY_SHOT,
  } Type;

protected:
  // int mortonNo_;
  Type typeTarget_;
  Shape shape_;
  std::weak_ptr<StgIntersectionObject> obj_;

  rect intersectionSpace_;

public:
  StgIntersectionTarget();

  virtual ~StgIntersectionTarget() {}

  const rect &GetIntersectionSpaceRect() const { return intersectionSpace_; }

  void SetIntersectionSpace(const rect &r) { intersectionSpace_ = r; }

  virtual void SetIntersectionSpace() = 0;

  Type GetTargetType() const { return typeTarget_; }

  void SetTargetType(Type type) { typeTarget_ = type; }

  Shape GetShape() const { return shape_; }

  std::weak_ptr<StgIntersectionObject> GetObject() { return obj_; }

  void SetObject(std::weak_ptr<StgIntersectionObject> obj) {
    if (!obj.expired()) obj_ = obj;
  }

  // int GetMortonNumber() { return mortonNo_; }
  // void SetMortonNumber(int no) { mortonNo_ = no; }
  void ClearObjectIntersectedIdList();

  virtual String infoAsString();
};

class StgIntersectionTarget_Circle : public StgIntersectionTarget {
  friend StgIntersectionManager;
  DxCircle circle_;

public:
  StgIntersectionTarget_Circle() { shape_ = Shape::SHAPE_CIRCLE; }

  virtual ~StgIntersectionTarget_Circle() {}

  virtual void SetIntersectionSpace() { StgIntersectionTarget::SetIntersectionSpace(circle_.GetBounds()); }

  DxCircle &GetCircle() { return circle_; }

  void SetCircle(const DxCircle &circle) {
    circle_ = circle;
    SetIntersectionSpace();
  }
};

class StgIntersectionTarget_Line : public StgIntersectionTarget {
  friend StgIntersectionManager;
  DxWidthLine line_;

public:
  StgIntersectionTarget_Line() { shape_ = Shape::SHAPE_LINE; }

  virtual ~StgIntersectionTarget_Line() {}

  virtual void SetIntersectionSpace() { StgIntersectionTarget::SetIntersectionSpace(line_.GetBounds()); }

  DxWidthLine &GetLine() { return line_; }

  void SetLine(const DxWidthLine &line) {
    line_ = line;
    SetIntersectionSpace();
  }
};

class StgIntersectionTargetPoint;

//*******************************************************************
// StgIntersectionManager
//*******************************************************************
class StgIntersectionManager {
private:
  enum {
    SPACE_PLAYER_ENEMY = 0,
    SPACE_PLAYERSHOT_ENEMY,
    SPACE_PLAYERSHOT_ENEMYSHOT,
  };

  Vec<Box<StgIntersectionSpace>> listSpace_;
  Vec<StgIntersectionTargetPoint> listEnemyTargetPoint_;
  Vec<StgIntersectionTargetPoint> listEnemyTargetPointNext_;

  Rc<DxScriptParticleListObject2D> objIntersectionVisualizerCircle_;
  Rc<DxScriptPrimitiveObject2D> objIntersectionVisualizerLine_;
  size_t countCircleInstance_;
  size_t countLineVertex_;

  bool bRenderIntersection_;
  u16 visualizerRenderSubLayer_;
  Rc<Program> shaderVisualizerCircle_;
  Rc<Program> shaderVisualizerLine_;

  Mutex lock_;

public:
  StgIntersectionManager();
  virtual ~StgIntersectionManager();

  void Work();
  void RenderVisualizer();

  void SetEnableVisualizer(bool b) { bRenderIntersection_ = b; }

  bool IsEnableVisualizer() const { return bRenderIntersection_; }

  // Renders on RenderLayer::World at this sub-layer. No more numeric priority space to derive a
  // default from (see StgStageController::Initialize) - callers should pick a value relative to
  // StgStageInformation::GetShotObjectSubLayer()/GetItemObjectSubLayer().
  void SetVisualizerRenderSubLayer(u16 subLayer) { visualizerRenderSubLayer_ = subLayer; }

  u16 GetVisualizerRenderSubLayer() const { return visualizerRenderSubLayer_; }

  void AddTarget(Rc<StgIntersectionTarget> target);
  void AddEnemyTargetToShot(Rc<StgIntersectionTarget> target);
  void AddEnemyTargetToPlayer(Rc<StgIntersectionTarget> target);

  Vec<StgIntersectionTargetPoint> *GetAllEnemyTargetPoint() { return &listEnemyTargetPoint_; }

  static bool IsIntersected(StgIntersectionTarget *target1, StgIntersectionTarget *target2);

  Mutex &GetLock() { return lock_; }

  void AddVisualization(Rc<StgIntersectionTarget> &target);
};

class StgIntersectionCheckList {
  size_t count_;
  // Vec<StgIntersectionTarget*> listTargetA_;
  // Vec<StgIntersectionTarget*> listTargetB_;
  Vec<std::pair<Rc<StgIntersectionTarget>, Rc<StgIntersectionTarget>>> listTargetPair_;

public:
  StgIntersectionCheckList();

  void Clear() { count_ = 0; }

  size_t GetCheckCount() const { return count_; }

  void AddTargetPair(Rc<StgIntersectionTarget> &targetA, Rc<StgIntersectionTarget> &targetB);

  const Rc<StgIntersectionTarget> GetTargetA(size_t index) const { return listTargetPair_[index].first; }

  const Rc<StgIntersectionTarget> GetTargetB(size_t index) const { return listTargetPair_[index].second; }
};

class StgIntersectionSpace {
  enum {
    TYPE_A = 0,
    TYPE_B = 1,
  };

public:
  typedef Vec<Rc<StgIntersectionTarget>> ListTarget;
  typedef Array<StgIntersectionTarget *, 2> TargetCheckListPair;

protected:
  StgIntersectionManager *manager;

  rect spaceRect_;

  std::pair<ListTarget, ListTarget> pairTargetList_;

public:
  StgIntersectionSpace(StgIntersectionManager *manager, rect spaceRect);

  size_t CountTarget() const { return pairTargetList_.first.size() + pairTargetList_.second.size(); }

  bool RegistTarget(ListTarget *pVec, Rc<StgIntersectionTarget> &target);

  bool RegistTargetA(Rc<StgIntersectionTarget> &target) { return RegistTarget(&pairTargetList_.first, target); }

  bool RegistTargetB(Rc<StgIntersectionTarget> &target) { return RegistTarget(&pairTargetList_.second, target); }

  void ClearTarget();

  Vec<TargetCheckListPair> CreateIntersectionCheckList();
};

class StgIntersectionObject {
public:
  using IntersectionPairType = std::pair<bool, Rc<StgIntersectionTarget>>;
  using IntersectionListType = Vec<IntersectionPairType>;

  static IntersectionPairType CreateEmptyIntersection() {
    return std::make_pair<bool, Rc<StgIntersectionTarget>>(false, nullptr);
  }

private:
  struct IntersectionRelativeTarget {
    DxShapeBase *orgShape;
    rect orgIntersectionRect;
    Rc<StgIntersectionTarget> relTarget;
  };

protected:
  bool bIntersected_;
  size_t intersectedCount_;
  Vec<std::weak_ptr<StgIntersectionObject>> listIntersectedID_;

  Vec<IntersectionRelativeTarget> listRelativeTarget_;

public:
  StgIntersectionObject();

  virtual ~StgIntersectionObject() {}

  void Copy(StgIntersectionObject *src);

  virtual void Intersect(StgIntersectionTarget *ownTarget, StgIntersectionTarget *otherTarget) = 0;

  void ClearIntersected() {
    bIntersected_ = false;
    intersectedCount_ = 0;
  }

  bool IsIntersected() { return bIntersected_; }

  void SetIntersected() {
    bIntersected_ = true;
    intersectedCount_++;
  }

  size_t GetIntersectedCount() { return intersectedCount_; }

  void ClearIntersectedIdList() { listIntersectedID_.clear(); }

  void AddIntersectedId(std::weak_ptr<StgIntersectionObject> obj) { listIntersectedID_.push_back(obj); }

  Vec<std::weak_ptr<StgIntersectionObject>> &GetIntersectedIdList() { return listIntersectedID_; }

  void AddIntersectionRelativeTarget(Rc<StgIntersectionTarget> target);
  void ClearIntersectionRelativeTarget();

  Rc<StgIntersectionTarget> GetIntersectionRelativeTarget(size_t index) { return listRelativeTarget_[index].relTarget; }

  void UpdateIntersectionRelativeTarget(float posX, float posY, double angle);
  void RegistIntersectionRelativeTarget(StgIntersectionManager *manager);

  size_t GetIntersectionRelativeTargetCount() { return listRelativeTarget_.size(); }

  int GetDxScriptObjectID();

  virtual IntersectionListType GetIntersectionTargetList() { return IntersectionListType(); }
};

inline void StgIntersectionTarget::ClearObjectIntersectedIdList() {
  if (auto obj = obj_.lock()) obj->ClearIntersectedIdList();
}

//*******************************************************************
// StgIntersectionTargetPoint
//*******************************************************************
class StgEnemyObject;

class StgIntersectionTargetPoint {
private:
  ivec2 pos_;
  std::weak_ptr<StgEnemyObject> ptrObject_;

public:
  ivec2 &GetPoint() { return pos_; }

  void SetPoint(ivec2 &pos) { pos_ = pos; }

  std::weak_ptr<StgEnemyObject> GetObjectRef() { return ptrObject_; }

  void SetObjectRef(std::weak_ptr<StgEnemyObject> id) { ptrObject_ = id; }
};