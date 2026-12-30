#pragma once

#include "Graphics/Vertex.hpp"
#include "Stg/StgCommon.hpp"

namespace danmakufu {
class ParticleList2D;
}

class StgIntersectionManager;
class StgIntersectionSpace;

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
    SHAPE_BOX = 2, // a rounded box: rectangles and capsules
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
  const StgIntersectionObject *ownerKey_ = nullptr; // set by SetOwner: whom obj_ already refers to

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

  const std::weak_ptr<StgIntersectionObject> &GetObject() const { return obj_; }

  void SetObject(std::weak_ptr<StgIntersectionObject> obj) {
    if (obj.expired()) return;
    obj_ = std::move(obj);
    ownerKey_ = nullptr;
  }

  // The same for a hit area its owner refreshes every frame (shots): the reference is only taken when the owner changes,
  // since copying a weak_ptr costs several atomic operations. `ref` must be alive and refer to `owner`.
  template <class T> void SetOwner(const StgIntersectionObject *owner, const std::weak_ptr<T> &ref) {
    if (ownerKey_ == owner) return;
    obj_ = ref;
    ownerKey_ = owner;
  }

  // int GetMortonNumber() { return mortonNo_; }
  // void SetMortonNumber(int no) { mortonNo_ = no; }
  void ClearObjectIntersectedIdList();

  virtual String infoAsString();
};

class StgIntersectionTarget_Circle : public StgIntersectionTarget {
  friend StgIntersectionManager;
  geometry::Circle circle_;

public:
  StgIntersectionTarget_Circle() { shape_ = Shape::SHAPE_CIRCLE; }

  virtual ~StgIntersectionTarget_Circle() {}

  virtual void SetIntersectionSpace() { StgIntersectionTarget::SetIntersectionSpace(circle_.GetBounds()); }

  geometry::Circle &GetCircle() { return circle_; }

  void SetCircle(const geometry::Circle &circle) {
    circle_ = circle;
    SetIntersectionSpace();
  }
};

class StgIntersectionTarget_Line : public StgIntersectionTarget {
  friend StgIntersectionManager;
  geometry::WidthLine line_;

public:
  StgIntersectionTarget_Line() { shape_ = Shape::SHAPE_LINE; }

  virtual ~StgIntersectionTarget_Line() {}

  virtual void SetIntersectionSpace() { StgIntersectionTarget::SetIntersectionSpace(line_.GetBounds()); }

  geometry::WidthLine &GetLine() { return line_; }

  void SetLine(const geometry::WidthLine &line) {
    line_ = line;
    SetIntersectionSpace();
  }
};

class StgIntersectionTarget_Box : public StgIntersectionTarget {
  friend StgIntersectionManager;
  geometry::RoundedBox box_;

public:
  StgIntersectionTarget_Box() { shape_ = Shape::SHAPE_BOX; }

  virtual ~StgIntersectionTarget_Box() {}

  virtual void SetIntersectionSpace() { StgIntersectionTarget::SetIntersectionSpace(box_.GetBounds()); }

  geometry::RoundedBox &GetBox() { return box_; }

  void SetBox(const geometry::RoundedBox &box) {
    box_ = box;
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

  bool bRenderIntersection_;
  u16 visualizerRenderSubLayer_;
  Box<danmakufu::ParticleList2D> hitboxList_; // made on first use
  Vec<danmakufu::InstanceData> hitboxes_;     // what the last Work() tested, kept for every draw until the next one

  void SnapshotHitboxes();

  // The lists hold plain pointers. A shot owns its hit areas and outlives the Work() that tests them; every other target may
  // be owned by nobody but the lists, so a reference to it is kept here until the Work() that tested it is over.
  Vec<Rc<StgIntersectionTarget>> retained_;
  Vec<Rc<StgIntersectionTarget>> retiring_; // those of the running Work()

  // Enters the target in the lists its type belongs to; false if it went into none (off the screen, ownerless)
  bool Route(StgIntersectionTarget *target);
  void AddEnemyTargetPoint(StgIntersectionTarget *target);

public:
  // What the last Work() did, for --collision-stats
  struct WorkStats {
    float pairUs = 0;
    float hitUs = 0;
    float clearUs = 0;
    size_t targets = 0;
    size_t candidates = 0;
    size_t hits = 0;
  };

private:
  WorkStats lastWork_;

public:
  StgIntersectionManager();
  virtual ~StgIntersectionManager();

  void Work();
  void RenderVisualizer();

  const WorkStats &GetLastWorkStats() const { return lastWork_; }

  void SetEnableVisualizer(bool b) { bRenderIntersection_ = b; }

  bool IsEnableVisualizer() const { return bRenderIntersection_; }

  // Renders on RenderLayer::World at this sub-layer. No more numeric priority space to derive a
  // default from (see StgStageController::Initialize) - callers should pick a value relative to
  // StgStageInformation::GetShotObjectSubLayer()/GetItemObjectSubLayer().
  void SetVisualizerRenderSubLayer(u16 subLayer) { visualizerRenderSubLayer_ = subLayer; }

  u16 GetVisualizerRenderSubLayer() const { return visualizerRenderSubLayer_; }

  void AddTarget(const Rc<StgIntersectionTarget> &target);
  // AddTarget without keeping a reference, for a shot's own hit area. Only between StgShotManager::RegistIntersectionTarget
  // and the Work() that follows it: the shot manager holds the shot until its next Work().
  void AddShotTarget(StgIntersectionTarget *target) { Route(target); }
  void AddEnemyTargetToShot(const Rc<StgIntersectionTarget> &target);
  void AddEnemyTargetToPlayer(const Rc<StgIntersectionTarget> &target);

  Vec<StgIntersectionTargetPoint> *GetAllEnemyTargetPoint() { return &listEnemyTargetPoint_; }

  static bool IsIntersected(StgIntersectionTarget *target1, StgIntersectionTarget *target2);
};

// One list pair of the intersection manager: every target of one side is tested against every target of the other
class StgIntersectionSpace {
public:
  // The bounding box sits beside the pointer, so finding pairs reads only the list itself
  struct Entry {
    rect box;
    StgIntersectionTarget *target;
  };
  typedef Vec<Entry> ListTarget;
  typedef Array<StgIntersectionTarget *, 2> TargetCheckListPair;

protected:
  rect spaceRect_;

  std::pair<ListTarget, ListTarget> pairTargetList_;
  Vec<TargetCheckListPair> candidates_; // kept from frame to frame, so it is not allocated anew

public:
  explicit StgIntersectionSpace(rect spaceRect);

  size_t CountTarget() const { return pairTargetList_.first.size() + pairTargetList_.second.size(); }

  bool RegistTarget(ListTarget &list, StgIntersectionTarget *target);

  bool RegistTargetA(StgIntersectionTarget *target) { return RegistTarget(pairTargetList_.first, target); }

  bool RegistTargetB(StgIntersectionTarget *target) { return RegistTarget(pairTargetList_.second, target); }

  void ClearTarget();

  void AppendTargets(Vec<StgIntersectionTarget *> &out) const;

  // The pairs whose bounding boxes overlap, {A, B}; the longer list is the outer one, which fixes the order the hits are
  // answered in. Valid until the next call.
  const Vec<TargetCheckListPair> &CreateIntersectionCheckList();
};

class StgIntersectionObject {
public:
  using IntersectionPairType = std::pair<bool, Rc<StgIntersectionTarget>>;
  using IntersectionListType = Vec<IntersectionPairType>;

  static IntersectionPairType CreateEmptyIntersection() {
    return std::make_pair<bool, Rc<StgIntersectionTarget>>(false, nullptr);
  }

  // Which side an enemy's attached hit area meets: both (the classic ObjEnemy_AddIntersectionCircleA), only the player's shots
  // and spells (a hurtbox), or only the player's body. Other objects only use Both.
  enum class HitRoute : u8 { Both, ToShot, ToPlayer };

private:
  struct IntersectionRelativeTarget {
    geometry::Shape *orgShape;
    rect orgIntersectionRect;
    Rc<StgIntersectionTarget> relTarget;
    HitRoute route{HitRoute::Both};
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

  void AddIntersectionRelativeTarget(Rc<StgIntersectionTarget> target, HitRoute route = HitRoute::Both);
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