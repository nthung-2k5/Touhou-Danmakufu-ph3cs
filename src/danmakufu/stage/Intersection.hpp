#pragma once

#include "danmakufu/geometry/Intersect.hpp"
#include "danmakufu/graphics/Vertex.hpp"
#include "danmakufu/stage/Movement.hpp"
#include "danmakufu/utility/StringUtils.hpp"

namespace danmakufu {
class ParticleList2D;
}

namespace danmakufu::stage {
class IntersectionManager;
class IntersectionSpace;

class IntersectionObject;

//*******************************************************************
// IntersectionTarget
//*******************************************************************
class IntersectionTarget : public IStringInfo {
  friend IntersectionManager;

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
  std::weak_ptr<IntersectionObject> obj_;
  const IntersectionObject *ownerKey_ = nullptr; // set by SetOwner: whom obj_ already refers to

  rect intersectionSpace_;

public:
  IntersectionTarget();

  virtual ~IntersectionTarget() {}

  const rect &GetIntersectionSpaceRect() const { return intersectionSpace_; }

  void SetIntersectionSpace(const rect &r) { intersectionSpace_ = r; }

  virtual void SetIntersectionSpace() = 0;

  Type GetTargetType() const { return typeTarget_; }

  void SetTargetType(Type type) { typeTarget_ = type; }

  Shape GetShape() const { return shape_; }

  const std::weak_ptr<IntersectionObject> &GetObject() const { return obj_; }

  void SetObject(std::weak_ptr<IntersectionObject> obj) {
    if (obj.expired()) return;
    obj_ = std::move(obj);
    ownerKey_ = nullptr;
  }

  // The same for a hit area its owner refreshes every frame (shots): the reference is only taken when the owner changes,
  // since copying a weak_ptr costs several atomic operations. `ref` must be alive and refer to `owner`.
  template <class T> void SetOwner(const IntersectionObject *owner, const std::weak_ptr<T> &ref) {
    if (ownerKey_ == owner) return;
    obj_ = ref;
    ownerKey_ = owner;
  }

  // int GetMortonNumber() { return mortonNo_; }
  // void SetMortonNumber(int no) { mortonNo_ = no; }
  void ClearObjectIntersectedIdList();

  virtual String infoAsString();
};

class CircleTarget : public IntersectionTarget {
  friend IntersectionManager;
  geometry::Circle circle_;

public:
  CircleTarget() { shape_ = Shape::SHAPE_CIRCLE; }

  virtual ~CircleTarget() {}

  virtual void SetIntersectionSpace() { IntersectionTarget::SetIntersectionSpace(circle_.GetBounds()); }

  geometry::Circle &GetCircle() { return circle_; }

  void SetCircle(const geometry::Circle &circle) {
    circle_ = circle;
    SetIntersectionSpace();
  }
};

class LineTarget : public IntersectionTarget {
  friend IntersectionManager;
  geometry::WidthLine line_;

public:
  LineTarget() { shape_ = Shape::SHAPE_LINE; }

  virtual ~LineTarget() {}

  virtual void SetIntersectionSpace() { IntersectionTarget::SetIntersectionSpace(line_.GetBounds()); }

  geometry::WidthLine &GetLine() { return line_; }

  void SetLine(const geometry::WidthLine &line) {
    line_ = line;
    SetIntersectionSpace();
  }
};

class BoxTarget : public IntersectionTarget {
  friend IntersectionManager;
  geometry::RoundedBox box_;

public:
  BoxTarget() { shape_ = Shape::SHAPE_BOX; }

  virtual ~BoxTarget() {}

  virtual void SetIntersectionSpace() { IntersectionTarget::SetIntersectionSpace(box_.GetBounds()); }

  geometry::RoundedBox &GetBox() { return box_; }

  void SetBox(const geometry::RoundedBox &box) {
    box_ = box;
    SetIntersectionSpace();
  }
};

class IntersectionTargetPoint;

//*******************************************************************
// IntersectionManager
//*******************************************************************
class IntersectionManager {
private:
  enum {
    SPACE_PLAYER_ENEMY = 0,
    SPACE_PLAYERSHOT_ENEMY,
    SPACE_PLAYERSHOT_ENEMYSHOT,
  };

  Vec<Box<IntersectionSpace>> listSpace_;
  Vec<IntersectionTargetPoint> listEnemyTargetPoint_;
  Vec<IntersectionTargetPoint> listEnemyTargetPointNext_;

  bool bRenderIntersection_;
  u16 visualizerRenderSubLayer_;
  Box<danmakufu::ParticleList2D> hitboxList_; // made on first use
  Vec<danmakufu::InstanceData> hitboxes_;     // what the last Work() tested, kept for every draw until the next one

  void SnapshotHitboxes();

  // The lists hold plain pointers. A shot owns its hit areas and outlives the Work() that tests them; every other target may
  // be owned by nobody but the lists, so a reference to it is kept here until the Work() that tested it is over.
  Vec<Rc<IntersectionTarget>> retained_;
  Vec<Rc<IntersectionTarget>> retiring_; // those of the running Work()

  // Enters the target in the lists its type belongs to; false if it went into none (off the screen, ownerless)
  bool Route(IntersectionTarget *target);
  void AddEnemyTargetPoint(IntersectionTarget *target);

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
  IntersectionManager();
  virtual ~IntersectionManager();

  void Work();
  void RenderVisualizer();

  const WorkStats &GetLastWorkStats() const { return lastWork_; }

  void SetEnableVisualizer(bool b) { bRenderIntersection_ = b; }

  bool IsEnableVisualizer() const { return bRenderIntersection_; }

  // Renders on RenderLayer::World at this sub-layer. No more numeric priority space to derive a
  // default from (see StageController::Initialize) - callers should pick a value relative to
  // StageInfo::GetShotObjectSubLayer()/GetItemObjectSubLayer().
  void SetVisualizerRenderSubLayer(u16 subLayer) { visualizerRenderSubLayer_ = subLayer; }

  u16 GetVisualizerRenderSubLayer() const { return visualizerRenderSubLayer_; }

  void AddTarget(const Rc<IntersectionTarget> &target);
  // AddTarget without keeping a reference, for a shot's own hit area. Only between ShotManager::RegistIntersectionTarget
  // and the Work() that follows it: the shot manager holds the shot until its next Work().
  void AddShotTarget(IntersectionTarget *target) { Route(target); }
  void AddEnemyTargetToShot(const Rc<IntersectionTarget> &target);
  void AddEnemyTargetToPlayer(const Rc<IntersectionTarget> &target);

  Vec<IntersectionTargetPoint> *GetAllEnemyTargetPoint() { return &listEnemyTargetPoint_; }

  static bool IsIntersected(IntersectionTarget *target1, IntersectionTarget *target2);
};

// One list pair of the intersection manager: every target of one side is tested against every target of the other
class IntersectionSpace {
public:
  // The bounding box sits beside the pointer, so finding pairs reads only the list itself
  struct Entry {
    rect box;
    IntersectionTarget *target;
  };
  typedef Vec<Entry> ListTarget;
  typedef Array<IntersectionTarget *, 2> TargetCheckListPair;

protected:
  rect spaceRect_;

  std::pair<ListTarget, ListTarget> pairTargetList_;
  Vec<TargetCheckListPair> candidates_; // kept from frame to frame, so it is not allocated anew

  // From this many targets in the shorter list on, they are tested in blocks (measured: below it, setting up a block costs more)
  static constexpr usize MIN_BLOCK_TARGETS = 4;
  // The bounding boxes of a few targets, by coordinate
  struct BoxBlock {
    static constexpr usize SIZE = 16;
    Array<float, SIZE> minX, minY, maxX, maxY;
  };
  Vec<BoxBlock> blocks_; // of the shorter list; kept like candidates_

public:
  explicit IntersectionSpace(rect spaceRect);

  size_t CountTarget() const { return pairTargetList_.first.size() + pairTargetList_.second.size(); }

  bool RegistTarget(ListTarget &list, IntersectionTarget *target);

  bool RegistTargetA(IntersectionTarget *target) { return RegistTarget(pairTargetList_.first, target); }

  bool RegistTargetB(IntersectionTarget *target) { return RegistTarget(pairTargetList_.second, target); }

  void ClearTarget();

  void AppendTargets(Vec<IntersectionTarget *> &out) const;

  // The pairs whose bounding boxes overlap, {A, B}; the longer list is the outer one, which fixes the order the hits are
  // answered in. Valid until the next call.
  const Vec<TargetCheckListPair> &CreateIntersectionCheckList();
};

class IntersectionObject {
public:
  using IntersectionPairType = std::pair<bool, Rc<IntersectionTarget>>;
  using IntersectionListType = Vec<IntersectionPairType>;

  static IntersectionPairType CreateEmptyIntersection() {
    return std::make_pair<bool, Rc<IntersectionTarget>>(false, nullptr);
  }

  // Which side an enemy's attached hit area meets: both (the classic ObjEnemy_AddIntersectionCircleA), only the player's shots
  // and spells (a hurtbox), or only the player's body. Other objects only use Both.
  enum class HitRoute : u8 { Both, ToShot, ToPlayer };

private:
  struct IntersectionRelativeTarget {
    geometry::Shape *orgShape;
    rect orgIntersectionRect;
    Rc<IntersectionTarget> relTarget;
    HitRoute route{HitRoute::Both};
  };

protected:
  bool bIntersected_;
  size_t intersectedCount_;
  Vec<std::weak_ptr<IntersectionObject>> listIntersectedID_;

  Vec<IntersectionRelativeTarget> listRelativeTarget_;

public:
  IntersectionObject();

  virtual ~IntersectionObject() {}

  void Copy(IntersectionObject *src);

  virtual void Intersect(IntersectionTarget *ownTarget, IntersectionTarget *otherTarget) = 0;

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

  void AddIntersectedId(std::weak_ptr<IntersectionObject> obj) { listIntersectedID_.push_back(obj); }

  Vec<std::weak_ptr<IntersectionObject>> &GetIntersectedIdList() { return listIntersectedID_; }

  void AddIntersectionRelativeTarget(Rc<IntersectionTarget> target, HitRoute route = HitRoute::Both);
  void ClearIntersectionRelativeTarget();

  Rc<IntersectionTarget> GetIntersectionRelativeTarget(size_t index) { return listRelativeTarget_[index].relTarget; }

  void UpdateIntersectionRelativeTarget(float posX, float posY, double angle);
  void RegistIntersectionRelativeTarget(IntersectionManager *manager);

  size_t GetIntersectionRelativeTargetCount() { return listRelativeTarget_.size(); }

  int GetDxScriptObjectID();

  virtual IntersectionListType GetIntersectionTargetList() { return IntersectionListType(); }
};

inline void IntersectionTarget::ClearObjectIntersectedIdList() {
  if (auto obj = obj_.lock()) obj->ClearIntersectedIdList();
}

//*******************************************************************
// IntersectionTargetPoint
//*******************************************************************
class EnemyObject;

class IntersectionTargetPoint {
private:
  ivec2 pos_;
  std::weak_ptr<EnemyObject> ptrObject_;

public:
  ivec2 &GetPoint() { return pos_; }

  void SetPoint(ivec2 &pos) { pos_ = pos; }

  std::weak_ptr<EnemyObject> GetObjectRef() { return ptrObject_; }

  void SetObjectRef(std::weak_ptr<EnemyObject> id) { ptrObject_ = id; }
};
} // namespace danmakufu::stage
