#include "danmakufu/core/Time.hpp"
#include "danmakufu/graphics/Camera.hpp"
#include "danmakufu/graphics/FrameRenderer.hpp"
#include "danmakufu/configuration/DnhConfiguration.hpp"
#include "danmakufu/core/Log.hpp"
#include "danmakufu/input/Input.hpp"
#include "danmakufu/stage/item/ItemData.hpp"
#include "danmakufu/stage/StageController.hpp"
#include "danmakufu/Engine.hpp"
#include "danmakufu/utility/RandProvider.hpp"

using namespace danmakufu;
using namespace danmakufu::stage;

//*******************************************************************
// StageController
//*******************************************************************
StageController::StageController(PlayerDecider decidePlayer) : decidePlayer_{MOVE(decidePlayer)} {
  Input::instance().clearKeyState();

  infoStage_ = std::make_shared<StageInfo>();

  objectManagerMain_.reset(new ObjectManager(this));
  enemyManager_.reset(new EnemyManager(this));
  shotManager_.reset(new ShotManager(this));
  itemManager_.reset(new ItemManager(this));
  intersectionManager_.reset(new IntersectionManager());

  // "Just above shots" is a reasonable place for the hitbox debug overlay within RenderLayer::World.
  intersectionManager_->SetVisualizerRenderSubLayer(infoStage_->GetShotObjectSubLayer() + 5);

  infoStage_->SetStageStartTime(monotonicNanoseconds());

  if (!CollisionDebug::options().statsPath.empty()) collisionStats_ = std::make_unique<CollisionDebug::Recorder>();
}

StageController::~StageController() {
  if (collisionStats_) collisionStats_->write(CollisionDebug::options().statsPath);
}

void StageController::Work() {
  using Clock = std::chrono::steady_clock;
  using Microseconds = std::chrono::duration<float, std::micro>;
  const auto workStart = Clock::now();

  // Emitters first: they stand in for script tasks that fired from an object, so they fire where those did - after the
  // scripts, before anything is cleaned up or moves.
  emitters_.work(*this);
  // Bullet programs: spawn() and update() before the shots move
  programs_.runPrograms(*this);

  objectManagerMain_->CleanupObject();

  // Keyboard-driven movement (PlayerObject::Move() reads Input directly): before WorkObject()'s state machine and
  // intersection dispatch, so a fresh position is what gets registered as an intersection target this frame.
  Rc<PlayerObject> objPlayer = GetPlayerObject();
  if (objPlayer) objPlayer->Move();

  objectManagerMain_->WorkObject();

  enemyManager_->Work();
  itemManager_->Work();

  const auto registerStart = Clock::now();
  enemyManager_->RegistIntersectionTarget();
  shotManager_->RegistIntersectionTarget();
  const auto registerEnd = Clock::now();
  intersectionManager_->Work();

  if (objPlayer) objPlayer->SendGrazeEvent();
  // graze() and leave(), then this frame's emitted bullets
  programs_.afterCollision(*this);

  // Sprite animations last: they show where everything ended up this frame, and change nothing but what is drawn
  animators_.work(*this);

  infoStage_->AdvanceFrame();

  if (collisionStats_) {
    const IntersectionManager::WorkStats &work = intersectionManager_->GetLastWorkStats();
    collisionStats_->add({
      .registerUs = Microseconds(registerEnd - registerStart).count(),
      .pairUs = work.pairUs,
      .hitUs = work.hitUs,
      .clearUs = work.clearUs,
      .stageUs = Microseconds(Clock::now() - workStart).count(),
      .frameUs = lastWorkStart_ == Clock::time_point{} ? 0.f : Microseconds(workStart - lastWorkStart_).count(),
      .shots = static_cast<float>(shotManager_->GetShotCountAll()),
      .targets = static_cast<float>(work.targets),
      .candidates = static_cast<float>(work.candidates),
      .hits = static_cast<float>(work.hits),
    });
    lastWorkStart_ = workStart;
  }
}

// FrameRenderer::drawLayer() already owns per-layer camera/viewport/depth setup and the per-sub-layer shader override
// (SubLayer::shaderOverride), so all this does is walk each (layer, subLayer)'s render list and call obj->Render(),
// which enqueues into FrameRenderer. The STG-frame camera focus/clip is pushed into Graphics::camera2D() separately,
// by StageInfo::SetStgFrameRect().
void StageController::CollectRenderObjects() {
  objectManagerMain_->PrepareRenderObject(); // sorts the objects into every layer's lists at once
  for (const RenderLayer layer : {RenderLayer::Background, RenderLayer::World, RenderLayer::Stage}) {
    Vec<script::ObjectManager::RenderList> *renderLists = objectManagerMain_->GetRenderObjectListPointer(layer);

    const bool isWorldLayer = layer == RenderLayer::World;
    if (isWorldLayer) {
      itemManager_->LoadRenderQueue();
      shotManager_->LoadRenderQueue();
      // Shots and items may be the only things on their sub-layers
      const size_t count = std::max(itemManager_->GetRenderQueueCount(), shotManager_->GetRenderQueueCount());
      if (count > renderLists->size()) renderLists->resize(count);
    }

    for (size_t iSub = 0; iSub < renderLists->size(); ++iSub) {
      if (isWorldLayer) {
        itemManager_->Render(static_cast<u16>(iSub));
        shotManager_->Render(static_cast<u16>(iSub));
      }

      script::ObjectManager::RenderList &renderList = (*renderLists)[iSub];
      for (auto &objBase : renderList) {
        if (script::DrawableObject *obj = dynamic_cast<script::DrawableObject *>(objBase.get())) obj->Render();
      }
      renderList.Clear();

      if (isWorldLayer && iSub == intersectionManager_->GetVisualizerRenderSubLayer()) {
        intersectionManager_->RenderVisualizer();
      }
    }
  }
  objectManagerMain_->ClearRenderObject();
}

//*******************************************************************
// StageInfo
//*******************************************************************
StageInfo::StageInfo() {
  frame_ = 0;

  rcStgFrame_ = irect::fromLTRB(32, 16, 32 + 384, 16 + 448);
  SetStgFrameRect(rcStgFrame_);

  // The original engine's default render priorities, in this engine's sub-layers of the world layer: player 30, enemy 40 (see
  // Player/Enemy), items 40, shots 50 - so shots are drawn over the player, the enemies and the items.
  subLayerItemObject_ = 40;
  subLayerShotObject_ = 50;

  rand_ = std::make_shared<RandProvider>();
  rand_->initialize((uint32_t)monotonicNanoseconds() ^ 0xf5682aebu);
  score_ = 0;
  graze_ = 0;
  point_ = 0;

  timeStart_ = 0;
}

StageInfo::~StageInfo() {}

void StageInfo::SetStgFrameRect(const irect &rect, bool bUpdateFocusResetValue) {
  rcStgFrame_ = rect;

  // The World layer is drawn into (and clipped to) the stage frame.
  engine().graphics().worldViewport(
    rcStgFrame_.left(), rcStgFrame_.top(), rcStgFrame_.right() - rcStgFrame_.left(),
    rcStgFrame_.bottom() - rcStgFrame_.top()
  );

  if (bUpdateFocusResetValue) {
    auto &camera2D = engine().graphics().camera2D();

    vec2 pos = {(rcStgFrame_.right() - rcStgFrame_.left()) / 2.0f, (rcStgFrame_.bottom() - rcStgFrame_.top()) / 2.0f};
    camera2D->resetFocus(pos);
    camera2D->reset();
  }
}

uint16_t StageController::GetEventObjectType(const int idObject) {
  // The C# host names these numbers too (StageObjectKind, StageEvents.cs): they have to stay what it expects
  static_assert(static_cast<int>(TypeObject::Player) == 128 && static_cast<int>(TypeObject::Enemy) == 131);
  static_assert(static_cast<int>(TypeObject::Shot) == 134 && static_cast<int>(TypeObject::Item) == 139);

  script::ObjectBase *obj = objectManagerMain_->GetObjectPointer(idObject);
  return obj ? static_cast<uint16_t>(obj->GetObjectType()) : 0;
}
