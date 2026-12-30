#pragma once

#include "danmakufu/core/Types.hpp"
#include "danmakufu/graphics/ArgbColor.hpp"
#include "danmakufu/script/ScriptObject.hpp"
#include "danmakufu/stage/shot/Laser.hpp"
#include "danmakufu/stage/shot/ShotData.hpp"

namespace danmakufu::stage {
//*******************************************************************
// CurveLaserObject (curvy lasers)
//*******************************************************************
class CurveLaserObject : public LaserObject {
public:
  struct LaserNode {
    CurveLaserObject *parent;
    vec2 pos{};
    vec2 vertOff[2];
    ArgbColor color;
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
  // each frame - see CurveLaserObject::Render. Its single-quad delay/spawn-flash effect goes through
  // ShotObject::_DefaultShotRender like every other shot's quad.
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
  CurveLaserObject(StageController *stageController);

  virtual void Clone(script::ObjectBase *src);

  virtual void Work();
  virtual void Render(BlendMode targetBlend);

  virtual bool GetIntersectionTargetList_NoVector(ShotData *shotData);

  void SetTipDecrement(float dec) { tipDecrement_ = dec; }

  void SetTipCapping(bool enable) { bCap_ = enable; }

  LaserNode CreateNode(const vec2 &pos, const vec2 &rFac, float widthMul, ArgbColor col = 0xffffffff);
  [[nodiscard]] size_t GetNodeCount() const { return listPosition_.size(); }
  // The node `index` places from the head (0 = the newest); nullptr when there is no such node.
  LaserNode *GetNodeAt(size_t index);
  // `node` becomes the newest (index 0); the oldest ones past the laser's length are dropped
  void PushNode(const LaserNode &node);
};
} // namespace danmakufu::stage
