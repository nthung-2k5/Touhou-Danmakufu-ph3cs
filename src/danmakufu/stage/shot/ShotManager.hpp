#pragma once

#include "danmakufu/core/Math.hpp"
#include "danmakufu/core/Types.hpp"
#include "danmakufu/graphics/RenderObject.hpp"
#include "danmakufu/graphics/RenderState.hpp"
#include "danmakufu/stage/Events.hpp"

namespace danmakufu::stage {
class StageController;
class ShotDataList;
class ShotVertexBufferContainer;
class ShotObject;

//*******************************************************************
// ShotManager
//*******************************************************************
class ShotManager {
  friend ShotVertexBufferContainer;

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
  static EventType _TypeDeleteToEventType(TypeDelete type);

  enum {
    SHOT_MAX = 10000,

    BLEND_COUNT = 8,
  };

protected:
  static Array<BlendMode, BLEND_COUNT> blendTypeRenderOrder;

  // The shots of one sub-layer, in list order, filed under each blend pass they may draw in (the index is the blend's in
  // blendTypeRenderOrder), so a pass visits only the shots that draw in it.
  struct RenderQueue {
    Array<Vec<ShotObject *>, BLEND_COUNT> byBlend;
    bool empty = true;
  };

protected:
  StageController *stageController_;

  Box<ShotDataList> listPlayerShotData_;
  Box<ShotDataList> listEnemyShotData_;

  std::list<Rc<ShotObject>> listObj_;
  Vec<RenderQueue> listRenderQueuePlayer_; // one for each render pri
  Vec<RenderQueue> listRenderQueueEnemy_;  // one for each render pri

  std::bitset<(int)TypeDelete::_Max> listDeleteEventEnable_;

  irect rcDeleteClip_;

  TextureFilter filterMin_;
  TextureFilter filterMag_;

  // What the shots draw (ShotObject::_DefaultShotRender)
  danmakufu::QuadBatchPool quadBatches_;
  danmakufu::StripBatchPool stripBatches_; // curve laser bodies

public:
  ShotManager(StageController *stageController);
  virtual ~ShotManager();

  void Render(u16 subLayer);
  void LoadRenderQueue();
  size_t GetRenderQueueCount() const { return listRenderQueueEnemy_.size(); } // the sub-layers Render() knows

  // The bit of a blend's pass in ShotObject::GetRenderBlendMask(); 0 for a blend no pass draws
  static u8 BlendPassBit(BlendMode blend);

  danmakufu::QuadBatchPool &GetQuadBatches() { return quadBatches_; }
  danmakufu::StripBatchPool &GetStripBatches() { return stripBatches_; }

  void RegistIntersectionTarget();

  void AddShot(Rc<ShotObject> obj);

  ShotDataList *GetPlayerShotDataList() { return listPlayerShotData_.get(); }

  ShotDataList *GetEnemyShotDataList() { return listEnemyShotData_.get(); }

  bool LoadPlayerShotData(const String &path, bool bReload = false);
  bool LoadEnemyShotData(const String &path, bool bReload = false);

  void SetShotDeleteClip(const irect &clip) { rcDeleteClip_ = clip; }

  irect *GetShotDeleteClip() { return &rcDeleteClip_; }

  void SetTextureFilter(TextureFilter min, TextureFilter mag) {
    filterMin_ = min;
    filterMag_ = mag;
  }

  TextureFilter GetTextureFilterMin() { return filterMin_; }

  TextureFilter GetTextureFilterMag() { return filterMag_; }

  void DeleteInCircle(int typeDelete, int typeTo, int typeOwner, int cx, int cy, Option<int> radius);
  Vec<int> GetShotIdInCircle(int typeOwner, int cx, int cy, Option<int> radius);
  size_t GetShotCount(int typeOwner);

  size_t GetShotCountAll() { return listObj_.size(); }

  void SetDeleteEventEnable(TypeDelete type, bool bEnable);

  bool IsDeleteEventEnable(TypeDelete bit) { return listDeleteEventEnable_[(int)bit]; }
};
} // namespace danmakufu::stage
