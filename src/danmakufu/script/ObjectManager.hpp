#pragma once

#include "danmakufu/graphics/ArgbColor.hpp"
#include "danmakufu/graphics/RenderLayer.hpp"
#include "danmakufu/graphics/RenderObject.hpp"
#include "danmakufu/graphics/Shader.hpp"
#include "danmakufu/script/ScriptObject.hpp"

namespace danmakufu::script {
class ObjectManager;

// Sound scripting (ObjSound_*, PlayBGM/PlaySE, ...) is removed: the old DirectSound-based
// SoundPlayer/SoundSourceData/DirectSoundManager no longer exist; the audio system is being rebuilt
// on Audio/AudioManager and will get a C# API instead.

//****************************************************************************
// ObjectManager
//****************************************************************************
class ObjectManager {
  friend ObjectBase;

public:
  // Note: ObjectBase::Render() (no-arg, obj->Render()) virtual-dispatches to
  // DrawableObject::Render() for every concrete render-object subclass, which is already
  // the collect-pass enqueue path (SetRenderState() then engine().frameRenderer().layers().
  // enqueue()) - see script/ScriptObject.cpp's base-class implementation. What changed
  // here is only *how objects are bucketed for draw order*: by (RenderLayer, subLayer) instead
  // of a single flat 0..100 priority index - see RenderLayer/subLayer on ObjectBase.
  struct RenderList {
    Vec<Rc<ObjectBase>> list;
    size_t size = 0;

    void Add(Rc<ObjectBase> &ptr);
    void Clear();

    Vec<Rc<ObjectBase>>::const_iterator begin() { return list.cbegin(); }

    Vec<Rc<ObjectBase>>::const_iterator end() { return begin() + size; }
  };

  struct FogData {
    bool enable;
    ArgbColor color;
    float start;
    float end;
  };

  enum : size_t {
    DEFAULT_CONTAINER_CAPACITY = 16384U,
  };

protected:
  static FogData fogData_;

protected:
  size_t totalObjectCreateCount_;
  std::list<int> listUnusedIndex_;

  Vec<Rc<ObjectBase>> obj_;
  std::list<Rc<ObjectBase>> listActiveObject_;
  // The entries of listActiveObject_ whose object HasCleanUp(), in the same order, added and dropped with them (so with the
  // same repeats): what CleanupObject() visits, instead of every active object
  Vec<Rc<ObjectBase>> listCleanUpObject_;
  Vec<int> listDeleteObject_;

  void _PushActiveObject(const Rc<ObjectBase> &obj);

  // One growable bucket array per RenderLayer (indexed by subLayer), replacing the old flat
  // 101-entry Vec<RenderList> indexed by priRender_. Per-sub-layer shader override no longer
  // has its own cache here (see SetShader/GetShader below) - it reads/writes
  // engine().frameRenderer().layers().subLayer(layer, sub).shaderOverride directly, the same
  // storage FrameRenderer itself applies at draw time (graphics/RenderLayer.hpp's SubLayer).
  static constexpr size_t LAYER_COUNT = static_cast<size_t>(RenderLayer::Count);
  Array<Vec<RenderList>, LAYER_COUNT> listObjRender_;

  // An object ID is a slot of obj_ in the low bits and, above them, how many times that slot had been used before. Slots are
  // recycled, IDs are not: scripts keep IDs for as long as they like, and an old one must never come to mean a newer object.
  static constexpr int SLOT_BITS = 17; // 131072 slots, the most SetMaxObject allows
  static constexpr int SLOT_MASK = (1 << SLOT_BITS) - 1;
  static constexpr int GENERATION_MASK = (1 << (31 - SLOT_BITS)) - 1; // IDs stay positive; a slot wraps after 16384 uses

  // Where a new manager starts counting: past everything earlier ones handed out, so that an ID kept over a stage reset
  // does not mean an object of the next stage. (0 for the first, whose first objects have ID == slot.)
  static inline int nextFirstGeneration_ = 0;

  Vec<u16> generation_; // per slot: the count its current (or, when free, its next) object carries

  void _DeleteObject(int id);

public:
  ObjectManager();
  virtual ~ObjectManager();

  size_t GetMaxObject() { return obj_.size(); }

  bool SetMaxObject(size_t size);

  size_t GetAliveObjectCount() { return listActiveObject_.size(); }

  virtual int AddObject(Rc<ObjectBase> obj, bool bActivate = true);
  // void AddObject(int id, Rc<ObjectBase> obj, bool bActivate = true);
  void ActivateObject(int id, bool bActivate);
  void ActivateObject(Rc<ObjectBase> obj, bool bActivate);

  Rc<ObjectBase> GetObject(int id) {
    const ObjectBase *obj = GetObjectPointer(id);
    return obj ? obj_[id & SLOT_MASK] : nullptr;
  }

  Vec<int> GetValidObjectIdentifier();

  ObjectBase *GetObjectPointer(int id);
  virtual void DeleteObject(int id);
  virtual void DeleteObject(Rc<ObjectBase> obj);
  virtual void DeleteObject(ObjectBase *obj);

  void ClearObject();

  void AddRenderObject(Rc<ObjectBase> obj);
  void WorkObject();
  virtual void RenderObject();
  void CleanupObject();

  virtual void PrepareRenderObject();
  void ClearRenderObject();

  Vec<RenderList> *GetRenderObjectListPointer(RenderLayer layer) { return &listObjRender_[static_cast<size_t>(layer)]; }

  void SetShader(Rc<Program> shader, RenderLayer layer, size_t subLayerMin, size_t subLayerMax);
  void ResetShader(RenderLayer layer);
  void ResetShader(RenderLayer layer, size_t subLayerMin, size_t subLayerMax);
  Rc<Program> GetShader(RenderLayer layer, size_t subLayer);

  size_t GetTotalObjectCreateCount() { return totalObjectCreateCount_; }

  static void SetFogParam(bool bEnable, ArgbColor fogColor, float start, float end);

  static FogData *GetFogData() { return &fogData_; }

  static bool IsFogEnable() { return fogData_.enable; }

  static ArgbColor GetFogColor() { return fogData_.color; }

  static float GetFogStart() { return fogData_.start; }

  static float GetFogEnd() { return fogData_.end; }
};
} // namespace danmakufu::script
