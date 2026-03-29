#pragma once

#include "../../GcLib/pch.h"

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

  DxRect<LONG> intersectionSpace_;

public:
  StgIntersectionTarget();

  virtual ~StgIntersectionTarget() {}

  const DxRect<LONG> &GetIntersectionSpaceRect() const { return intersectionSpace_; }

  void SetIntersectionSpace(const DxRect<LONG> &rect) { intersectionSpace_ = rect; }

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

  virtual std::wstring GetInfoAsString();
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

  std::vector<unique_ptr<StgIntersectionSpace>> listSpace_;
  std::vector<StgIntersectionTargetPoint> listEnemyTargetPoint_;
  std::vector<StgIntersectionTargetPoint> listEnemyTargetPointNext_;

  std::shared_ptr<DxScriptParticleListObject2D> objIntersectionVisualizerCircle_;
  std::shared_ptr<DxScriptPrimitiveObject2D> objIntersectionVisualizerLine_;
  size_t countCircleInstance_;
  size_t countLineVertex_;

  bool bRenderIntersection_;
  int visualizerRenderPri_;
  shared_ptr<Shader> shaderVisualizerCircle_;
  shared_ptr<Shader> shaderVisualizerLine_;

  CriticalSection lock_;

public:
  StgIntersectionManager();
  virtual ~StgIntersectionManager();

  void Work();
  void RenderVisualizer();

  void SetEnableVisualizer(bool b) { bRenderIntersection_ = b; }

  bool IsEnableVisualizer() const { return bRenderIntersection_; }

  void SetVisualizerRenderPriority(int pri) { visualizerRenderPri_ = pri; }

  int GetVisualizerRenderPriority() const { return visualizerRenderPri_; }

  void AddTarget(std::shared_ptr<StgIntersectionTarget> target);
  void AddEnemyTargetToShot(std::shared_ptr<StgIntersectionTarget> target);
  void AddEnemyTargetToPlayer(std::shared_ptr<StgIntersectionTarget> target);

  std::vector<StgIntersectionTargetPoint> *GetAllEnemyTargetPoint() { return &listEnemyTargetPoint_; }

  static bool IsIntersected(StgIntersectionTarget *target1, StgIntersectionTarget *target2);

  CriticalSection &GetLock() { return lock_; }

  void AddVisualization(std::shared_ptr<StgIntersectionTarget> &target);
};

class StgIntersectionCheckList {
  size_t count_;
  // std::vector<StgIntersectionTarget*> listTargetA_;
  // std::vector<StgIntersectionTarget*> listTargetB_;
  std::vector<std::pair<std::shared_ptr<StgIntersectionTarget>, std::shared_ptr<StgIntersectionTarget>>>
      listTargetPair_;

public:
  StgIntersectionCheckList();

  void Clear() { count_ = 0; }

  size_t GetCheckCount() const { return count_; }

  void AddTargetPair(std::shared_ptr<StgIntersectionTarget> &targetA, std::shared_ptr<StgIntersectionTarget> &targetB);

  const std::shared_ptr<StgIntersectionTarget> GetTargetA(size_t index) const { return listTargetPair_[index].first; }

  const std::shared_ptr<StgIntersectionTarget> GetTargetB(size_t index) const { return listTargetPair_[index].second; }
};

class StgIntersectionSpace {
  enum {
    TYPE_A = 0,
    TYPE_B = 1,
  };

public:
  typedef std::vector<std::shared_ptr<StgIntersectionTarget>> ListTarget;
  typedef std::array<StgIntersectionTarget *, 2> TargetCheckListPair;

protected:
  StgIntersectionManager *manager;

  DxRect<double> spaceRect_;

  std::pair<ListTarget, ListTarget> pairTargetList_;

public:
  StgIntersectionSpace(StgIntersectionManager *manager, DxRect<double> rect);

  size_t CountTarget() const { return pairTargetList_.first.size() + pairTargetList_.second.size(); }

  bool RegistTarget(ListTarget *pVec, std::shared_ptr<StgIntersectionTarget> &target);

  bool RegistTargetA(std::shared_ptr<StgIntersectionTarget> &target) {
    return RegistTarget(&pairTargetList_.first, target);
  }

  bool RegistTargetB(std::shared_ptr<StgIntersectionTarget> &target) {
    return RegistTarget(&pairTargetList_.second, target);
  }

  void ClearTarget();

  std::vector<TargetCheckListPair> CreateIntersectionCheckList();
};

class StgIntersectionObject {
public:
  using IntersectionPairType = std::pair<bool, std::shared_ptr<StgIntersectionTarget>>;
  using IntersectionListType = std::vector<IntersectionPairType>;

  static IntersectionPairType CreateEmptyIntersection() {
    return std::make_pair<bool, std::shared_ptr<StgIntersectionTarget>>(false, nullptr);
  }

private:
  struct IntersectionRelativeTarget {
    DxShapeBase *orgShape;
    DxRect<LONG> orgIntersectionRect;
    std::shared_ptr<StgIntersectionTarget> relTarget;
  };

protected:
  bool bIntersected_;
  size_t intersectedCount_;
  std::vector<std::weak_ptr<StgIntersectionObject>> listIntersectedID_;

  std::vector<IntersectionRelativeTarget> listRelativeTarget_;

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

  std::vector<std::weak_ptr<StgIntersectionObject>> &GetIntersectedIdList() { return listIntersectedID_; }

  void AddIntersectionRelativeTarget(std::shared_ptr<StgIntersectionTarget> target);
  void ClearIntersectionRelativeTarget();

  std::shared_ptr<StgIntersectionTarget> GetIntersectionRelativeTarget(size_t index) {
    return listRelativeTarget_[index].relTarget;
  }

  void UpdateIntersectionRelativeTarget(float posX, float posY, double angle);
  void RegistIntersectionRelativeTarget(StgIntersectionManager *manager);

  size_t GetIntersectionRelativeTargetCount() { return listRelativeTarget_.size(); }

  int GetDxScriptObjectID();

  virtual IntersectionListType GetIntersectionTargetList() { return IntersectionListType(); }
};

inline void StgIntersectionTarget::ClearObjectIntersectedIdList() {
  if (!obj_.expired()) obj_->ClearIntersectedIdList();
}

//*******************************************************************
// StgIntersectionTargetPoint
//*******************************************************************
class StgEnemyObject;

class StgIntersectionTargetPoint {
private:
  POINT pos_;
  std::weak_ptr<StgEnemyObject> ptrObject_;

public:
  POINT &GetPoint() { return pos_; }

  void SetPoint(POINT &pos) { pos_ = pos; }

  std::weak_ptr<StgEnemyObject> GetObjectRef() { return ptrObject_; }

  void SetObjectRef(std::weak_ptr<StgEnemyObject> id) { ptrObject_ = id; }
};