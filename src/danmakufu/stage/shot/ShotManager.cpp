#include "danmakufu/stage/shot/ShotManager.hpp"

#include "danmakufu/core/Math.hpp"
#include "danmakufu/core/Types.hpp"
#include "danmakufu/graphics/LayerOrder.hpp"
#include "danmakufu/graphics/RenderState.hpp"
#include "danmakufu/stage/Events.hpp"
#include "danmakufu/stage/shot/ShotData.hpp"
#include "danmakufu/stage/shot/ShotObject.hpp"
#include "danmakufu/stage/StageController.hpp"

using namespace danmakufu;
using namespace danmakufu::stage;

//****************************************************************************
// ShotManager
//****************************************************************************
ShotManager::ShotManager(StageController *stageController) {
  stageController_ = stageController;

  listPlayerShotData_ = std::make_unique<ShotDataList>();
  listEnemyShotData_ = std::make_unique<ShotDataList>();

  rcDeleteClip_ = irect::fromLTRB(-64, -64, 64, 64);

  filterMin_ = TextureFilter::Linear;
  filterMag_ = TextureFilter::Linear;

  {
    // One for each sub-layer (shots are always RenderLayer::World); LoadRenderQueue() adds more for the layers scripts define
    listRenderQueuePlayer_.resize(LayerOrder::ENGINE_COUNT);
    listRenderQueueEnemy_.resize(LayerOrder::ENGINE_COUNT);
  }

  SetDeleteEventEnable(TypeDelete::Immediate, true);
  SetDeleteEventEnable(TypeDelete::Fade, true);
  SetDeleteEventEnable(TypeDelete::Item, true);
}

ShotManager::~ShotManager() {
  for (Rc<ShotObject> &obj : listObj_) {
    if (obj) obj->ClearShotObject();
  }
}

Array<BlendMode, ShotManager::BLEND_COUNT> ShotManager::blendTypeRenderOrder = {
    BlendMode::ADD_ARGB, BlendMode::ADD_RGB,     BlendMode::SHADOW, BlendMode::MULTIPLY,
    BlendMode::SUBTRACT, BlendMode::INV_DESTRGB, BlendMode::ALPHA,  BlendMode::ALPHA_INV,
};

// Was a D3D9 device-state-setup + 8-blend-bucket draw pass. FrameRenderer::render() is now the
// only place a render pass may open (graphics/FrameRenderer.cpp) and it already handles the
// World layer's camera/viewport/depth setup, so this collect-pass rewrite drops all of that -
// it just walks the blend order and lets each ShotObject::Render(blend) enqueue itself, in
// the same player-then-enemy, blend-bucket-then-blend-bucket order the old code drew in (so
// translucent overlap composites the same way it used to).
void ShotManager::Render(const u16 subLayer) {
  if (subLayer >= listRenderQueueEnemy_.size()) return;

  const RenderQueue &renderQueuePlayer = listRenderQueuePlayer_[subLayer];
  const RenderQueue &renderQueueEnemy = listRenderQueueEnemy_[subLayer];

  // Pass by pass, the shots in list order: what the old walk of every shot in every pass drew, without the calls that drew
  // nothing
  auto _RenderQueue = [&](const RenderQueue &renderQueue) {
    if (renderQueue.empty) return;

    for (size_t iBlend = 0; iBlend < BLEND_COUNT; ++iBlend) {
      const BlendMode blend = blendTypeRenderOrder[iBlend];
      for (ShotObject *pShot : renderQueue.byBlend[iBlend])
        pShot->Render(blend);
    }
  };

  // Always renders enemy shots above player shots, completely obliterates TAΣ's wet dream.
  _RenderQueue(renderQueuePlayer);
  _RenderQueue(renderQueueEnemy);
}

void ShotManager::LoadRenderQueue() {
  quadBatches_.reset();
  stripBatches_.reset();

  for (Vec<RenderQueue> *queues : {&listRenderQueuePlayer_, &listRenderQueueEnemy_}) {
    for (RenderQueue &queue : *queues) {
      if (queue.empty) continue;
      for (Vec<ShotObject *> &list : queue.byBlend) list.clear();
      queue.empty = true;
    }
  }

  for (Rc<ShotObject> &obj : listObj_) {
    if (obj->IsDeleted() || !obj->IsActive() || !obj->IsVisible()) continue;

    if (const size_t count = obj->GetRenderSubLayer() + size_t{1}; count > listRenderQueueEnemy_.size()) {
      listRenderQueuePlayer_.resize(count);
      listRenderQueueEnemy_.resize(count);
    }

    const u8 mask = obj->GetRenderBlendMask();
    if (mask == 0) continue;

    RenderQueue &queue = (obj->GetOwnerType() == ShotObject::OWNER_PLAYER ? listRenderQueuePlayer_
                                                                              : listRenderQueueEnemy_)[obj->GetRenderSubLayer()];
    queue.empty = false;
    for (size_t iBlend = 0; iBlend < BLEND_COUNT; ++iBlend) {
      if (mask & (1u << iBlend)) queue.byBlend[iBlend].push_back(obj.get());
    }
  }
}

u8 ShotManager::BlendPassBit(const BlendMode blend) {
  for (size_t iBlend = 0; iBlend < BLEND_COUNT; ++iBlend) {
    if (blendTypeRenderOrder[iBlend] == blend) return static_cast<u8>(1u << iBlend);
  }
  return 0;
}

// Also drops the deleted and deactivated shots from the list, in the same walk. (This was a separate pass just before the
// item and enemy work, and nothing in between touches the list or deletes a shot: item and enemy events only queue up for
// the scripts' next tick.)
void ShotManager::RegistIntersectionTarget() {
  for (auto itr = listObj_.begin(); itr != listObj_.end();) {
    ShotObject *obj = itr->get();
    if (obj->IsDeleted()) {
      obj->ClearShotObject();
      itr = listObj_.erase(itr);
    } else if (!obj->IsActive()) {
      itr = listObj_.erase(itr);
    } else {
      obj->ClearIntersectedIdList();
      obj->RegistIntersectionTarget();
      ++itr;
    }
  }
}

void ShotManager::AddShot(Rc<ShotObject> obj) {
  obj->SetOwnObjectReference();
  listObj_.push_back(obj);
}

void ShotManager::DeleteInCircle(int typeDelete, int typeTo, int typeOwner, int cx, int cy, Option<int> radius) {
  int r = radius ? *radius : 0;
  const int64_t rr = int64_t{r} * r;

  irect rcBox = irect::fromLTRB(cx - r, cy - r, cx + r, cy + r);

  for (Rc<ShotObject> &obj : listObj_) {
    if (obj->IsDeleted()) continue;
    if ((typeOwner != ShotObject::OWNER_NULL) && (obj->GetOwnerType() != typeOwner)) continue;
    if (typeDelete == DEL_TYPE_SHOT && obj->IsSpellResist()) continue;

    int sx = static_cast<int>(obj->position[0]);
    int sy = static_cast<int>(obj->position[1]);

    bool bInRadius = rcBox.contains(ivec2{sx, sy}) && Math::HypotSq<int64_t>(cx - sx, cy - sy) <= rr;
    if (!radius.has_value() || bInRadius) {
      if (typeTo == TO_TYPE_IMMEDIATE)
        obj->DeleteImmediate();
      else if (typeTo == TO_TYPE_FADE)
        obj->SetFadeDelete();
      else if (typeTo == TO_TYPE_ITEM)
        obj->ConvertToItem();
    }
  }
}

Vec<int> ShotManager::GetShotIdInCircle(int typeOwner, int cx, int cy, Option<int> radius) {
  int r = radius ? *radius : 0;
  const int64_t rr = int64_t{r} * r;

  irect rcBox = irect::fromLTRB(cx - r, cy - r, cx + r, cy + r);

  Vec<int> res;
  for (Rc<ShotObject> &obj : listObj_) {
    if (obj->IsDeleted()) continue;
    if ((typeOwner != ShotObject::OWNER_NULL) && (obj->GetOwnerType() != typeOwner)) continue;

    int sx = static_cast<int>(obj->position[0]);
    int sy = static_cast<int>(obj->position[1]);

    bool bInRadius = rcBox.contains(ivec2{sx, sy}) && Math::HypotSq<int64_t>(cx - sx, cy - sy) <= rr;
    if (!radius.has_value() || bInRadius) {
      res.push_back(obj->GetObjectID());
    }
  }

  return res;
}

size_t ShotManager::GetShotCount(int typeOwner) {
  size_t res = 0;

  for (Rc<ShotObject> &obj : listObj_) {
    if (obj->IsDeleted()) continue;
    if ((typeOwner != ShotObject::OWNER_NULL) && (obj->GetOwnerType() != typeOwner)) continue;
    ++res;
  }

  return res;
}

EventType ShotManager::_TypeDeleteToEventType(TypeDelete type) {
  switch (type) {
  case TypeDelete::Immediate:
    return EventType::ShotDeleteImmediate;
  case TypeDelete::Fade:
    return EventType::ShotDeleteFade;
  case TypeDelete::Item:
    return EventType::ShotDeleteToItem;
  case TypeDelete::_Max:
    break;
  }
  return EventType::ShotDeleteImmediate;
}

void ShotManager::SetDeleteEventEnable(TypeDelete type, bool bEnable) {
  listDeleteEventEnable_.set((int)type, bEnable);
}

bool ShotManager::LoadPlayerShotData(const String &path, bool bReload) {
  return listPlayerShotData_->AddShotDataList(path, bReload);
}

bool ShotManager::LoadEnemyShotData(const String &path, bool bReload) {
  return listEnemyShotData_->AddShotDataList(path, bReload);
}
