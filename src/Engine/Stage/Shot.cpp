#include <numbers>
#include "File/FileManager.hpp"
#include "Objects/ColorMath.hpp"
#include "Graphics/FrameRenderer.hpp"
#include "Core/Log.hpp"
#include "Stage/Intersection.hpp"
#include "Stage/Item.hpp"
#include "Stage/Shot.hpp"
#include "Stage/ProgramRunner.hpp"
#include "Stage/SheetReader.hpp"
#include "Stage/StageController.hpp"
#include "Engine.hpp"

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

  filterMin_ = D3DTEXF_LINEAR;
  filterMag_ = D3DTEXF_LINEAR;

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
// only place a render pass may open (Graphics/FrameRenderer.cpp) and it already handles the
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
  int rr = r * r;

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
  int rr = r * r;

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

//****************************************************************************
// ShotDataList
//****************************************************************************
ShotDataList::ShotDataList() {
  defaultDelayData_ = -1;
  defaultDelayColor_ = 0xffffffff; // Solid white
}

ShotDataList::~ShotDataList() {}

// Formerly baked per-frame VERTEX_TLX quads into a shared D3D9 vertex buffer, bucketed across
// multiple ShotVertexBufferContainers to stay under MAX_DATA=2048 quads each. Sprite2D now
// builds its own vertices from rcSrc_/rcDst_ at record() time, so this just needs to give every
// frame a shared reference to the one texture this whole file loaded.
void ShotDataList::_LoadVertexBuffers(const String &name, Rc<Texture> texture,
                                         const Vec<ShotData *> &listAddData) {
  auto &containerList = mapVertexBuffer_[name];
  containerList.emplace_back(new ShotVertexBufferContainer(name));

  auto pVertexBufferContainer = containerList.back().get();
  pVertexBufferContainer->SetTexture(texture);

  for (auto &data : listAddData) {
    for (auto &frame : data->listFrame_) {
      frame.listShotData_ = this;
      frame.pVertexBuffer_ = pVertexBufferContainer;
    }
  }
}

bool ShotDataList::AddShotDataList(const String &path, bool bReload) {
  auto find = mapVertexBuffer_.find(path);
  if (find != mapVertexBuffer_.end()) {
    if (!bReload) {
      return true;
    } else {
      find->second.clear();
    }
  }

  String pathReduce = PathProperty::ReduceModuleDirectory(path);

  if (PathProperty::GetFileExtension(path) != ".toml") {
    DNH_LOG_ERROR("Failed to load shot data: {} is an old sheet: convert it with tools/convert_sheet.py", pathReduce);
    return false;
  }

  Rc<Stream> stream = engine().files().getFileStream(path);
  if (!stream) throw Exception("AddShotDataList: " + ErrorUtility::GetFileNotFoundErrorMessage(pathReduce, true));

  Vec<byte> fileBuffer(stream->length());
  stream->read(fileBuffer);
  String source(reinterpret_cast<const char *>(fileBuffer.data()), fileBuffer.size());

  stage::ShotSheet sheet;
  if (String error; !stage::ShotSheet::parse(source, sheet, &error)) {
    DNH_LOG_ERROR("Failed to load shot data: {}: {}", pathReduce, error);
    return false;
  }

  bool res = false;
  try {
    BTreeMap<int, Box<ShotData>> mapData;
    _AddSheet(sheet, mapData);

    const String pathImage = PathProperty::ResolveFrom(path, sheet.image);

    Rc<Texture> texture = TextureManager::instance().createFromFile(pathImage, false);
    if (texture == nullptr || texture->state() == AssetState::Error) {
      throw Exception("Failed to load the specified shot texture.");
    }

    Vec<ShotData *> listAddData;

    size_t countFrame = 0;
    {
      size_t i = 0;
      for (auto &[id, data] : mapData) {
        if (data == nullptr) continue;

        for (auto &iFrame : data->listFrame_)
          iFrame.listShotData_ = this;
        countFrame += data->GetFrameCount();

        listAddData.push_back(data.get());
        if (listData_.size() <= id) listData_.resize(id + 1);
        listData_[id] = std::move(data); // Moves Box object, do not use mapData after this point

        ++i;
      }
    }

    _LoadVertexBuffers(path, texture, listAddData);
    defaultDelayData_ = sheet.delayId.value_or(defaultDelayData_);
    defaultDelayColor_ = sheet.delayColor.value_or(defaultDelayColor_);

    DNH_LOG_INFO("Loaded shot data: {}", pathReduce.c_str());
    res = true;
  } catch (Exception &e) {
    DNH_LOG_ERROR("Failed to load shot data: {}: {}", pathReduce, e.what());
  } catch (...) {
    DNH_LOG_ERROR("Failed to load shot data: {}: unknown error", pathReduce);
  }

  return res;
}

void ShotDataList::_AddSheet(const stage::ShotSheet &sheet, BTreeMap<int, Box<ShotData>> &mapData) {
  for (const auto &shot : sheet.shots) {
    auto data = std::make_unique<ShotData>(this);
    data->typeRender_ = shot.render;
    data->typeDelayRender_ = shot.delayRender.value_or(data->typeDelayRender_);
    data->alpha_ = shot.alpha;
    // the shot's own, else the sheet's, else that of the sheet loaded before it
    data->idDefaultDelay_ = shot.delayId.value_or(sheet.delayId.value_or(defaultDelayData_));
    data->colorDelay_ = shot.delayColor.value_or(sheet.delayColor.value_or(defaultDelayColor_));

    for (const auto &[time, rect] : shot.frames) {
      ShotDataFrame frame;
      frame.frame_ = shot.animated ? time : 0;
      frame.rcSrc_ = rect;
      frame.rcDst_ = ShotDataFrame::LoadDestRect(&frame.rcSrc_);
      data->listFrame_.push_back(frame);
      data->totalFrame_ += time;
    }

    data->listCol_ = shot.circles;
    data->listBox_ = shot.boxes;
    data->angularVelocityMin_ = shot.angularVelocityMin;
    data->angularVelocityMax_ = shot.angularVelocityMax;
    data->bFixedAngle_ = shot.fixedAngle;
    mapData[shot.id] = std::move(data);
  }
}

//*******************************************************************
// ShotDataFrame
//*******************************************************************
ShotDataFrame::ShotDataFrame() {
  listShotData_ = nullptr;
  pVertexBuffer_ = nullptr;
  frame_ = 0;
}

rect ShotDataFrame::LoadDestRect(irect *src) {
  float width = src->width() / 2.0f;
  float height = src->height() / 2.0f;
  return rect::fromLTRB(-width, -height, width, height);
}

//*******************************************************************
// ShotData
//*******************************************************************
ShotData::ShotData(ShotDataList *listShotData) {
  listShotData_ = listShotData;

  typeRender_ = BlendMode::ALPHA;
  typeDelayRender_ = BlendMode::ADD_ARGB;

  alpha_ = 255;

  idDefaultDelay_ = -1;
  colorDelay_ = D3DCOLOR_ARGB(255, 255, 255, 255);

  totalFrame_ = 0;

  angularVelocityMin_ = 0;
  angularVelocityMax_ = 0;
  bFixedAngle_ = false;
}

ShotData::~ShotData() {}

ShotDataFrame *ShotData::GetFrame(size_t frame) {
  if (totalFrame_ <= 1U) return &listFrame_[0];

  frame = frame % totalFrame_;
  size_t total = 0;

  for (auto &iFrame : listFrame_) {
    total += iFrame.frame_;
    if (total >= frame) return &iFrame;
  }
  return &listFrame_[0];
}

//****************************************************************************
// ShotObject
//****************************************************************************
ShotObject::ShotObject(StageController *stageController) : MoveObject(stageController) {
  frameWork_ = 0;
  position = {};
  idShotData_ = 0;
  SetBlendType(BlendMode::NONE);

  bRequestedPlayerDeleteEvent_ = false;
  damage_ = 1;
  life_ = 1;

  bAutoDelete_ = true;
  bEraseShot_ = false;
  bSpellFactor_ = false;
  bSpellResist_ = false;

  color_ = D3DCOLOR_ARGB(255, 255, 255, 255);

  frameGrazeInvalid_ = 0;
  frameGrazeInvalidStart_ = -1;

  bPenetrateShot_ = true;
  frameEnemyHitInvalid_ = 0;

  frameFadeDelete_ = -1;
  frameAutoDelete_ = INT_MAX;
  typeAutoDelete_ = ShotManager::TO_TYPE_FADE;

  typeOwner_ = OWNER_ENEMY;

  bUserIntersectionMode_ = false;
  bIntersectionEnable_ = true;
  bChangeItemEnable_ = true;

  bEnableMotionDelay_ = false;
  bRoundingPosition_ = false;
  roundingAngle_ = 0;

  hitboxScale_ = vec2(1.0f, 1.0f);

  timerTransform_ = 0;
  timerTransformNext_ = 0;

  SetRenderLayer(RenderLayer::World);
  SetRenderSubLayer(stageController_->GetStageInformation()->GetShotObjectSubLayer());
}

ShotObject::~ShotObject() {}

void ShotObject::SetProgram(Box<danmakufu::stage::ProgramBinding> program) { program_ = MOVE(program); }

void ShotObject::NotifyGrazed() {
  if (program_) program_->grazed = true;
}

void ShotObject::Clone(script::ObjectBase *_src) {
  script::ShaderObject::Clone(_src);

  auto src = (ShotObject *)_src;
  MoveObject::Copy((MoveObject *)src);
  IntersectionObject::Copy((IntersectionObject *)src);

  frameWork_ = src->frameWork_;
  idShotData_ = src->idShotData_;
  typeOwner_ = src->typeOwner_;

  move_ = src->move_;
  lastAngle_ = src->lastAngle_;

  hitboxScale_ = src->hitboxScale_;
  delay_ = src->delay_;

  frameGrazeInvalid_ = src->frameGrazeInvalid_;
  frameGrazeInvalidStart_ = src->frameGrazeInvalidStart_;
  frameFadeDelete_ = src->frameFadeDelete_;
  bPenetrateShot_ = src->bPenetrateShot_;

  renderTarget_ = src->renderTarget_;

  frameEnemyHitInvalid_ = src->frameEnemyHitInvalid_;
  mapEnemyHitCooldown_ = src->mapEnemyHitCooldown_;

  bRequestedPlayerDeleteEvent_ = src->bRequestedPlayerDeleteEvent_;
  damage_ = src->damage_;
  life_ = src->life_;

  bAutoDelete_ = src->bAutoDelete_;
  bEraseShot_ = src->bEraseShot_;
  bSpellFactor_ = src->bSpellFactor_;
  bSpellResist_ = src->bSpellResist_;
  frameAutoDelete_ = src->frameAutoDelete_;
  typeAutoDelete_ = src->typeAutoDelete_;

  listIntersectionTarget_ = src->listIntersectionTarget_;
  bUserIntersectionMode_ = src->bUserIntersectionMode_;
  bIntersectionEnable_ = src->bIntersectionEnable_;
  bChangeItemEnable_ = src->bChangeItemEnable_;

  bEnableMotionDelay_ = src->bEnableMotionDelay_;
  bRoundingPosition_ = src->bRoundingPosition_;
  roundingAngle_ = src->roundingAngle_;

  listTransformationShotAct_ = src->listTransformationShotAct_;
  timerTransform_ = src->timerTransform_;
  timerTransformNext_ = src->timerTransformNext_;
}

void ShotObject::SetOwnObjectReference() {
  auto ptr = std::dynamic_pointer_cast<ShotObject>(stageController_->GetMainRenderObject(idObject_));
  pOwnReference_ = ptr;
}

void ShotObject::Work() {}

void ShotObject::_Move() {
  if (delay_.time == 0 || bEnableMotionDelay_) MoveObject::_Move();

  SetX(static_cast<float>(position[0]));
  SetY(static_cast<float>(position[1]));
}

void ShotObject::_DeleteInLife() {
  if (IsDeleted() || life_ > 0) return;

  _SendDeleteEvent(TypeDelete::Immediate);
  _RequestPlayerDeleteEvent(script::ID_INVALID);

  auto objectManager = stageController_->GetMainObjectManager();
  objectManager->DeleteObject(this);
}

// Tells the stage's scripts that a shot of the player ended (only once per shot).
void ShotObject::_RequestPlayerDeleteEvent(int hitObjectID) {
  if (bRequestedPlayerDeleteEvent_) return;
  bRequestedPlayerDeleteEvent_ = true;

  if (typeOwner_ != ShotObject::OWNER_PLAYER) return;

  stageController_->GetEvents().push(Event{
    .type = EventType::PlayerShotDeleted,
    .hitType = stageController_->GetEventObjectType(hitObjectID),
    .objectId = idObject_,
    .a = GetShotDataID(),
    .b = hitObjectID,
    .x = static_cast<float>(position[0]),
    .y = static_cast<float>(position[1]),
  });
}

// Queues the removal of an enemy shot at (x, y), and drops the default bonus item there when the shot turns into items
// (laser shots call this once per item position along their length).
void ShotObject::_NotifyShotDeleted(TypeDelete type, double x, double y, bool bMakeItem) {
  stageController_->GetEvents().push(Event{
    .type = ShotManager::_TypeDeleteToEventType(type),
    .objectId = idObject_,
    .a = GetShotDataID(),
    .x = static_cast<float>(x),
    .y = static_cast<float>(y),
  });

  if (bMakeItem && type == TypeDelete::Item) stageController_->GetItemManager()->DropBonusItem(x, y);
}

void ShotObject::_DeleteInAutoClip() {
  if (IsDeleted() || !IsAutoDelete()) return;

  irect *const rcStgFrame = stageController_->GetStageInformation()->GetStgFrameRect();
  irect *const rcClipBase = stageController_->GetShotManager()->GetShotDeleteClip();
  irect rcDeleteClip = script::ColorMath::ComputeAutoDeleteClip(*rcStgFrame, *rcClipBase);

  const bool outside = !rcDeleteClip.contains(ivec2{static_cast<int>(position[0]), static_cast<int>(position[1])});
  if (_LeaveByProgram(outside) || !outside) return;
  auto objectManager = stageController_->GetMainObjectManager();
  objectManager->DeleteObject(this);
}

bool ShotObject::_LeaveByProgram(const bool outside) {
  if (!program_ || program_->controlled) return false;
  if (!outside) {
    program_->outside = false;
    return false;
  }
  // A program with a leave() hook decides after collision (ProgramRunner::afterCollision), once per exit
  if (!program_->hasLeave) return false;
  if (!program_->outside) program_->leaving = true;
  return true;
}

void ShotObject::_DeleteInFadeDelete() {
  if (IsDeleted()) return;
  if (frameFadeDelete_ == 0) {
    _SendDeleteEvent(TypeDelete::Fade);

    auto objectManager = stageController_->GetMainObjectManager();
    objectManager->DeleteObject(this);
  }
}

void ShotObject::_DeleteInAutoDeleteFrame() {
  if (IsDeleted() || delay_.time > 0) return;

  if (frameAutoDelete_ <= 0) {
    switch (typeAutoDelete_) {
    case ShotManager::TO_TYPE_IMMEDIATE:
      DeleteImmediate();
      break;
    case ShotManager::TO_TYPE_FADE:
      SetFadeDelete();
      break;
    case ShotManager::TO_TYPE_ITEM:
      ConvertToItem();
      break;
    }
  } else
    --frameAutoDelete_;
}

void ShotObject::_CommonWorkTask() {
  if (enableMovement) {
    ++frameWork_;
    if (frameFadeDelete_ >= 0) --frameFadeDelete_;
    _DeleteInLife();
    _DeleteInAutoClip();
    _DeleteInAutoDeleteFrame();
    _DeleteInFadeDelete();
  }
  --frameGrazeInvalid_;

  //----------------------------------------------------------

  for (auto itr = mapEnemyHitCooldown_.begin(); itr != mapEnemyHitCooldown_.end();) {
    auto enemy = itr->first.lock();
    if (!enemy || enemy->IsDeleted() || (--(itr->second) == 0))
      itr = mapEnemyHitCooldown_.erase(itr);
    else
      ++itr;
  }
}

bool ShotObject::CheckEnemyHitCooldownExists(std::weak_ptr<EnemyObject> obj) {
  if (mapEnemyHitCooldown_.empty()) return false;
  return mapEnemyHitCooldown_.find(obj) != mapEnemyHitCooldown_.end();
}

void ShotObject::AddEnemyHitCooldown(std::weak_ptr<EnemyObject> obj, uint32_t time) {
  if (!obj.expired()) {
    mapEnemyHitCooldown_[obj] = time;
  }
}

void ShotObject::Intersect(IntersectionTarget *ownTarget, IntersectionTarget *otherTarget) {
  std::weak_ptr<IntersectionObject> obj = otherTarget->GetObject();

  IntersectionTarget::Type otherType = otherTarget->GetTargetType();
  switch (otherType) {
  case IntersectionTarget::TYPE_PLAYER: {
    if (frameGrazeInvalid_ <= 0) frameGrazeInvalid_ = frameGrazeInvalidStart_ > 0 ? frameGrazeInvalidStart_ : INT_MAX;
    break;
  }
  case IntersectionTarget::TYPE_PLAYER_SHOT: {
    if (auto _obj = obj.lock()) {
      if (ShotObject *shot = dynamic_cast<ShotObject *>(_obj.get())) {
        bool bEraseShot = shot->IsEraseShot();
        if (bEraseShot && !bSpellResist_) ConvertToItem();
      }
    }
    break;
  }
  case IntersectionTarget::TYPE_PLAYER_SPELL: {
    if (auto _obj = obj.lock()) {
      if (PlayerSpellObject *spell = dynamic_cast<PlayerSpellObject *>(_obj.get())) {
        bool bEraseShot = spell->IsEraseShot();
        if (bEraseShot && !bSpellResist_) ConvertToItem();
      }
    }
    break;
  }
  case IntersectionTarget::TYPE_ENEMY: {
    stageController_->GetStageInformation()->AddPlayerShotHit();
    ++hitCount_;
    // A shot that resists spells (SetSpellResist) still spends its penetration on an enemy: only bombs cannot clear it. A shot does not
    // spend any on an enemy it has a hit cooldown with.
    if (!CheckEnemyHitCooldownExists(
            std::weak_ptr<EnemyObject>(std::dynamic_pointer_cast<EnemyObject>(obj.lock())))) {
      const bool alive = life_ > 0;
      --life_;
      if (alive && life_ <= 0 && typeOwner_ == OWNER_PLAYER && HasOwnShapes()) staleHit_ = true;
    }
    break;
  }
  case IntersectionTarget::TYPE_ENEMY_SHOT: {
    if (!bSpellResist_ && bPenetrateShot_) --life_;
    break;
  }
  }

  if (life_ == 0) {
    auto _obj = obj.lock();
    _RequestPlayerDeleteEvent(_obj ? _obj->GetDxScriptObjectID() : script::ID_INVALID);
  }
}

ShotData *ShotObject::_GetShotData(int id) {
  ShotManager *shotManager = stageController_->GetShotManager();
  ShotDataList *dataList =
      (typeOwner_ == OWNER_PLAYER) ? shotManager->GetPlayerShotDataList() : shotManager->GetEnemyShotDataList();
  return dataList ? dataList->GetData(id) : nullptr;
}

void ShotObject::SetAlpha(int alpha) {
  color_ = (color_ & 0x00ffffff) | (static_cast<D3DCOLOR>(script::ColorMath::ClampColorByte(static_cast<float>(alpha))) << 24);
}

void ShotObject::SetColor(int r, int g, int b) {
  color_ = (color_ & 0xff000000) | (static_cast<D3DCOLOR>(script::ColorMath::ClampColorByte(static_cast<float>(r))) << 16) |
           (static_cast<D3DCOLOR>(script::ColorMath::ClampColorByte(static_cast<float>(g))) << 8) | static_cast<D3DCOLOR>(script::ColorMath::ClampColorByte(static_cast<float>(b)));
}

void ShotObject::ConvertToItem() {
  if (IsDeleted()) return;

  _SendDeleteEvent(bChangeItemEnable_ ? TypeDelete::Item : TypeDelete::Immediate);

  auto objectManager = stageController_->GetMainObjectManager();
  objectManager->DeleteObject(this);
}

void ShotObject::DeleteImmediate() {
  if (IsDeleted()) return;

  _SendDeleteEvent(TypeDelete::Immediate);

  auto objectManager = stageController_->GetMainObjectManager();
  objectManager->DeleteObject(this);
}

void ShotObject::_ProcessTransformAct() {
  if (listTransformationShotAct_.size() == 0) return;

  if (timerTransform_ == 0) {
    timerTransform_ = delay_.time;
  }

  while (timerTransform_ == frameWork_ && listTransformationShotAct_.size() > 0) {
    auto &[act, param] = listTransformationShotAct_.front();

    switch (act) {
    case ShotPatternTransform::TRANSFORM_WAIT:
      timerTransform_ += std::max((int)param[0], 0);
      break;
    case ShotPatternTransform::TRANSFORM_ADD_SPEED_ANGLE: {
      int duration = static_cast<int>(param[0]);
      int delay = static_cast<int>(param[1]);
      double accel = param[2];
      double agvel = param[3];

      {
        auto pattern = std::make_unique<AnglePattern>(this);

        pattern->AddCommand(AnglePattern::SET_ACCEL, accel);
        pattern->AddCommand(AnglePattern::SET_AGVEL, Math::DegreeToRadian(agvel));
        pattern->AddCommand(AnglePattern::SET_SPMAX2, accel * duration);

        AddPattern(delay, MOVE(pattern), true);
      }
      {
        auto pattern = std::make_unique<AnglePattern>(this);

        pattern->AddCommand(AnglePattern::SET_ACCEL, 0);
        pattern->AddCommand(AnglePattern::SET_AGVEL, 0);

        AddPattern(delay + duration, MOVE(pattern), true);
      }
      break;
    }
    case ShotPatternTransform::TRANSFORM_ANGULAR_MOVE: {
      int duration = static_cast<int>(param[0]);
      double agvel = param[1];
      double spin = param[2];

      if (auto shot = dynamic_cast<NormalShotObject *>(this)) shot->angularVelocity_ = Math::DegreeToRadian(spin);

      {
        auto pattern = std::make_unique<AnglePattern>(this);

        pattern->AddCommand(AnglePattern::SET_AGVEL, Math::DegreeToRadian(agvel));

        AddPattern(0, MOVE(pattern), true);
      }
      {
        auto pattern = std::make_unique<AnglePattern>(this);

        pattern->AddCommand(AnglePattern::SET_AGVEL, 0);

        AddPattern(duration, MOVE(pattern), true);
      }

      break;
    }
    case ShotPatternTransform::TRANSFORM_N_DECEL_CHANGE: {
      int timer = static_cast<int>(param[0]);
      int countRep = static_cast<int>(param[1]);
      int typeChange = static_cast<int>(param[2]);
      double changeSpeed = param[3];
      double changeAngle = param[4];

      timerTransform_ += timer * countRep;

      for (int framePattern = 0; countRep > 0; --countRep, framePattern += timer) {
        double nowSpeed = GetSpeed();

        {
          auto pattern = std::make_unique<AnglePattern>(this);

          pattern->AddCommand(AnglePattern::SET_SPEED, nowSpeed);
          pattern->AddCommand(AnglePattern::SET_ACCEL, -nowSpeed / timer);
          pattern->AddCommand(AnglePattern::SET_SPMAX, 0);

          AddPattern(framePattern, MOVE(pattern), true);
        }

        {
          Box<AnglePattern> pattern(new AnglePattern(this));

          pattern->AddCommand(AnglePattern::SET_SPEED, changeSpeed);
          pattern->AddCommand(AnglePattern::SET_ACCEL, 0);
          pattern->AddCommand(AnglePattern::SET_SPMAX, 0);

          double angleArgument = Math::NormalizeAngleRad(Math::DegreeToRadian(changeAngle));
          switch (typeChange) {
          case 0:
            pattern->AddCommand(AnglePattern::SET_ANGLE, angleArgument);
            break;
          case 1:
            pattern->AddCommand(AnglePattern::ADD_ANGLE, angleArgument);
            break;
          case 2: {
            if (auto objPlayer = stageController_->GetPlayerObject()) pattern->SetRelativeObject(objPlayer);

            auto rand = stageController_->GetStageInformation()->GetRandProvider();

            pattern->AddCommand(AnglePattern::SET_ANGLE, rand->getReal(-angleArgument, angleArgument));

            break;
          }
          case 3: {
            if (auto objPlayer = stageController_->GetPlayerObject()) pattern->SetRelativeObject(objPlayer);

            pattern->AddCommand(AnglePattern::SET_ANGLE, angleArgument);

            break;
          }
          case 4: {
            auto rand = stageController_->GetStageInformation()->GetRandProvider();

            pattern->AddCommand(AnglePattern::SET_ANGLE, rand->getReal(0, (2.0 * std::numbers::pi)));

            break;
          }
          default:
            // pattern->SetDirectionAngle(MovePattern::NO_CHANGE);
            break;
          }

          AddPattern(framePattern + timer, MOVE(pattern), true);
        }
      }

      break;
    }
    case ShotPatternTransform::TRANSFORM_GRAPHIC_CHANGE: {
      idShotData_ = static_cast<int>(param[0]);
      break;
    }
    case ShotPatternTransform::TRANSFORM_BLEND_CHANGE: {
      SetBlendType((BlendMode)param[0]);
      break;
    }
    case ShotPatternTransform::TRANSFORM_TO_SPEED_ANGLE: {
      int duration = static_cast<int>(param[0]);
      double targetSpeed = param[1];
      double targetAngle = param[2];

      double nowSpeed = GetSpeed();
      double nowAngle = GetDirectionAngle();

      if (targetAngle == MovePattern::TOPLAYER_CHANGE) {
        if (auto objPlayer = stageController_->GetPlayerObject()) {
          targetAngle = atan2(objPlayer->GetY() - position[1], objPlayer->GetX() - position[0]);
        }
      } else if (targetAngle == MovePattern::NO_CHANGE) {
        targetAngle = nowAngle;
      } else {
        targetAngle = Math::DegreeToRadian(targetAngle);
      }

      {
        auto pattern = std::make_unique<AnglePattern>(this);

        if (targetSpeed != MovePattern::NO_CHANGE) {
          pattern->AddCommand(AnglePattern::SET_ACCEL, (targetSpeed - nowSpeed) / duration);
          pattern->AddCommand(AnglePattern::SET_SPMAX, targetSpeed);
        }
        pattern->AddCommand(AnglePattern::SET_AGVEL,
                            Math::AngleDifferenceRad(nowAngle, targetAngle) / duration);

        AddPattern(0, MOVE(pattern), true);
      }
      {
        auto pattern = std::make_unique<AnglePattern>(this);

        pattern->AddCommand(AnglePattern::SET_ACCEL, 0);
        pattern->AddCommand(AnglePattern::SET_AGVEL, 0);

        AddPattern(duration, MOVE(pattern), true);
      }

      break;
    }
    case ShotPatternTransform::TRANSFORM_ADDPATTERN_A1: {
      int time = static_cast<int>(param[0]);

      double speed = param[1];
      double angle = param[2];

      auto pattern = std::make_unique<AnglePattern>(this);
      pattern->AddCommand(AnglePattern::SET_ZERO, 0);

      pattern->AddCommandChecked(AnglePattern::SET_SPEED, speed);
      pattern->AddCommandChecked(AnglePattern::SET_ANGLE, angle, Math::DegreeToRadian(angle));

      AddPattern(time, MOVE(pattern), true);
      break;
    }
    case ShotPatternTransform::TRANSFORM_ADDPATTERN_A2: {
      int time = static_cast<int>(param[0]);

      double speed = param[1];
      double angle = param[2];

      double accel = param[3];
      double maxsp = param[4];
      double agvel = param[5];

      int shotID = static_cast<int>(param[6]);
      int relativeObj = static_cast<int>(param[7]);

      auto pattern = std::make_unique<AnglePattern>(this);

      pattern->AddCommandChecked(AnglePattern::SET_SPEED, speed);
      pattern->AddCommandChecked(AnglePattern::SET_ANGLE, angle, Math::DegreeToRadian(angle));
      pattern->AddCommandChecked(AnglePattern::SET_ACCEL, accel);
      pattern->AddCommandChecked(AnglePattern::SET_SPMAX, maxsp);
      pattern->AddCommandChecked(AnglePattern::SET_AGVEL, agvel, Math::DegreeToRadian(agvel));

      pattern->shotDataId = shotID;

      if (auto patternAng = dynamic_cast<AnglePattern *>(pattern.get()))
        patternAng->SetRelativeObject(relativeObj);

      AddPattern(time, MOVE(pattern), true);
      break;
    }
    case ShotPatternTransform::TRANSFORM_ADDPATTERN_B1: {
      int time = static_cast<int>(param[0]);

      double speedX = param[1];
      double speedY = param[2];

      auto pattern = std::make_unique<XYPattern>(this);

      pattern->AddCommand(XYPattern::SET_ZERO, 0);

      pattern->AddCommandChecked(XYPattern::SET_S_X, speedX);
      pattern->AddCommandChecked(XYPattern::SET_S_Y, speedY);

      AddPattern(time, MOVE(pattern), true);
      break;
    }
    case ShotPatternTransform::TRANSFORM_ADDPATTERN_B2: {
      int time = static_cast<int>(param[0]);

      double speedX = param[1];
      double speedY = param[2];
      double accelX = param[3];
      double accelY = param[4];
      double maxspX = param[5];
      double maxspY = param[6];

      int shotID = static_cast<int>(param[7]);

      auto pattern = std::make_unique<XYPattern>(this);

      pattern->AddCommandChecked(XYPattern::SET_S_X, speedX);
      pattern->AddCommandChecked(XYPattern::SET_S_Y, speedY);
      pattern->AddCommandChecked(XYPattern::SET_A_X, accelX);
      pattern->AddCommandChecked(XYPattern::SET_A_Y, accelY);
      pattern->AddCommandChecked(XYPattern::SET_M_X, maxspX);
      pattern->AddCommandChecked(XYPattern::SET_M_Y, maxspY);

      pattern->shotDataId = shotID;

      AddPattern(time, MOVE(pattern), true);
      break;
    }
    case ShotPatternTransform::TRANSFORM_ADDPATTERN_C1: {
      int time = static_cast<int>(param[0]);

      double speedX = param[1];
      double speedY = param[2];
      double angOff = param[3];

      auto pattern = std::make_unique<XYAnglePattern>(this);

      pattern->AddCommand(XYAnglePattern::SET_ZERO, 0);

      pattern->AddCommandChecked(XYAnglePattern::SET_S_X, speedX);
      pattern->AddCommandChecked(XYAnglePattern::SET_S_Y, speedY);
      pattern->AddCommandChecked(XYAnglePattern::SET_ANGLE, angOff, Math::DegreeToRadian(angOff));

      AddPattern(time, MOVE(pattern), true);
      break;
    }
    case ShotPatternTransform::TRANSFORM_ADDPATTERN_C2: {
      int time = static_cast<int>(param[0]);

      double speedX = param[1];
      double speedY = param[2];
      double accelX = param[3];
      double accelY = param[4];
      double maxspX = param[5];
      double maxspY = param[6];
      double angOff = param[7];
      double angVel = param[8];

      int shotID = static_cast<int>(param[9]);

      auto pattern = std::make_unique<XYAnglePattern>(this);

      pattern->AddCommandChecked(XYAnglePattern::SET_S_X, speedX);
      pattern->AddCommandChecked(XYAnglePattern::SET_S_Y, speedY);
      pattern->AddCommandChecked(XYAnglePattern::SET_A_X, accelX);
      pattern->AddCommandChecked(XYAnglePattern::SET_A_Y, accelY);
      pattern->AddCommandChecked(XYAnglePattern::SET_M_X, maxspX);
      pattern->AddCommandChecked(XYAnglePattern::SET_M_Y, maxspY);
      pattern->AddCommandChecked(XYAnglePattern::SET_ANGLE, angOff, Math::DegreeToRadian(angOff));
      pattern->AddCommandChecked(XYAnglePattern::SET_AGVEL, angVel, Math::DegreeToRadian(angVel));

      pattern->shotDataId = shotID;

      AddPattern(time, MOVE(pattern), true);
      break;
    }
    default:
      break;
    }

    listTransformationShotAct_.pop_front();
  }
}

// ShotObject::DelayParameter
float ShotObject::DelayParameter::_CalculateValue(vec3 *param, DelayParameter::lerp_func func) {
  switch (type) {
  case DELAY_LERP:
    return func(param->x, param->y, time / param->z);
  case DELAY_DEFAULT:
  default:
    return std::min(param->x + time / param->z, param->y);
  }
}

namespace {
// The hit area in a slot of a shot's list, made anew when the slot holds none yet or one of another shape
template <class T>
T *targetInSlot(IntersectionObject::IntersectionPairType &slot, const IntersectionTarget::Shape shape) {
  if (!slot.second || slot.second->GetShape() != shape) slot.second = std::make_shared<T>();
  return static_cast<T *>(slot.second.get());
}
} // namespace

//****************************************************************************
// NormalShotObject
//****************************************************************************
NormalShotObject::NormalShotObject(StageController *stageController) : ShotObject(stageController) {
  typeObject_ = TypeObject::Shot;
  angularVelocity_ = 0;
  bFixedAngle_ = false;

  move_ = vec2(1, 0);
  lastAngle_ = 0;
}

NormalShotObject::~NormalShotObject() {}

void NormalShotObject::Clone(script::ObjectBase *_src) {
  ShotObject::Clone(_src);

  auto src = (NormalShotObject *)_src;

  angularVelocity_ = src->angularVelocity_;
  bFixedAngle_ = src->bFixedAngle_;
}

void NormalShotObject::Work() {
  if (enableMovement) {
    _ProcessTransformAct();
    _Move();

    if (delay_.time > 0) {
      --(delay_.time);
      delay_.angle.x += delay_.angle.y;
    }

    {
      angle_.z = static_cast<float>(angle_.z + angularVelocity_);

      bool bDelay = delay_.time > 0 && delay_.angle.y != 0;

      double angleZ = bDelay ? delay_.angle.x : angle_.z;
      if (ShotData *shotData = _GetShotData()) {
        if (!bFixedAngle_ && !bDelay) angleZ += GetDirectionAngle() + Math::DegreeToRadian(90);
      }

      if (angleZ != lastAngle_) {
        double ang = (roundingAngle_ > 0) ? round(angleZ / roundingAngle_) * roundingAngle_ : angleZ;
        move_ = vec2(cosf(static_cast<float>(ang)), sinf(static_cast<float>(ang)));
        lastAngle_ = angleZ;
      }
    }
  }

  _CommonWorkTask();
}

void NormalShotObject::_AddIntersectionRelativeTarget() {
  IntersectionManager *intersectionManager = stageController_->GetIntersectionManager();

  if ((IsDeleted() || delay_.time > 0 || frameFadeDelete_ >= 0) || (bUserIntersectionMode_ || !bIntersectionEnable_) ||
      pOwnReference_.expired())
    return;

  ShotData *shotData = _GetShotData();
  if (shotData == nullptr) return;

  ClearIntersected();
  bool res = GetIntersectionTargetList_NoVector(shotData);
  if (res) {
    for (auto &iTarget : listIntersectionTarget_) {
      if (iTarget.first && iTarget.second != nullptr) intersectionManager->AddShotTarget(iTarget.second.get());
    }
  }
}

IntersectionObject::IntersectionListType NormalShotObject::GetIntersectionTargetList() {
  if ((IsDeleted() || delay_.time > 0 || frameFadeDelete_ >= 0) || (bUserIntersectionMode_ || !bIntersectionEnable_) ||
      pOwnReference_.expired())
    return IntersectionListType();

  ShotData *shotData = _GetShotData();
  if (shotData == nullptr) return IntersectionListType();

  bool res = GetIntersectionTargetList_NoVector(shotData);
  if (res) return listIntersectionTarget_;

  return IntersectionListType();
}

bool NormalShotObject::GetIntersectionTargetList_NoVector(ShotData *shotData) {
  float intersectionScale = (hitboxScale_.x + hitboxScale_.y) / 2.0f;
  if (std::abs(intersectionScale) < 0.01f) return false;

  // the script's own shapes (ObjShot_SetIntersectionCircleA1/A2 and the rectangles and capsules) are plain offsets in the
  // stage; only the graphic's turn with the shot
  const bool own = HasOwnShapes();
  const Vec<geometry::Circle> &listCircle = own ? overrideCircles_ : shotData->GetIntersectionCircleList();
  const Vec<geometry::RoundedBox> &listBox = own ? overrideBoxes_ : shotData->GetIntersectionBoxList();

  const size_t count = listCircle.size() + listBox.size();
  if (listIntersectionTarget_.size() < count) listIntersectionTarget_.resize(count, CreateEmptyIntersection());
  for (auto &i : listIntersectionTarget_)
    i.first = false;

  // This runs for every shot every frame, and nearly all have circles only: boxes are kept out of its way
  for (size_t i = 0; i < listCircle.size(); ++i) {
    IntersectionPairType *pPair = &listIntersectionTarget_[i];
    auto *pTarget = targetInSlot<CircleTarget>(*pPair, IntersectionTarget::SHAPE_CIRCLE);

    const geometry::Circle *pSrcCircle = &listCircle[i];
    geometry::Circle *pDstCircle = &pTarget->GetCircle();
    if (pSrcCircle->GetR() <= 0) continue;
    pPair->first = true;

    if (pSrcCircle->GetX() != 0 || pSrcCircle->GetY() != 0) {
      vec2 offset = _TurnedOffset(pSrcCircle->GetX(), pSrcCircle->GetY());
      if (own) offset = vec2{pSrcCircle->GetX(), pSrcCircle->GetY()};
      pDstCircle->SetX(static_cast<float>(position[0] + offset.x * intersectionScale));
      pDstCircle->SetY(static_cast<float>(position[1] + offset.y * intersectionScale));
    } else {
      pDstCircle->SetX(static_cast<float>(position[0]));
      pDstCircle->SetY(static_cast<float>(position[1]));
    }
    pDstCircle->SetR(pSrcCircle->GetR() * intersectionScale);

    pTarget->SetTargetType(typeOwner_ == OWNER_PLAYER ? IntersectionTarget::TYPE_PLAYER_SHOT
                                                      : IntersectionTarget::TYPE_ENEMY_SHOT);
    pTarget->SetOwner(this, pOwnReference_);
    pTarget->SetIntersectionSpace();
  }

  if (!listBox.empty()) _SetBoxTargets(listBox, own, listCircle.size(), intersectionScale);

  return true;
}

void NormalShotObject::_SetBoxTargets(const Vec<geometry::RoundedBox> &boxes, const bool own, const size_t first,
                                         const float scale) {
  for (size_t i = 0; i < boxes.size(); ++i) {
    const geometry::RoundedBox &source = boxes[i];
    if (!source.HasArea()) continue;

    IntersectionPairType &slot = listIntersectionTarget_[first + i];
    auto *pTarget = targetInSlot<BoxTarget>(slot, IntersectionTarget::SHAPE_BOX);

    const vec2 offset = own ? source.GetCenter() : _TurnedOffset(source.GetCenter().x, source.GetCenter().y);
    const vec2 axis = own ? source.GetAxis() : _TurnedOffset(source.GetAxis().x, source.GetAxis().y);
    const float size = std::abs(scale);
    pTarget->GetBox() = geometry::RoundedBox(
      vec2{static_cast<float>(position[0]), static_cast<float>(position[1])} + offset * scale, axis,
      source.GetHalf() * size, source.GetRadius() * size);

    slot.first = true;
    pTarget->SetTargetType(typeOwner_ == OWNER_PLAYER ? IntersectionTarget::TYPE_PLAYER_SHOT
                                                      : IntersectionTarget::TYPE_ENEMY_SHOT);
    pTarget->SetOwner(this, pOwnReference_);
    pTarget->SetIntersectionSpace();
  }
}

void ShotObject::_DefaultShotRender(ShotData *shotData, ShotDataFrame *shotFrame, float posX, float posY,
                                       float angleZ, float scaleX, float scaleY, D3DCOLOR color, BlendMode blend) {
  if (shotFrame == nullptr) return;

  ShotVertexBufferContainer *pVB = shotFrame->GetVertexBufferContainer();
  static const Rc<Texture> noTexture;
  ShotManager *shotManager = stageController_->GetShotManager();

  // (a shot has no parent object, so its matrix is its own transform's)
  Transform transform;
  transform.position = vec3(posX, posY, position_.z);
  transform.angle = vec3(0.f, 0.f, angleZ);
  transform.scale = vec3(scaleX, scaleY, 1.f);

  shotManager->GetQuadBatches().draw(engine().frameRenderer().layers(), {
    .texture = pVB ? pVB->GetTexture() : noTexture,
    .shader = shader_,
    .blend = blend,
    .minFilter = script::ColorMath::ToTextureFilter(shotManager->GetTextureFilterMin()),
    .magFilter = script::ColorMath::ToTextureFilter(shotManager->GetTextureFilterMag()),
    .layer = layer_,
    .subLayer = subLayer_,
    .sourceRect = shotFrame->rcSrc_,
    .destinationRect = shotFrame->rcDst_,
    .model = transform.toMatrix(),
    .color = script::ColorMath::ARGBToColor(color),
  });
}

void NormalShotObject::Render(BlendMode targetBlend) {
  ShotData *shotData = _GetShotData();
  if (shotData == nullptr) return;

  float sposx = position_.x;
  float sposy = position_.y;
  if (bRoundingPosition_) {
    sposx = roundf(sposx);
    sposy = roundf(sposy);
  }

  float scaleX = 1.0f;
  float scaleY = 1.0f;
  D3DCOLOR color;

  // This runs for every shot once per blend mode, and only one of those draws it: what only drawing needs is worked out here
  auto _Render = [&](ShotData *pData, ShotDataFrame *pFrame) {
    if (pData == nullptr || pFrame == nullptr) return;
    _DefaultShotRender(pData, pFrame, sposx, sposy, atan2f(move_.y, move_.x), scaleX, scaleY, color, targetBlend);
  };

  if (delay_.time > 0) {
    BlendMode objBlendType = GetDelayBlendType();
    objBlendType = objBlendType == BlendMode::NONE ? shotData->GetDelayRenderType() : objBlendType;
    if (objBlendType != targetBlend) return;

    ShotData *delayData = _GetShotData(delay_.id >= 0 ? delay_.id : shotData->GetDefaultDelayID());
    if (delayData) {
      ShotDataFrame *delayFrame = delayData ? delayData->GetFrame(frameWork_) : nullptr;

      scaleX = scaleY = delay_.GetScale();
      if (delay_.scaleMix) {
        scaleX *= scale_.x;
        scaleY *= scale_.y;
      }

      color = (delay_.colorRep != 0) ? delay_.colorRep : shotData->GetDelayColor();
      if (delay_.colorMix) color = script::ColorMath::MultiplyColor(color, color_);
      {
        byte alpha = script::ColorMath::ClampColorByte(((color >> 24) & 0xff) * delay_.GetAlpha());
        color = (color & 0x00ffffff) | (alpha << 24);
      }

      _Render(delayData, delayFrame);
    }
  } else {
    BlendMode objBlendType = GetBlendType();
    objBlendType = objBlendType == BlendMode::NONE ? shotData->GetRenderType() : objBlendType;
    if (objBlendType != targetBlend) return;

    scaleX = scale_.x;
    scaleY = scale_.y;
    color = color_;

    {
      float alphaRate = shotData->GetAlpha() / 255.0f;
      if (frameFadeDelete_ >= 0) alphaRate *= std::clamp<float>((float)frameFadeDelete_ / FRAME_FADEDELETE, 0, 1);
      byte alpha = script::ColorMath::ClampColorByte(((color >> 24) & 0xff) * alphaRate);
      color = (color & 0x00ffffff) | (alpha << 24);
    }

    ShotDataFrame *shotFrame = shotData->GetFrame(frameWork_);
    _Render(shotData, shotFrame);
  }
}

// The one pass Render(BlendMode) draws in, chosen as it chooses it
u8 NormalShotObject::GetRenderBlendMask() {
  ShotData *shotData = _GetShotData();
  if (shotData == nullptr) return 0;

  BlendMode objBlendType;
  if (delay_.time > 0) {
    objBlendType = GetDelayBlendType();
    objBlendType = objBlendType == BlendMode::NONE ? shotData->GetDelayRenderType() : objBlendType;
  } else {
    objBlendType = GetBlendType();
    objBlendType = objBlendType == BlendMode::NONE ? shotData->GetRenderType() : objBlendType;
  }
  return ShotManager::BlendPassBit(objBlendType);
}

void NormalShotObject::_SendDeleteEvent(TypeDelete type) {
  if (typeOwner_ != OWNER_ENEMY) return;
  if (!stageController_->GetShotManager()->IsDeleteEventEnable(type)) return;

  _NotifyShotDeleted(type, position[0], position[1]);
}

void NormalShotObject::SetShotDataID(int id) {
  bool bPreserveSpin = id < 0; // If id is negative, preserve angle and spin

  ShotData *oldData = _GetShotData();
  ShotObject::SetShotDataID(std::abs(id));

  ShotData *shotData = _GetShotData();
  if (shotData != nullptr && oldData != shotData) {
    double newSpin = 0;

    double avMin = shotData->GetAngularVelocityMin();
    double avMax = shotData->GetAngularVelocityMax();
    if (avMin != avMax) {
      Rc<StageInfo> stageInfo = stageController_->GetStageInformation();
      Rc<RandProvider> rand = stageInfo->GetRandProvider();
      newSpin = rand->getReal(avMin, avMax);
    } else
      newSpin = avMin;

    if (!bPreserveSpin) {
      angularVelocity_ = newSpin;
      angle_.z = 0;
    }
    bFixedAngle_ = shotData->IsFixedAngle();
  }
}

//****************************************************************************
// LaserObject(レーザー基本部)
//****************************************************************************
LaserObject::LaserObject(StageController *stageController) : ShotObject(stageController) {
  life_ = 9999999;
  bSpellResist_ = true;

  length_ = 0;
  widthRender_ = 0;
  widthIntersection_ = -1;
  invalidLengthStart_ = 0.1f;
  invalidLengthEnd_ = 0.1f;
  frameGrazeInvalidStart_ = 20;
  itemDistance_ = 24;

  delay_ = DelayParameter(0.5, 3.5, 15.0f);

  move_ = vec2(1, 0);
  lastAngle_ = 0;
}

void LaserObject::Clone(script::ObjectBase *_src) {
  ShotObject::Clone(_src);

  auto src = (LaserObject *)_src;

  length_ = src->length_;
  widthRender_ = src->widthRender_;
  widthIntersection_ = src->widthIntersection_;

  invalidLengthStart_ = src->invalidLengthStart_;
  invalidLengthEnd_ = src->invalidLengthEnd_;
  itemDistance_ = src->itemDistance_;
}

// (A laser whose render width is under four has an intersection width of 0 - width / 4 in whole numbers - and, as in the original
// engine, still hurts: it is a line. Only a laser with no width set at all, -1, has no hit.)
void LaserObject::_AddIntersectionRelativeTarget() {
  IntersectionManager *intersectionManager = stageController_->GetIntersectionManager();

  if ((IsDeleted() || (delay_.time > 0 && !bEnableMotionDelay_) || frameFadeDelete_ >= 0) ||
      (bUserIntersectionMode_ || !bIntersectionEnable_) || pOwnReference_.expired() || widthIntersection_ < 0)
    return;

  ShotData *shotData = _GetShotData();
  if (shotData == nullptr) return;

  ClearIntersected();

  bool res = GetIntersectionTargetList_NoVector(shotData);
  if (res) {
    for (auto &iTarget : listIntersectionTarget_) {
      if (iTarget.first && iTarget.second != nullptr) intersectionManager->AddShotTarget(iTarget.second.get());
    }
  }
}

void LaserObject::_SetOwnShapeTargets() {
  const size_t count = overrideCircles_.size() + overrideBoxes_.size();
  if (listIntersectionTarget_.size() < count) listIntersectionTarget_.resize(count, CreateEmptyIntersection());
  for (auto &i : listIntersectionTarget_)
    i.first = false;

  const auto finish = [&](IntersectionPairType &slot, IntersectionTarget *target) {
    slot.first = true;
    target->SetTargetType(typeOwner_ == OWNER_PLAYER ? IntersectionTarget::TYPE_PLAYER_SHOT
                                                     : IntersectionTarget::TYPE_ENEMY_SHOT);
    target->SetOwner(this, pOwnReference_);
    target->SetIntersectionSpace();
  };

  for (size_t i = 0; i < overrideCircles_.size(); ++i) {
    const geometry::Circle &src = overrideCircles_[i];
    if (src.GetR() <= 0) continue;
    IntersectionPairType &slot = listIntersectionTarget_[i];
    auto *pTarget = targetInSlot<CircleTarget>(slot, IntersectionTarget::SHAPE_CIRCLE);
    pTarget->GetCircle().SetX(static_cast<float>(position[0] + src.GetX()));
    pTarget->GetCircle().SetY(static_cast<float>(position[1] + src.GetY()));
    pTarget->GetCircle().SetR(src.GetR());
    finish(slot, pTarget);
  }
  for (size_t i = 0; i < overrideBoxes_.size(); ++i) {
    const geometry::RoundedBox &src = overrideBoxes_[i];
    if (!src.HasArea()) continue;
    IntersectionPairType &slot = listIntersectionTarget_[overrideCircles_.size() + i];
    auto *pTarget = targetInSlot<BoxTarget>(slot, IntersectionTarget::SHAPE_BOX);
    pTarget->GetBox() = src;
    pTarget->GetBox().SetCenter(vec2{static_cast<float>(position[0]), static_cast<float>(position[1])} + src.GetCenter());
    finish(slot, pTarget);
  }
}

IntersectionObject::IntersectionListType LaserObject::GetIntersectionTargetList() {
  if ((IsDeleted() || (delay_.time > 0 && !bEnableMotionDelay_) || frameFadeDelete_ >= 0) ||
      (bUserIntersectionMode_ || !bIntersectionEnable_) || pOwnReference_.expired() || widthIntersection_ < 0)
    return IntersectionListType();

  ShotData *shotData = _GetShotData();
  if (shotData == nullptr) return IntersectionListType();

  bool res = GetIntersectionTargetList_NoVector(shotData);
  if (res) return listIntersectionTarget_;

  return IntersectionListType();
}

//****************************************************************************
// LooseLaserObject(射出型レーザー)
//****************************************************************************
LooseLaserObject::LooseLaserObject(StageController *stageController) : LaserObject(stageController) {
  typeObject_ = TypeObject::LooseLaser;

  posTail_ = {0, 0};
  posOrigin_ = vec2(0, 0);

  currentLength_ = 0;

  listIntersectionTarget_.push_back(CreateEmptyIntersection());
}

void LooseLaserObject::Clone(script::ObjectBase *_src) {
  LaserObject::Clone(_src);

  auto src = (LooseLaserObject *)_src;

  posTail_ = src->posTail_;
  posOrigin_ = src->posOrigin_;

  currentLength_ = src->currentLength_;
}

void LooseLaserObject::Work() {
  if (frameWork_ == 0) {
    posTail_ = position;
    posOrigin_ = {
        (float)posTail_[0],
        (float)posTail_[1],
    };
  }

  if (enableMovement) {
    _ProcessTransformAct();
    _Move();

    if (delay_.time > 0) {
      --(delay_.time);
      delay_.angle.x += delay_.angle.y;
    }
  }

  _CommonWorkTask();
  //	_AddIntersectionRelativeTarget();
}

void LooseLaserObject::_Move() {
  if (delay_.time == 0 || bEnableMotionDelay_) MoveObject::_Move();
  script::DrawableObject::SetX(static_cast<float>(position[0]));
  script::DrawableObject::SetY(static_cast<float>(position[1]));

  double angleZ = GetDirectionAngle();

  if (delay_.time <= 0 || bEnableMotionDelay_) {
    currentLength_ = hypot(posTail_[0] - position[0], posTail_[1] - position[1]);
    if (currentLength_ >= length_) {
      // float speed = GetSpeed();
      posTail_[0] = position[0] - length_ * move_.x;
      posTail_[1] = position[1] - length_ * move_.y;
    }
  }
  if (lastAngle_ != angleZ) {
    lastAngle_ = angleZ;
    move_ = vec2(cosf(static_cast<float>(lastAngle_)), sinf(static_cast<float>(lastAngle_)));
  }
}

void LooseLaserObject::_DeleteInAutoClip() {
  if (IsDeleted() || !IsAutoDelete()) return;

  irect *const rcStgFrame = stageController_->GetStageInformation()->GetStgFrameRect();
  irect *const rcClipBase = stageController_->GetShotManager()->GetShotDeleteClip();
  irect rcDeleteClip = script::ColorMath::ComputeAutoDeleteClip(*rcStgFrame, *rcClipBase);

  const bool outside = !rcDeleteClip.contains(ivec2{static_cast<int>(position[0]), static_cast<int>(position[1])}) &&
                       !rcDeleteClip.contains(ivec2{static_cast<int>(posTail_[0]), static_cast<int>(posTail_[1])});
  if (_LeaveByProgram(outside) || !outside) return;
  auto objectManager = stageController_->GetMainObjectManager();
  objectManager->DeleteObject(this);
}

bool LooseLaserObject::GetIntersectionTargetList_NoVector(ShotData *shotData) {
  if (HasOwnShapes()) {
    _SetOwnShapeTargets();
    return true;
  }
  if (std::abs(hitboxScale_.x) < 0.01f) return false;

  float invLengthS = (1.0f - (1.0f - invalidLengthStart_) * hitboxScale_.y) * 0.5f;
  float invLengthE = (1.0f - (1.0f - invalidLengthEnd_) * hitboxScale_.y) * 0.5f;

  float lineXS = static_cast<float>(Math::Lerp::Linear(position[0], posTail_[0], invLengthS));
  float lineYS = static_cast<float>(Math::Lerp::Linear(position[1], posTail_[1], invLengthS));
  float lineXE = static_cast<float>(Math::Lerp::Linear(posTail_[0], position[0], invLengthE));
  float lineYE = static_cast<float>(Math::Lerp::Linear(posTail_[1], position[1], invLengthE));

  {
    // (the slots after the first held the script's own hit areas, if it ever gave some)
    for (size_t k = 1; k < listIntersectionTarget_.size(); ++k)
      listIntersectionTarget_[k].first = false;
    IntersectionPairType *pPair = &listIntersectionTarget_[0];
    auto *pTarget = targetInSlot<LineTarget>(*pPair, IntersectionTarget::SHAPE_LINE);
    pPair->first = true;

    geometry::WidthLine *pDstLine = &pTarget->GetLine();
    *pDstLine = geometry::WidthLine(lineXS, lineYS, lineXE, lineYE, widthIntersection_ * hitboxScale_.x);

    pTarget->SetTargetType(typeOwner_ == OWNER_PLAYER ? IntersectionTarget::TYPE_PLAYER_SHOT
                                                      : IntersectionTarget::TYPE_ENEMY_SHOT);
    pTarget->SetOwner(this, pOwnReference_);
    pTarget->SetIntersectionSpace();
  }

  return true;
}

void LooseLaserObject::Render(BlendMode targetBlend) {
  ShotData *shotData = _GetShotData();
  if (shotData == nullptr) return;

  vec2 rPos{};
  vec2 rScale{};
  vec2 rAngle{}; //[cos, sin]
  D3DCOLOR rColor;

  // Render delay
  if (delay_.time > 0) {
    BlendMode objBlendType = GetDelayBlendType();
    objBlendType = objBlendType == BlendMode::NONE ? BlendMode::ADD_ARGB : objBlendType;

    if (objBlendType == targetBlend) {
      ShotData *delayData = _GetShotData(delay_.id >= 0 ? delay_.id : shotData->GetDefaultDelayID());
      if (delayData) {
        ShotDataFrame *delayFrame = delayData ? delayData->GetFrame(frameWork_) : nullptr;

        rPos = bEnableMotionDelay_ ? posOrigin_ : vec2(position_);
        if (bRoundingPosition_) {
          rPos.x = roundf(rPos.x);
          rPos.y = roundf(rPos.y);
        }
        rScale.x = rScale.y = delay_.GetScale();
        rAngle = (delay_.angle.y != 0) ? vec2(cosf(delay_.angle.x), sinf(delay_.angle.x)) : move_;

        rColor = (delay_.colorRep != 0) ? delay_.colorRep : shotData->GetDelayColor();
        if (delay_.colorMix) rColor = script::ColorMath::MultiplyColor(rColor, color_);
        {
          byte alpha = script::ColorMath::ClampColorByte(((rColor >> 24) & 0xff) * delay_.GetAlpha());
          rColor = (rColor & 0x00ffffff) | (alpha << 24);
        }

        _DefaultShotRender(delayData, delayFrame, rPos.x, rPos.y, atan2f(rAngle.y, rAngle.x), rScale.x, rScale.y,
                           rColor, targetBlend);
      }
    }
  }

  // Render laser
  if (delay_.time == 0 || bEnableMotionDelay_) {
    BlendMode objBlendType = GetBlendType();
    objBlendType = objBlendType == BlendMode::NONE ? BlendMode::ADD_ARGB : objBlendType;

    if (objBlendType == targetBlend) {
      ShotDataFrame *shotFrame = shotData->GetFrame(frameWork_);

      float dx = static_cast<float>(posTail_[0] - position[0]);
      float dy = static_cast<float>(posTail_[1] - position[1]);

      if (currentLength_ > 0 && widthRender_ != 0) {
        rPos = vec2(position[0] + posTail_[0], position[1] + posTail_[1]);
        rPos /= 2; // Render from the laser center
        if (bRoundingPosition_) {
          rPos.x = roundf(rPos.x);
          rPos.y = roundf(rPos.y);
        }

        rect *rcDst = shotFrame->GetDestRect();
        rScale.x = widthRender_ / rcDst->width() * scale_.x;
        rScale.y = static_cast<float>(currentLength_ / rcDst->height() * scale_.y);

        rAngle = vec2(dy, -dx) / static_cast<float>(currentLength_);

        rColor = color_;
        {
          float alphaRate = shotData->GetAlpha() / 255.0f;
          if (frameFadeDelete_ >= 0) alphaRate *= std::clamp<float>((float)frameFadeDelete_ / FRAME_FADEDELETE, 0, 1);
          byte alpha = script::ColorMath::ClampColorByte(((rColor >> 24) & 0xff) * alphaRate);
          rColor = (rColor & 0x00ffffff) | (alpha << 24);
        }

        _DefaultShotRender(shotData, shotFrame, rPos.x, rPos.y, atan2f(rAngle.y, rAngle.x), rScale.x, rScale.y,
                           rColor, targetBlend);
      }
    }
  }
}

void LooseLaserObject::_SendDeleteEvent(TypeDelete type) {
  if (typeOwner_ != OWNER_ENEMY) return;
  if (!stageController_->GetShotManager()->IsDeleteEventEnable(type)) return;

  const double ex = position[0];
  const double ey = position[1];
  const bool bMakeItem = delay_.time == 0 || bEnableMotionDelay_;

  for (double itemPos = 0; itemPos < currentLength_; itemPos += itemDistance_) {
    _NotifyShotDeleted(type, ex - itemPos * move_.x, ey - itemPos * move_.y, bMakeItem);
  }
}

//****************************************************************************
// StraightLaserObject(設置型レーザー)
//****************************************************************************
StraightLaserObject::StraightLaserObject(StageController *stageController) : LaserObject(stageController) {
  typeObject_ = TypeObject::StraightLaser;

  angLaser_ = 0;
  frameFadeDelete_ = -1;

  bUseSouce_ = true;
  bUseEnd_ = false;
  idImageEnd_ = -1;

  delaySize_ = vec2(1, 1);

  scaleX_ = 0.05f;

  bLaserExpand_ = true;

  move_ = vec2(1, 0);

  listIntersectionTarget_.push_back(CreateEmptyIntersection());
}

void StraightLaserObject::Clone(script::ObjectBase *_src) {
  LaserObject::Clone(_src);

  auto src = (StraightLaserObject *)_src;

  angLaser_ = src->angLaser_;

  bUseSouce_ = src->bUseSouce_;
  bUseEnd_ = src->bUseEnd_;
  idImageEnd_ = src->idImageEnd_;

  delaySize_ = src->delaySize_;
  scaleX_ = src->scaleX_;
  bLaserExpand_ = src->bLaserExpand_;
}

void StraightLaserObject::Work() {
  if (frameWork_ == 0 && delay_.time == 0) scaleX_ = 1.0f;

  if (enableMovement) {
    _ProcessTransformAct();
    _Move();

    if (!bLaserExpand_ || delay_.time > 0) {
      if (delay_.time > 0) --(delay_.time);
      scaleX_ = std::max(0.05f, scaleX_ - 0.1f);
    } else if (bLaserExpand_)
      scaleX_ = std::min(1.0f, scaleX_ + 0.1f);

    delay_.angle.x += delay_.angle.y;

    if (lastAngle_ != angLaser_) {
      lastAngle_ = angLaser_;
      move_ = vec2(cosf(static_cast<float>(angLaser_)), sinf(static_cast<float>(angLaser_)));
    }
  }

  _CommonWorkTask();
}

void StraightLaserObject::_DeleteInAutoClip() {
  if (IsDeleted() || !IsAutoDelete()) return;

  irect *const rcStgFrame = stageController_->GetStageInformation()->GetStgFrameRect();
  irect *const rcClipBase = stageController_->GetShotManager()->GetShotDeleteClip();
  irect rcDeleteClip = script::ColorMath::ComputeAutoDeleteClip(*rcStgFrame, *rcClipBase);

  double posXE = position[0] + length_ * move_.x;
  double posYE = position[1] + length_ * move_.y;

  const bool outside = !rcDeleteClip.contains(ivec2{static_cast<int>(position[0]), static_cast<int>(position[1])}) &&
                       !rcDeleteClip.contains(ivec2{static_cast<int>(posXE), static_cast<int>(posYE)});
  if (_LeaveByProgram(outside) || !outside) return;
  auto objectManager = stageController_->GetMainObjectManager();
  objectManager->DeleteObject(this);
}

bool StraightLaserObject::GetIntersectionTargetList_NoVector(ShotData *shotData) {
  if (scaleX_ < 1 && typeOwner_ != OWNER_PLAYER) return false;

  if (HasOwnShapes()) {
    _SetOwnShapeTargets();
    return true;
  }

  float length = length_ * hitboxScale_.y;
  if (std::abs(hitboxScale_.x) < 0.01f || std::abs(length) < 0.01f) return false;

  double posXE = position[0] + length * move_.x;
  double posYE = position[1] + length * move_.y;
  float invLenHalfS = invalidLengthStart_ * 0.5f;
  float invLenHalfE = invalidLengthEnd_ * 0.5f;

  float lineXS = static_cast<float>(Math::Lerp::Linear(position[0], posXE, invLenHalfS));
  float lineYS = static_cast<float>(Math::Lerp::Linear(position[1], posYE, invLenHalfS));
  float lineXE = static_cast<float>(Math::Lerp::Linear(posXE, position[0], invLenHalfE));
  float lineYE = static_cast<float>(Math::Lerp::Linear(posYE, position[1], invLenHalfE));

  {
    IntersectionPairType *pPair = &listIntersectionTarget_[0];

    for (size_t k = 1; k < listIntersectionTarget_.size(); ++k)
      listIntersectionTarget_[k].first = false;
    LineTarget *pTarget = dynamic_cast<LineTarget *>(pPair->second.get());
    if (pTarget == nullptr) {
      pTarget = new LineTarget();
      pPair->second.reset(pTarget);
    }
    pPair->first = true;

    geometry::WidthLine *pDstLine = &pTarget->GetLine();
    *pDstLine = geometry::WidthLine(lineXS, lineYS, lineXE, lineYE, widthIntersection_ * hitboxScale_.x);

    pTarget->SetTargetType(typeOwner_ == OWNER_PLAYER ? IntersectionTarget::TYPE_PLAYER_SHOT
                                                      : IntersectionTarget::TYPE_ENEMY_SHOT);
    pTarget->SetOwner(this, pOwnReference_);
    pTarget->SetIntersectionSpace();
  }

  return true;
}

void StraightLaserObject::Render(BlendMode targetBlend) {
  ShotData *shotData = _GetShotData();
  if (shotData == nullptr) return;

  D3DCOLOR rColor;

  // Render laser
  {
    BlendMode objBlendType = GetBlendType();
    objBlendType = objBlendType == BlendMode::NONE ? BlendMode::ADD_ARGB : objBlendType;

    if (objBlendType == targetBlend) {
      ShotDataFrame *shotFrame = shotData->GetFrame(frameWork_);

      vec2 rAngle(move_.y, -move_.x);

      float _renderWd = std::max<float>(std::abs(widthRender_) * scaleX_, 2.0f) * scale_.x;
      float _renderLn = length_ * scale_.y;

      // Render from the laser center
      vec2 rPos = vec2(position[0] * 2 + move_.x * _renderLn, position[1] * 2 + move_.y * _renderLn) / 2.f;
      if (bRoundingPosition_) {
        rPos.x = roundf(rPos.x);
        rPos.y = roundf(rPos.y);
      }

      rect *rcDst = shotFrame->GetDestRect();
      vec2 rScale(_renderWd / rcDst->width(), _renderLn / rcDst->height());

      rColor = color_;
      {
        float alphaRate = shotData->GetAlpha() / 255.0f;
        if (frameFadeDelete_ >= 0)
          alphaRate *= std::clamp<float>((float)frameFadeDelete_ / FRAME_FADEDELETE_LASER, 0, 1);
        byte alpha = script::ColorMath::ClampColorByte(((rColor >> 24) & 0xff) * alphaRate);
        rColor = (rColor & 0x00ffffff) | (alpha << 24);
      }

      // Old matrix pattern negated rAngle relative to the usual rotate-scale shape (the laser
      // texture is authored with a 90-degree offset from the travel direction) - equivalent to
      // rotating by atan2f(-rAngle.y, -rAngle.x).
      _DefaultShotRender(shotData, shotFrame, rPos.x, rPos.y, atan2f(-rAngle.y, -rAngle.x), rScale.x, rScale.y,
                         rColor, targetBlend);
    }
  }

  // Render delay(s)
  if ((bUseSouce_ || bUseEnd_) && (frameFadeDelete_ < 0)) {
    BlendMode objBlendType = GetDelayBlendType();
    objBlendType = objBlendType == BlendMode::NONE ? BlendMode::ADD_ARGB : objBlendType;

    if (objBlendType == targetBlend) {
      rColor = (delay_.colorRep != 0) ? delay_.colorRep : shotData->GetDelayColor();
      if (delay_.colorMix) rColor = script::ColorMath::MultiplyColor(rColor, color_);

      const float delaySizeBase = widthRender_ * 4 / 3.0f;

      auto _AddDelay = [&](vec2 delayPos, int delayID, float delaySize) {
        if (bRoundingPosition_) {
          delayPos.x = roundf(delayPos.x);
          delayPos.y = roundf(delayPos.y);
        }
        delaySize *= delaySizeBase;

        ShotData *delayData = _GetShotData(delay_.id >= 0 ? delay_.id : shotData->GetDefaultDelayID());
        if (delayData) {
          ShotDataFrame *delayFrame = delayData->GetFrame(frameWork_);

          vec2 rAngle = (delay_.angle.y != 0) ? vec2(cosf(delay_.angle.x), sinf(delay_.angle.x)) : move_;
          float rScaleX = delaySize / delayFrame->GetDestRect()->width();
          float rScaleY = delaySize / delayFrame->GetDestRect()->height();

          _DefaultShotRender(delayData, delayFrame, delayPos.x, delayPos.y, atan2f(rAngle.y, rAngle.x), rScaleX,
                             rScaleY, rColor, targetBlend);
        }
      };

      if (bUseSouce_) {
        vec2 delayPos(position_);
        _AddDelay(delayPos, delay_.id, delaySize_.x);
      }
      if (bUseEnd_) {
        vec2 delayPos(position_.x + length_ * cosf(static_cast<float>(angLaser_)), position_.y + length_ * sinf(static_cast<float>(angLaser_)));
        _AddDelay(delayPos, idImageEnd_, delaySize_.y);
      }
    }
  }
}

void StraightLaserObject::_SendDeleteEvent(TypeDelete type) {
  if (typeOwner_ != OWNER_ENEMY) return;
  if (!stageController_->GetShotManager()->IsDeleteEventEnable(type)) return;

  const bool bMakeItem = delay_.time == 0;

  for (double itemPos = 0; itemPos < length_; itemPos += itemDistance_) {
    _NotifyShotDeleted(type, position[0] + itemPos * move_.x, position[1] + itemPos * move_.y, bMakeItem);
  }
}

//****************************************************************************
// CurveLaserObject(曲がる型レーザー)
//****************************************************************************
CurveLaserObject::CurveLaserObject(StageController *stageController) : LaserObject(stageController) {
  typeObject_ = TypeObject::CurveLaser;
  tipDecrement_ = 0.0f;

  invalidLengthStart_ = 0.02f;
  invalidLengthEnd_ = 0.02f;

  itemDistance_ = 6.0f;

  bCap_ = false;
  posOrigin_ = vec2(0, 0);
}

void CurveLaserObject::Clone(script::ObjectBase *_src) {
  LaserObject::Clone(_src);

  auto src = (CurveLaserObject *)_src;

  listPosition_ = src->listPosition_;
  listRectIncrement_ = src->listRectIncrement_;

  posXO_ = src->posXO_;
  posYO_ = src->posYO_;
  tipDecrement_ = src->tipDecrement_;
  bCap_ = src->bCap_;
  posOrigin_ = src->posOrigin_;
}

void CurveLaserObject::Work() {
  if (frameWork_ == 0) {
    posOrigin_.x = static_cast<float>(position[0]);
    posOrigin_.y = static_cast<float>(position[1]);
  }

  if (enableMovement) {
    _ProcessTransformAct();
    _Move();

    if (delay_.time > 0) {
      --(delay_.time);
      delay_.angle.x += delay_.angle.y;
    }
  }

  _CommonWorkTask();
  //	_AddIntersectionRelativeTarget();
}

void CurveLaserObject::_Move() {
  if (delay_.time == 0 || bEnableMotionDelay_) MoveObject::_Move();
  script::DrawableObject::SetX(static_cast<float>(position[0]));
  script::DrawableObject::SetY(static_cast<float>(position[1]));

  {
    double angleZ = GetDirectionAngle();
    if (lastAngle_ != angleZ) {
      lastAngle_ = angleZ;
      move_ = vec2(cosf(static_cast<float>(lastAngle_)), sinf(static_cast<float>(lastAngle_)));
    }

    vec2 newNodePos(position[0], position[1]);
    vec2 newNodeVertF(-move_.y, move_.x); // 90 degrees rotation
    PushNode(CreateNode(newNodePos, newNodeVertF, 1.0f));
  }
}

CurveLaserObject::LaserNode CurveLaserObject::CreateNode(const vec2 &pos, const vec2 &rFac,
                                                               float widthMul, D3DCOLOR col) {
  LaserNode node;
  node.parent = this;
  node.pos = pos;
  {
    float nx = rFac.x;
    float ny = rFac.y;
    node.vertOff[0] = {nx, ny};
    node.vertOff[1] = {-nx, -ny};
  }
  node.widthMul = widthMul;
  node.color = col;
  return node;
}

void CurveLaserObject::NodeRing::PushFront(const LaserNode &node, const size_t maxCount) {
  if (maxCount == 0) {
    count_ = 0;
    return;
  }
  // The oldest nodes are the last ones: dropping them is counting fewer
  if (count_ >= maxCount) count_ = maxCount - 1;

  if (count_ == slots_.size()) {
    // Full below the length: a bigger ring, the nodes in order from its first slot
    const size_t capacity = std::max(count_ + 1, std::min(maxCount, std::max<size_t>(8, slots_.size() * 2)));
    Vec<LaserNode> slots(capacity);
    for (size_t i = 0; i < count_; ++i)
      slots[i] = (*this)[i];
    slots_ = MOVE(slots);
    head_ = 0;
  }

  head_ = head_ == 0 ? slots_.size() - 1 : head_ - 1;
  slots_[head_] = node;
  ++count_;
}

CurveLaserObject::LaserNode *CurveLaserObject::GetNodeAt(size_t index) {
  return index < listPosition_.size() ? &listPosition_[index] : nullptr;
}

void CurveLaserObject::PushNode(const LaserNode &node) {
  // (a negative length keeps every node, as the list's size_t comparison did)
  listPosition_.PushFront(node, length_ < 0 ? SIZE_MAX : static_cast<size_t>(length_));
}

void CurveLaserObject::_DeleteInAutoClip() {
  if (IsDeleted() || !IsAutoDelete()) return;
  ShotManager *shotManager = stageController_->GetShotManager();

  irect *const rcStgFrame = stageController_->GetStageInformation()->GetStgFrameRect();
  irect *const rcClipBase = stageController_->GetShotManager()->GetShotDeleteClip();
  irect rcDeleteClip = script::ColorMath::ComputeAutoDeleteClip(*rcStgFrame, *rcClipBase);

  // Checks if the node is within the bounding rect
  bool anyNodeInRect = false;
  for (size_t i = 0; i < listPosition_.size() && !anyNodeInRect; ++i) {
    const LaserNode &node = listPosition_[i];
    anyNodeInRect = rcDeleteClip.contains(ivec2{static_cast<int>(node.pos.x), static_cast<int>(node.pos.y)});
  }

  // Can't find any node within the bounding rect
  if (!anyNodeInRect) {
    auto objectManager = stageController_->GetMainObjectManager();
    objectManager->DeleteObject(this);
  }
}

bool CurveLaserObject::GetIntersectionTargetList_NoVector(ShotData *shotData) {
  if (HasOwnShapes()) {
    _SetOwnShapeTargets();
    return true;
  }
  if (std::abs(hitboxScale_.x) < 0.01f || std::abs(hitboxScale_.y) < 0.01f) return false;

  IntersectionManager *intersectionManager = stageController_->GetIntersectionManager();

  size_t countPos = listPosition_.size();
  size_t countIntersection = countPos > 0U ? countPos - 1U : 0U;

  if (countIntersection == 0) return false;

  if (listIntersectionTarget_.size() < countIntersection)
    listIntersectionTarget_.resize(countIntersection, CreateEmptyIntersection());
  for (auto &i : listIntersectionTarget_)
    i.first = false;

  float iLengthS = invalidLengthStart_ * 0.5f;
  float iLengthE = 0.5f + (1.0f - invalidLengthEnd_) * 0.5f;
  int posInvalidS = (int)(countPos * iLengthS);
  int posInvalidE = (int)(countPos * iLengthE);
  float iWidth = widthIntersection_ * hitboxScale_.x;

  for (size_t iPos = 0; iPos < countIntersection; ++iPos) {
    IntersectionPairType *pPair = &listIntersectionTarget_[iPos];

    if ((int)iPos < posInvalidS || (int)iPos > posInvalidE) {
      pPair->first = false;
      continue;
    }

    auto *pTarget = targetInSlot<LineTarget>(*pPair, IntersectionTarget::SHAPE_LINE);
    pPair->first = true;

    const vec2 *nodeS = &listPosition_[iPos].pos;
    const vec2 *nodeE = &listPosition_[iPos + 1].pos;

    geometry::WidthLine *pDstLine = &pTarget->GetLine();
    *pDstLine = geometry::WidthLine(nodeS->x, nodeS->y, nodeE->x, nodeE->y, iWidth);

    pTarget->SetTargetType(typeOwner_ == OWNER_PLAYER ? IntersectionTarget::TYPE_PLAYER_SHOT
                                                      : IntersectionTarget::TYPE_ENEMY_SHOT);
    pTarget->SetOwner(this, pOwnReference_);
    pTarget->SetIntersectionSpace();
  }

  return true;
}

void CurveLaserObject::Render(BlendMode targetBlend) {
  ShotData *shotData = _GetShotData();
  if (shotData == nullptr) return;

  // Render delay
  if (delay_.time > 0) {
    BlendMode objBlendType = GetDelayBlendType();
    objBlendType = objBlendType == BlendMode::NONE ? BlendMode::ADD_ARGB : objBlendType;

    if (objBlendType == targetBlend) {
      ShotData *delayData = _GetShotData(delay_.id >= 0 ? delay_.id : shotData->GetDefaultDelayID());
      if (delayData) {
        ShotDataFrame *shotFrame = delayData->GetFrame(frameWork_);

        vec2 rScale{};
        vec2 rAngle{}; //[cos, sin]
        D3DCOLOR rColor;

        vec2 rPos = bEnableMotionDelay_ ? posOrigin_ : vec2(position_);
        if (bRoundingPosition_) {
          rPos.x = roundf(rPos.x);
          rPos.y = roundf(rPos.y);
        }
        rScale.x = rScale.y = delay_.GetScale();
        rAngle = (delay_.angle.y != 0) ? vec2(cosf(delay_.angle.x), sinf(delay_.angle.x)) : move_;

        rColor = (delay_.colorRep != 0) ? delay_.colorRep : shotData->GetDelayColor();
        if (delay_.colorMix) rColor = script::ColorMath::MultiplyColor(rColor, color_);
        {
          byte alpha = script::ColorMath::ClampColorByte(((rColor >> 24) & 0xff) * delay_.GetAlpha());
          rColor = (rColor & 0x00ffffff) | (alpha << 24);
        }

        _DefaultShotRender(delayData, shotFrame, rPos.x, rPos.y, atan2f(rAngle.y, rAngle.x), rScale.x, rScale.y,
                           rColor, targetBlend);
      }
    }
  }

  // Render laser
  if (listPosition_.size() > 1U) {
    BlendMode objBlendType = GetBlendType();
    objBlendType = objBlendType == BlendMode::NONE ? BlendMode::ADD_ARGB : objBlendType;

    if (objBlendType == targetBlend) {
      ShotDataFrame *shotFrame = shotData->GetFrame(frameWork_);

      size_t countPos = listPosition_.size();
      size_t countRect = countPos - 1U;
      size_t halfPos = countRect / 2U;

      const Rc<Texture> &texture = shotFrame->GetVertexBufferContainer()->GetTexture();
      vec2 texSizeInv = vec2(1.0f / texture->width(), 1.0f / texture->height());

      const irect *rcSrcOrg = shotFrame->GetSourceRect();

      float alphaRateShot = shotData->GetAlpha() / 255.0f;
      if (frameFadeDelete_ >= 0) alphaRateShot *= std::clamp<float>((float)frameFadeDelete_ / FRAME_FADEDELETE, 0, 1);

      float baseAlpha = static_cast<float>((color_ >> 24) & 0xff);
      float tipAlpha = baseAlpha * (1.0f - tipDecrement_);

      float rcLen = static_cast<float>(rcSrcOrg->bottom() - rcSrcOrg->top());
      float rcLenH = rcLen * 0.5f;

      float rcInc = (rcLen / (float)countRect) * texSizeInv.y;
      float rectV = rcSrcOrg->top() * texSizeInv.y;

      float incDistFactor = rcLen * texSizeInv.y / widthRender_;
      float rcMidPt = rcLenH * texSizeInv.y;

      listRectIncrement_.resize(countPos);
      std::fill(listRectIncrement_.begin(), listRectIncrement_.end(), 0.0f);
      {
        bool bCappable = false;
        if (bCap_) {
          // :WHAT:

          size_t i = 0;
          size_t iPos = 0;
          float remLen = rcMidPt;

          auto tryCap = [&](size_t node, size_t nodeNext) -> bool {
            if (i > halfPos) // Auto-fails if cap crosses the half-way point
              return false;

            const vec2 *pos = &listPosition_[node].pos;
            const vec2 *posNext = &listPosition_[nodeNext].pos;
            // vec2* off = &itr->vertOff[0];
            // float wid = std::max(hypotf(off->x, off->y) * 2, 1.0f);
            float incDist = hypotf(posNext->x - pos->x, posNext->y - pos->y) * incDistFactor;

            if (listRectIncrement_[iPos] == 0) // Fails if element was already written to
              listRectIncrement_[iPos] = std::min(incDist, remLen);
            else
              return false;

            remLen -= incDist;
            return true;
          };

          // From the head towards the tail, then from the tail towards the head (tryCap fails before it reaches the
          // other end, so the node after the one it caps always exists)
          bCappable = true;
          for (size_t node = 0; bCappable && remLen > 0 && node < countPos; ++node, ++i, ++iPos)
            bCappable = tryCap(node, node + 1);

          i = 0;
          iPos = countPos - 2; // Ends straight up do not work otherwise?
          remLen = rcMidPt;
          for (size_t fromTail = 0; bCappable && remLen > 0 && fromTail < countPos; ++fromTail, ++i, --iPos)
            bCappable = tryCap(countPos - 1 - fromTail, countPos - 2 - fromTail);
        }
        if (!bCappable) // If capping fails (or is disabled), just use the regular increment
          std::fill(listRectIncrement_.begin(), listRectIncrement_.end(), rcInc);
      }

      // The vertices go straight into a batch of the shot manager: the strip each laser drew on its own, with the
      // laser's colour as the batch's object colour
      ShotManager *shotManager = stageController_->GetShotManager();
      const size_t countVert = countPos * 2U;
      const Span<Vertex2D> vertices = shotManager->GetStripBatches().draw(
        engine().frameRenderer().layers(),
        {
          .texture = texture,
          .shader = shader_,
          .blend = targetBlend,
          .minFilter = script::ColorMath::ToTextureFilter(shotManager->GetTextureFilterMin()),
          .magFilter = script::ColorMath::ToTextureFilter(shotManager->GetTextureFilterMag()),
          .color = script::ColorMath::ARGBToColor(color_),
          .layer = layer_,
          .subLayer = subLayer_,
        },
        countVert
      );
      if (vertices.empty()) return;

      float inv_halfPos = 1.0f / halfPos, inv_halfPosDec = 1.0f / (halfPos - 1);
      float halfWidthRender = widthRender_ / 2.0f;

      for (size_t iPos = 0U; iPos < countPos; ++iPos) {
        const LaserNode &node = listPosition_[iPos];
        float nodeAlpha = baseAlpha;
        if (iPos > halfPos)
          nodeAlpha = Math::Lerp::Linear(baseAlpha, tipAlpha, (iPos - halfPos + 1) * inv_halfPos);
        else if (iPos < halfPos)
          nodeAlpha = Math::Lerp::Linear(tipAlpha, baseAlpha, iPos * inv_halfPosDec);
        nodeAlpha = std::max(0.0f, nodeAlpha);

        float renderWd = std::max(halfWidthRender * node.widthMul, 1.0f) * scale_.x;

        D3DCOLOR thisColor = 0xffffffff;
        {
          byte alpha = script::ColorMath::ClampColorByte(nodeAlpha * alphaRateShot);
          thisColor = (thisColor & 0x00ffffff) | (alpha << 24);
        }
        if (node.color != 0xffffffff) thisColor = script::ColorMath::MultiplyColor(thisColor, node.color);

        u8color4 vertColor = script::ColorMath::ARGBToColor(thisColor);

        for (size_t iVert = 0U; iVert < 2U; ++iVert) {
          Vertex2D *pv = &vertices[iPos * 2 + iVert];

          float u = (iVert == 0 ? rcSrcOrg->left() : rcSrcOrg->right()) * texSizeInv.x;

          // World-space absolute positions, exactly like the old baked vertex buffer - the mesh's
          // own transform is left at identity so Transform::toMatrix() doesn't disturb them.
          pv->position = vec3(node.pos.x + node.vertOff[iVert].x * renderWd, node.pos.y + node.vertOff[iVert].y * renderWd,
                              position_.z);
          pv->texCoord = vec2(u, rectV);
          pv->color = vertColor;
        }

        rectV += listRectIncrement_[iPos];
      }
    }
  }
}

void CurveLaserObject::_SendDeleteEvent(TypeDelete type) {
  if (typeOwner_ != OWNER_ENEMY) return;

  if (!stageController_->GetShotManager()->IsDeleteEventEnable(type)) return;

  {
    const bool bMakeItem = delay_.time == 0 || bEnableMotionDelay_;

    size_t countToItem = 0U;
    auto _RequestItem = [&](double ix, double iy) {
      _NotifyShotDeleted(type, ix, iy, bMakeItem);
      ++countToItem;
    };

    float lengthAcc = 0.0;
    for (size_t iPos = 0; iPos + 1 < listPosition_.size(); ++iPos) {
      const vec2 *pos = &listPosition_[iPos].pos;
      const vec2 *posNext = &listPosition_[iPos + 1].pos;
      float nodeDist = hypotf(posNext->x - pos->x, posNext->y - pos->y);
      lengthAcc += nodeDist;

      float createDist = 0U;
      while (lengthAcc >= itemDistance_) {
        float lerpMul = static_cast<float>((itemDistance_ >= nodeDist) ? 0.0 : (createDist / nodeDist));
        _RequestItem(Math::Lerp::Linear(pos->x, posNext->x, lerpMul), Math::Lerp::Linear(pos->y, posNext->y, lerpMul));
        createDist += itemDistance_;
        lengthAcc -= itemDistance_;
      }
    }
  }
}

//****************************************************************************
// ShotPatternGenerator (ECL-style bullets firing)
//****************************************************************************
ShotPatternGenerator::ShotPatternGenerator(StageController *stageController)
    : StageObject(stageController) {
  typeObject_ = TypeObject::ShotPattern;

  idShotData_ = -1;
  typeOwner_ = ShotObject::OWNER_ENEMY;
  typePattern_ = PATTERN_TYPE_FAN;
  typeShot_ = TypeObject::Shot;
  iniBlendType_ = BlendMode::NONE;

  shotWay_ = 1U;
  shotStack_ = 1U;

  basePointX_ = BASEPOINT_RESET;
  basePointY_ = BASEPOINT_RESET;
  basePointOffsetX_ = 0;
  basePointOffsetY_ = 0;
  fireRadiusOffset_ = 0;

  speedBase_ = 1;
  speedArgument_ = 1;
  angleBase_ = 0;
  angleArgument_ = 0;

  delay_ = 0;
  // delayMove_ = false;

  laserWidth_ = 16;
  laserLength_ = 64;
}

void ShotPatternGenerator::Clone(script::ObjectBase *_src) {
  script::ObjectBase::Clone(_src);

  auto src = (ShotPatternGenerator *)_src;

  parent_ = src->parent_;

  idShotData_ = src->idShotData_;
  typeOwner_ = src->typeOwner_;
  typeShot_ = src->typeShot_;
  typePattern_ = src->typePattern_;
  iniBlendType_ = src->iniBlendType_;

  shotWay_ = src->shotWay_;
  shotStack_ = src->shotStack_;

  basePointX_ = src->basePointX_;
  basePointY_ = src->basePointY_;
  basePointOffsetX_ = src->basePointOffsetX_;
  basePointOffsetY_ = src->basePointOffsetY_;
  fireRadiusOffset_ = src->fireRadiusOffset_;

  speedBase_ = src->speedBase_;
  speedArgument_ = src->speedArgument_;
  angleBase_ = src->angleBase_;
  angleArgument_ = src->angleArgument_;

  delay_ = src->delay_;
  // delayMove_ = src->delayMove_;

  laserWidth_ = src->laserWidth_;
  laserLength_ = src->laserLength_;

  listTransformation_ = src->listTransformation_;
}

void ShotPatternGenerator::SetTransformation(size_t off, ShotPatternTransform &entry) {
  if (off >= listTransformation_.size()) listTransformation_.resize(off + 1);
  listTransformation_[off] = entry;
}

void ShotPatternGenerator::FireSet(void *scriptData, StageController *controller,
                                            Vec<int> *idVector) {
  if (idVector) idVector->clear();

  // scriptData is unused: shots register straight into the stage's object manager.
  (void)scriptData;

  Rc<PlayerObject> objPlayer = controller->GetPlayerObject();
  auto objManager = controller->GetMainObjectManager();
  ShotManager *shotManager = controller->GetShotManager();

  Rc<RandProvider> randGenerator = controller->GetStageInformation()->GetRandProvider();

  if (idShotData_ < 0) return;
  if (shotWay_ == 0U || shotStack_ == 0U) return;

  float basePosX = basePointX_;
  float basePosY = basePointY_;
  if (auto parent = parent_.lock()) {
    if (basePointX_ == BASEPOINT_RESET) basePosX = static_cast<float>(parent->position[0]);
    if (basePointY_ == BASEPOINT_RESET) basePosY = static_cast<float>(parent->position[1]);
  }
  basePosX += basePointOffsetX_;
  basePosY += basePointOffsetY_;

  std::list<ShotPatternTransform> transformAsList;
  for (ShotPatternTransform &iTransform : listTransformation_)
    transformAsList.push_back(iTransform);

  auto CreateShot = [&](float _x, float _y, double _ss, double _sa) -> bool {
    if (shotManager->GetShotCountAll() >= ShotManager::SHOT_MAX) return false;

    Rc<ShotObject> objShot;
    switch (typeShot_) {
    case TypeObject::Shot: {
      Rc<NormalShotObject> ptrShot(new NormalShotObject(controller));
      objShot = ptrShot;
      break;
    }
    case TypeObject::LooseLaser: {
      Rc<LooseLaserObject> ptrShot(new LooseLaserObject(controller));
      ptrShot->SetLength(laserLength_);
      ptrShot->SetRenderWidth(laserWidth_);
      objShot = ptrShot;
      break;
    }
    case TypeObject::StraightLaser: {
      Rc<StraightLaserObject> ptrShot(new StraightLaserObject(controller));
      ptrShot->SetLength(laserLength_);
      ptrShot->SetRenderWidth(laserWidth_);
      objShot = ptrShot;
      break;
    }
    case TypeObject::CurveLaser: {
      Rc<CurveLaserObject> ptrShot(new CurveLaserObject(controller));
      ptrShot->SetLength(laserLength_);
      ptrShot->SetRenderWidth(laserWidth_);
      objShot = ptrShot;
      break;
    }
    default:
      break;
    }

    if (objShot == nullptr) return false;

    objShot->SetX(_x);
    objShot->SetY(_y);
    objShot->SetSpeed(_ss);
    objShot->SetDirectionAngle(_sa);
    objShot->SetShotDataID(idShotData_);
    objShot->SetDelay(delay_);
    objShot->SetOwnerType(typeOwner_);

    objShot->SetTransformList(transformAsList);

    objShot->SetBlendType(iniBlendType_);
    // objShot->SetEnableDelayMotion(delayMove_);

    const int idRes = objManager->AddObject(objShot);
    if (idRes < 0) return false;

    shotManager->AddShot(objShot);

    if (idVector) idVector->push_back(idRes);
    return true;
  };

  {
    switch (typePattern_) {
    case PATTERN_TYPE_FAN:
    case PATTERN_TYPE_FAN_AIMED: {
      double ini_angle = angleBase_;
      if (objPlayer != nullptr && typePattern_ == PATTERN_TYPE_FAN_AIMED)
        ini_angle += atan2(objPlayer->GetY() - basePosY, objPlayer->GetX() - basePosX);
      double ang_off_way = (double)(shotWay_ / 2) - (shotWay_ % 2 == 0 ? 0.5 : 0.0);

      for (size_t iWay = 0; iWay < shotWay_; ++iWay) {
        double sa = ini_angle + (iWay - ang_off_way) * angleArgument_;
        double r_fac[2] = {cos(sa), sin(sa)};

        for (size_t iStack = 0; iStack < shotStack_; ++iStack) {
          double ss = speedBase_;
          if (shotStack_ > 1) ss += (speedArgument_ - speedBase_) * (iStack / ((double)shotStack_ - 1));

          float sx = static_cast<float>(basePosX + fireRadiusOffset_ * r_fac[0]);
          float sy = static_cast<float>(basePosY + fireRadiusOffset_ * r_fac[1]);

          CreateShot(sx, sy, ss, sa);
        }
      }
      break;
    }
    case PATTERN_TYPE_RING:
    case PATTERN_TYPE_RING_AIMED: {
      double ini_angle = angleBase_;
      if (objPlayer != nullptr && typePattern_ == PATTERN_TYPE_RING_AIMED)
        ini_angle += atan2(objPlayer->GetY() - basePosY, objPlayer->GetX() - basePosX);

      for (size_t iWay = 0; iWay < shotWay_; ++iWay) {
        double sa_b = ini_angle + ((2.0 * std::numbers::pi) / (double)shotWay_) * iWay;

        for (size_t iStack = 0; iStack < shotStack_; ++iStack) {
          double ss = speedBase_;
          if (shotStack_ > 1) ss += (speedArgument_ - speedBase_) * (iStack / ((double)shotStack_ - 1));

          double sa = sa_b + iStack * angleArgument_;
          float sx = static_cast<float>(basePosX + fireRadiusOffset_ * cos(sa));
          float sy = static_cast<float>(basePosY + fireRadiusOffset_ * sin(sa));

          CreateShot(sx, sy, ss, sa);
        }
      }
      break;
    }
    case PATTERN_TYPE_ARROW:
    case PATTERN_TYPE_ARROW_AIMED: {
      double ini_angle = angleBase_;
      if (objPlayer != nullptr && typePattern_ == PATTERN_TYPE_ARROW_AIMED)
        ini_angle += atan2(objPlayer->GetY() - basePosY, objPlayer->GetX() - basePosX);
      size_t stk_cen = shotStack_ / 2;

      for (size_t iStack = 0U; iStack < shotStack_; ++iStack) {
        double ss = speedBase_;
        if (shotStack_ > 1) {
          if (shotStack_ % 2 == 0) {
            if (shotStack_ > 2) {
              double tmp = static_cast<double>((iStack < stk_cen) ? (stk_cen - iStack - 1) : (iStack - stk_cen));
              ss = speedBase_ + (speedArgument_ - speedBase_) * (tmp / (stk_cen - 1));
            }
          } else {
            double tmp = std::abs((double)iStack - stk_cen);
            ss = speedBase_ + (speedArgument_ - speedBase_) * (tmp / std::max<size_t>(1U, stk_cen - 1));
          }
        }

        for (size_t iWay = 0; iWay < shotWay_; ++iWay) {
          double sa = ini_angle + ((2.0 * std::numbers::pi) / (double)shotWay_) * iWay;
          if (shotStack_ > 1) {
            sa += (double)((shotStack_ % 2 == 0) ? ((double)iStack - (stk_cen - 0.5)) : ((double)iStack - stk_cen)) *
                  angleArgument_;
          }

          float sx = static_cast<float>(basePosX + fireRadiusOffset_ * cos(sa));
          float sy = static_cast<float>(basePosY + fireRadiusOffset_ * sin(sa));

          CreateShot(sx, sy, ss, sa);
        }
      }
      break;
    }
    case PATTERN_TYPE_POLYGON:
    case PATTERN_TYPE_POLYGON_AIMED: {
      double ini_angle = angleBase_;
      if (objPlayer != nullptr && typePattern_ == PATTERN_TYPE_POLYGON_AIMED)
        ini_angle += atan2(objPlayer->GetY() - basePosY, objPlayer->GetX() - basePosX);

      size_t numEdges = shotWay_;
      size_t numShotPerEdge = shotStack_;
      int edgeSkip = static_cast<int>(std::round(Math::RadianToDegree(angleArgument_)));

      double r_fac[2] = {cos(ini_angle), sin(ini_angle)};

      for (size_t iEdge = 0; iEdge < numEdges; ++iEdge) {
        double from_ang = ((2.0 * std::numbers::pi) / numEdges) * (double)iEdge;
        double to_ang = ((2.0 * std::numbers::pi) / numEdges) * (double)((int)iEdge + edgeSkip);
        double from_pos[2] = {cos(from_ang), sin(from_ang)};
        double to_pos[2] = {cos(to_ang), sin(to_ang)};

        for (size_t iShot = 0; iShot < numShotPerEdge; ++iShot) {
          // Will always be just a little short of a full 1, intentional.
          double rate = iShot / (double)numShotPerEdge;

          double _sx_b = Math::Lerp::Linear(from_pos[0], to_pos[0], rate);
          double _sy_b = Math::Lerp::Linear(from_pos[1], to_pos[1], rate);
          double _sx = _sx_b * r_fac[0] + _sy_b * r_fac[1];
          double _sy = _sx_b * r_fac[1] - _sy_b * r_fac[0];
          float sx = static_cast<float>(basePosX + fireRadiusOffset_ * _sx);
          float sy = static_cast<float>(basePosY + fireRadiusOffset_ * _sy);

          double sa = atan2(_sy, _sx);
          double ss = hypot(_sx, _sy) * speedBase_;

          CreateShot(sx, sy, ss, sa);
        }
      }
      break;
    }
    case PATTERN_TYPE_ELLIPSE:
    case PATTERN_TYPE_ELLIPSE_AIMED: {
      double el_pointing_angle = angleBase_;
      if (objPlayer != nullptr && typePattern_ == PATTERN_TYPE_ELLIPSE_AIMED)
        el_pointing_angle += atan2(objPlayer->GetY() - basePosY, objPlayer->GetX() - basePosX);

      double r_eccentricity = speedArgument_ / speedBase_;

      for (size_t iWay = 0; iWay < shotWay_; ++iWay) {
        double angle_cur = (2.0 * std::numbers::pi) / (double)shotWay_ * iWay + angleArgument_;

        double rpos[2] = {1 * cos(angle_cur), r_eccentricity * sin(angle_cur)};
        Math::Rotate2D(rpos, el_pointing_angle, 0, 0);

        double sa = atan2(rpos[1], rpos[0]);
        double ss = hypot(rpos[0], rpos[1]) * speedBase_;
        float sx = static_cast<float>(basePosX + fireRadiusOffset_ * rpos[0]);
        float sy = static_cast<float>(basePosY + fireRadiusOffset_ * rpos[1]);

        CreateShot(sx, sy, ss, sa);
      }
      break;
    }
    case PATTERN_TYPE_SCATTER_ANGLE:
    case PATTERN_TYPE_SCATTER_SPEED:
    case PATTERN_TYPE_SCATTER: {
      double ini_angle = angleBase_;

      for (size_t iWay = 0; iWay < shotWay_; ++iWay) {
        for (size_t iStack = 0; iStack < shotStack_; ++iStack) {
          double ss = speedBase_ +
                      (speedArgument_ - speedBase_) * ((shotStack_ > 1 && typePattern_ == PATTERN_TYPE_SCATTER_ANGLE)
                                                           ? (iStack / ((double)shotStack_ - 1))
                                                           : randGenerator->getReal());

          double sa = ini_angle + ((typePattern_ == PATTERN_TYPE_SCATTER_SPEED)
                                       ? ((2.0 * std::numbers::pi) / (double)shotWay_ * iWay) + angleArgument_ * iStack
                                       : randGenerator->getReal(-angleArgument_, angleArgument_));

          float sx = static_cast<float>(basePosX + fireRadiusOffset_ * cos(sa));
          float sy = static_cast<float>(basePosY + fireRadiusOffset_ * sin(sa));

          CreateShot(sx, sy, ss, sa);
        }
      }
      break;
    }
    case PATTERN_TYPE_LINE:
    case PATTERN_TYPE_LINE_AIMED: {
      double ini_angle = angleBase_;
      double angle_off = angleArgument_ / 2;
      if (objPlayer != nullptr && typePattern_ == PATTERN_TYPE_LINE_AIMED)
        ini_angle += atan2(objPlayer->GetY() - basePosY, objPlayer->GetX() - basePosX);

      double from_ang = ini_angle + angle_off;
      double to_ang = ini_angle - angle_off;

      double from_pos[2] = {cos(from_ang), sin(from_ang)};
      double to_pos[2] = {cos(to_ang), sin(to_ang)};

      for (size_t iWay = 0U; iWay < shotWay_; ++iWay) {
        // Will always be just a little short of a full 1, intentional.
        double rate = shotWay_ > 1 ? (iWay / ((double)shotWay_ - 1)) : 0.5;

        double _sx = Math::Lerp::Linear(from_pos[0], to_pos[0], rate);
        double _sy = Math::Lerp::Linear(from_pos[1], to_pos[1], rate);
        float sx = static_cast<float>(basePosX + fireRadiusOffset_ * _sx);
        float sy = static_cast<float>(basePosY + fireRadiusOffset_ * _sy);

        double sa = atan2(_sy, _sx);
        double _ss = hypot(_sx, _sy);

        for (size_t iStack = 0; iStack < shotStack_; ++iStack) {
          double ss = speedBase_;
          if (shotStack_ > 1) ss += (speedArgument_ - speedBase_) * (iStack / ((double)shotStack_ - 1));

          CreateShot(sx, sy, ss * _ss, sa);
        }
      }
      break;
    }
    case PATTERN_TYPE_ROSE:
    case PATTERN_TYPE_ROSE_AIMED: {
      double ini_angle = angleBase_;
      if (objPlayer != nullptr && typePattern_ == PATTERN_TYPE_ROSE_AIMED)
        ini_angle += atan2(objPlayer->GetY() - basePosY, objPlayer->GetX() - basePosX);

      size_t numPetal = shotWay_;
      size_t numShotPerPetal = shotStack_;
      int petalSkip = static_cast<int>(std::round(Math::RadianToDegree(angleArgument_)));

      double petalGap = (2.0 * std::numbers::pi) / numPetal;
      double angGap = ((2.0 * std::numbers::pi) / (numPetal * numShotPerPetal) * petalSkip);

      for (size_t iStack = 0; iStack < numShotPerPetal; ++iStack) {
        double ss = speedBase_ + (speedArgument_ - speedBase_) * sin(std::numbers::pi / numShotPerPetal * iStack);

        for (size_t iShot = 0; iShot < numPetal; ++iShot) {
          double sa = ini_angle + iShot * petalGap + iStack * angGap;
          float sx = static_cast<float>(basePosX + fireRadiusOffset_ * cos(sa));
          float sy = static_cast<float>(basePosY + fireRadiusOffset_ * sin(sa));

          CreateShot(sx, sy, ss, sa);
        }
      }
      break;
    }
    }
  }
}