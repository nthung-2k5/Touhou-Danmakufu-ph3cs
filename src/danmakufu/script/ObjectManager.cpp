#include "danmakufu/script/ObjectManager.hpp"

#include "danmakufu/Engine.hpp"
#include "danmakufu/graphics/ArgbColor.hpp"
#include "danmakufu/graphics/FrameRenderer.hpp"
#include "danmakufu/graphics/RenderLayer.hpp"
#include "danmakufu/graphics/RenderObject.hpp"
#include "danmakufu/graphics/Shader.hpp"
#include "danmakufu/script/ScriptObject.hpp"

#include <algorithm>
#include <cassert>

using namespace danmakufu;
using namespace danmakufu::script;

//****************************************************************************
// ObjectManager
//****************************************************************************
ObjectManager::FogData ObjectManager::fogData_ = {false, 0xffffffff, 0, 0};

ObjectManager::ObjectManager() {
  SetMaxObject(DEFAULT_CONTAINER_CAPACITY);

  // Default 64 sub-layers per RenderLayer (matching RenderLayerStack's default), grown on
  // demand the same way listUnusedIndex_/obj_ grow - see AddRenderObject.
  static constexpr size_t DEFAULT_SUBLAYER_COUNT = 64;
  for (size_t i = 0; i < LAYER_COUNT; ++i) {
    listObjRender_[i].resize(DEFAULT_SUBLAYER_COUNT);
  }

  totalObjectCreateCount_ = 0U;

  listDeleteObject_.reserve(512U);
}

ObjectManager::~ObjectManager() {}

bool ObjectManager::SetMaxObject(size_t size) {
  /*
  listUnusedIndex_.clear();
  for (size_t iObj = 0U; iObj < obj_.size(); ++iObj) {
          Rc<ObjectBase> obj = obj_[iObj];
          if (obj == nullptr) listUnusedIndex_.push_back(iObj);
  }
  */
  if (obj_.size() == 131072U) return false;
  size = std::min<size_t>(size, 131072U);

  for (size_t iObj = obj_.size(); iObj < size; ++iObj)
    listUnusedIndex_.push_back(static_cast<int>(iObj));
  obj_.resize(size, nullptr);
  generation_.resize(size, static_cast<u16>(nextFirstGeneration_));
  return true;
}

int ObjectManager::AddObject(Rc<ObjectBase> obj, bool bActivate) {
  int res = ID_INVALID;
  int slot = ID_INVALID;

  auto ExpandContainerCapacity = [&]() -> bool {
    size_t oldSize = obj_.size();
    bool res = SetMaxObject(oldSize * 2U);
    if (res)
      DNH_LOG_INFO(
        "ObjectManager: Object pool expansion. [{}->{}]", oldSize, obj_.size()
      );
    return res;
  };

  {
    do {
      if (listUnusedIndex_.size() == 0U) {
        if (!ExpandContainerCapacity()) break;
      }
      slot = listUnusedIndex_.front();
      listUnusedIndex_.pop_front();
    } while (obj_[slot]);

    if (slot != ID_INVALID && !obj_[slot]) {
      const int generation = generation_[slot];
      nextFirstGeneration_ = std::max(nextFirstGeneration_, (generation + 1) & GENERATION_MASK);
      res = (generation << SLOT_BITS) | slot;
      obj_[slot] = obj;

      if (bActivate) {
        obj->bActive_ = true;
        _PushActiveObject(obj);
      }
      obj->idObject_ = res;
      obj->manager_ = this;

      ++totalObjectCreateCount_;
    }
  }

  return res;
}

void ObjectManager::ActivateObject(int id, bool bActivate) {
  ObjectManager::ActivateObject(GetObject(id), bActivate);
}

void ObjectManager::ActivateObject(Rc<ObjectBase> obj, bool bActivate) {
  if (obj == nullptr || obj->IsDeleted()) return;

  if (bActivate && !obj->IsActive()) {
    obj->bActive_ = true;
    _PushActiveObject(obj);
  } else if (!bActivate) {
    obj->bActive_ = false;
  }
}

Vec<int> ObjectManager::GetValidObjectIdentifier() {
  Vec<int> res;

  for (auto &obj : obj_) {
    if (obj == nullptr) continue;
    res.push_back(obj->idObject_);
  }

  return res;
}

ObjectBase *ObjectManager::GetObjectPointer(int id) {
  if (id < 0) return nullptr;
  const size_t slot = id & SLOT_MASK;
  if (slot >= obj_.size()) return nullptr;

  // The ID must be the occupant's own: an older one of the same slot finds nothing
  ObjectBase *obj = obj_[slot].get();
  return obj && obj->idObject_ == id ? obj : nullptr;
}

void ObjectManager::_DeleteObject(int id) {
  Rc<ObjectBase> pObj = GetObject(id);
  if (pObj == nullptr) return;

  const int slot = id & SLOT_MASK;
  pObj->bDelete_ = true;
  generation_[slot] = static_cast<u16>((generation_[slot] + 1) & GENERATION_MASK);
  listUnusedIndex_.push_back(slot);

  obj_[slot] = nullptr;
  pObj->idObject_ = ID_INVALID;
}

// DeleteObject marks object for actual deletion at the start of the next frame
void ObjectManager::DeleteObject(int id) { DeleteObject(GetObjectPointer(id)); }

void ObjectManager::DeleteObject(Rc<ObjectBase> obj) { DeleteObject(obj.get()); }

void ObjectManager::DeleteObject(ObjectBase *obj) {
  if (obj == nullptr) return;
  obj->bDelete_ = true;
  obj->bActive_ = false;
  listDeleteObject_.push_back(obj->idObject_);
}

void ObjectManager::ClearObject() {
  for (size_t slot = 0; slot < obj_.size(); ++slot) {
    if (obj_[slot]) generation_[slot] = static_cast<u16>((generation_[slot] + 1) & GENERATION_MASK);
  }
  std::fill(obj_.begin(), obj_.end(), nullptr);
  listActiveObject_.clear();
  listCleanUpObject_.clear();

  listUnusedIndex_.clear();
  for (size_t iObj = 0; iObj < obj_.size(); ++iObj) {
    listUnusedIndex_.push_back(static_cast<int>(iObj));
  }
}

Rc<Program> ObjectManager::GetShader(const RenderLayer layer, const size_t subLayer) {
  return engine().frameRenderer().layers().subLayer(layer, subLayer).shaderOverride;
}

void ObjectManager::_PushActiveObject(const Rc<ObjectBase> &obj) {
  obj->bHasCleanUp_ = obj->HasCleanUp();
  listActiveObject_.push_back(obj);
  if (obj->bHasCleanUp_) listCleanUpObject_.push_back(obj);
}

void ObjectManager::WorkObject() {
  // listCleanUpObject_ is walked in step (read: its entry for the current object, if that has a clean-up; write: where kept
  // entries go), so it drops exactly the entries dropped here. A Work() may delete objects further on, which are dropped
  // when reached, and may add objects at the end of both lists, which this loop reaches too.
  size_t read = 0;
  size_t write = 0;
  for (auto itr = listActiveObject_.begin(); itr != listActiveObject_.end();) {
    ObjectBase *obj = itr->get();
    if (obj == nullptr || obj->IsDeleted()) {
      if (obj && obj->bHasCleanUp_) {
        assert(read < listCleanUpObject_.size() && listCleanUpObject_[read].get() == obj);
        ++read;
      }
      itr = listActiveObject_.erase(itr);
      continue;
    }
    if (obj->bHasCleanUp_) {
      assert(read < listCleanUpObject_.size() && listCleanUpObject_[read].get() == obj);
      if (write != read) listCleanUpObject_[write] = MOVE(listCleanUpObject_[read]);
      ++read;
      ++write;
    }
    obj->Work();
    ++(obj->frameExist_);
    ++itr;
  }
  assert(read == listCleanUpObject_.size());
  listCleanUpObject_.resize(write);
}

void ObjectManager::RenderObject() {
  PrepareRenderObject();

  // obj->Render() is ObjectBase::Render() (no-arg) - for every concrete DrawableObject
  // subclass this virtual-dispatches to DrawableObject::Render(), which is already the
  // collect-pass enqueue path (SetRenderState() then engine().frameRenderer().layers().enqueue()),
  // not an immediate draw - see script/ScriptObject.cpp's base-class implementation. Multi-
  // pass D3DX Effect techniques (effect->Begin/BeginPass/EndPass/End) have no OpenGL-renderer equivalent
  // and were dropped: one Program = one pass now, and a per-sub-layer shader override is applied
  // directly by FrameRenderer from SubLayer::shaderOverride (graphics/FrameRenderer.cpp) rather
  // than anything this loop needs to do.
  for (size_t iLayer = 0; iLayer < LAYER_COUNT; ++iLayer) {
    Vec<RenderList> &sublayers = listObjRender_[iLayer];

    for (size_t iSub = 0; iSub < sublayers.size(); ++iSub) {
      RenderList &renderList = sublayers[iSub];

      for (auto &obj : renderList) {
        obj->Render();
      }
      renderList.Clear();
    }
  }
}

void ObjectManager::CleanupObject() {
  for (auto &obj : listCleanUpObject_) {
    if (obj) obj->CleanUp();
  }

  for (int id : listDeleteObject_) {
    _DeleteObject(id);
  }
  listDeleteObject_.clear();
}

void ObjectManager::RenderList::Add(Rc<ObjectBase> &ptr) {
  // The slots are kept from frame to frame; `size` counts those in use, whether this one is reused or new. (Counting only
  // the reused ones lost objects on every frame a list grew.)
  if (size < list.size())
    list[size] = ptr;
  else
    list.push_back(ptr);
  ++size;
}

void ObjectManager::RenderList::Clear() {
  size = 0U;
  std::fill(list.begin(), list.end(), nullptr);
}

void ObjectManager::PrepareRenderObject() {
  for (auto &obj : listActiveObject_) {
    if (obj == nullptr || obj->IsDeleted()) continue;
    // Some render objects don't use normal rendering, thus sorting isn't required for them
    if (!obj->HasNormalRendering()) continue;
    if (!obj->IsVisible()) continue;

    AddRenderObject(obj);
  }
}

void ObjectManager::AddRenderObject(Rc<ObjectBase> obj) {
  Vec<RenderList> &sublayers = listObjRender_[static_cast<size_t>(obj->GetRenderLayer())];

  size_t subLayer = obj->GetRenderSubLayer();
  if (subLayer >= sublayers.size()) sublayers.resize(subLayer + 1);

  sublayers[subLayer].Add(obj);
}

void ObjectManager::ClearRenderObject() {
  for (Vec<RenderList> &sublayers : listObjRender_) {
    for (RenderList &renderList : sublayers) {
      renderList.Clear();
    }
  }
}

void ObjectManager::SetShader(
  Rc<Program> shader, const RenderLayer layer, const size_t subLayerMin, const size_t subLayerMax
) {
  RenderLayerStack &layers = engine().frameRenderer().layers();
  for (size_t iSub = subLayerMin; iSub <= subLayerMax; ++iSub) {
    layers.subLayer(layer, iSub).shaderOverride = shader;
  }
}

void ObjectManager::ResetShader(const RenderLayer layer) {
  for (SubLayer &sub : engine().frameRenderer().layers().sublayers(layer)) sub.shaderOverride = nullptr;
}

void ObjectManager::ResetShader(const RenderLayer layer, const size_t subLayerMin, const size_t subLayerMax) {
  SetShader(nullptr, layer, subLayerMin, subLayerMax);
}

void ObjectManager::SetFogParam(bool bEnable, ArgbColor fogColor, float start, float end) {
  fogData_.enable = bEnable;
  fogData_.color = fogColor;
  fogData_.start = start;
  fogData_.end = end;
}
