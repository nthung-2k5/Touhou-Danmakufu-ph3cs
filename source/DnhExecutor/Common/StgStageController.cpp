#include "../Graphics/Camera.hpp"
#include "../Graphics/FrameRenderer.hpp"
#include "Configuration/DnhConfiguration.hpp"
#include "Core/Log.hpp"
#include "Input/Input.hpp"
#include "StgStageController.hpp"

using namespace danmakufu;

//*******************************************************************
// StgStageController
//*******************************************************************
StgStageController::StgStageController() {
  Input::instance().clearKeyState();

  infoStage_ = std::make_shared<StgStageInformation>();

  objectManagerMain_.reset(new StgObjectManager(this));
  enemyManager_.reset(new StgEnemyManager(this));
  shotManager_.reset(new StgShotManager(this));
  itemManager_.reset(new StgItemManager(this));
  intersectionManager_.reset(new StgIntersectionManager());

  // "Just above shots" is a reasonable place for the hitbox debug overlay within RenderLayer::World.
  intersectionManager_->SetVisualizerRenderSubLayer(infoStage_->GetShotObjectSubLayer() + 5);

  infoStage_->SetStageStartTime(monotonicNanoseconds());
}

StgStageController::~StgStageController() = default;

void StgStageController::Work() {
  objectManagerMain_->CleanupObject();

  // Keyboard-driven movement (StgPlayerObject::Move() reads Input directly): before WorkObject()'s state machine and
  // intersection dispatch, so a fresh position is what gets registered as an intersection target this frame.
  Rc<StgPlayerObject> objPlayer = GetPlayerObject();
  if (objPlayer) objPlayer->Move();

  objectManagerMain_->WorkObject();

  enemyManager_->Work();
  shotManager_->Work();
  itemManager_->Work();

  enemyManager_->RegistIntersectionTarget();
  shotManager_->RegistIntersectionTarget();
  intersectionManager_->Work();

  if (objPlayer) objPlayer->SendGrazeEvent();

  infoStage_->AdvanceFrame();
}

// FrameRenderer::drawLayer() already owns per-layer camera/viewport/depth setup and the per-sub-layer shader override
// (SubLayer::shaderOverride), so all this does is walk each (layer, subLayer)'s render list and call obj->Render(),
// which enqueues into FrameRenderer. The STG-frame camera focus/clip is pushed into Graphics::camera2D() separately,
// by StgStageInformation::SetStgFrameRect().
void StgStageController::CollectRenderObjects() {
  for (const RenderLayer layer : {RenderLayer::Background, RenderLayer::World, RenderLayer::Stage}) {
    objectManagerMain_->PrepareRenderObject();
    Vec<DxScriptObjectManager::RenderList> *renderLists = objectManagerMain_->GetRenderObjectListPointer(layer);

    const bool isWorldLayer = layer == RenderLayer::World;
    if (isWorldLayer) {
      itemManager_->LoadRenderQueue();
      shotManager_->LoadRenderQueue();
    }

    for (size_t iSub = 0; iSub < renderLists->size(); ++iSub) {
      if (isWorldLayer) {
        itemManager_->Render(static_cast<u16>(iSub));
        shotManager_->Render(static_cast<u16>(iSub));
      }

      DxScriptObjectManager::RenderList &renderList = (*renderLists)[iSub];
      for (auto &objBase : renderList) {
        if (DxScriptRenderObject *obj = dynamic_cast<DxScriptRenderObject *>(objBase.get())) obj->Render();
      }
      renderList.Clear();

      if (isWorldLayer && iSub == intersectionManager_->GetVisualizerRenderSubLayer()) {
        intersectionManager_->RenderVisualizer();
      }
    }

    objectManagerMain_->ClearRenderObject();
  }
}

//*******************************************************************
// StgStageInformation
//*******************************************************************
StgStageInformation::StgStageInformation() {
  frame_ = 0;

  rcStgFrame_ = irect::fromLTRB(32, 16, 32 + 384, 16 + 448);
  SetStgFrameRect(rcStgFrame_);

  // Items stay below shots, preserving the old scheme's relative order (40 < 50).
  subLayerItemObject_ = 10;
  subLayerShotObject_ = 20;

  rand_ = std::make_shared<RandProvider>();
  rand_->initialize((uint32_t)monotonicNanoseconds() ^ 0xf5682aebu);
  score_ = 0;
  graze_ = 0;
  point_ = 0;

  timeStart_ = 0;
}

StgStageInformation::~StgStageInformation() {}

void StgStageInformation::SetStgFrameRect(const irect &rect, bool bUpdateFocusResetValue) {
  rcStgFrame_ = rect;

  // The World layer is drawn into (and clipped to) the stage frame.
  Graphics::instance().worldViewport(
    rcStgFrame_.left(), rcStgFrame_.top(), rcStgFrame_.right() - rcStgFrame_.left(),
    rcStgFrame_.bottom() - rcStgFrame_.top()
  );

  if (bUpdateFocusResetValue) {
    auto &camera2D = Graphics::instance().camera2D();

    vec2 pos = {(rcStgFrame_.right() - rcStgFrame_.left()) / 2.0f, (rcStgFrame_.bottom() - rcStgFrame_.top()) / 2.0f};
    camera2D->resetFocus(pos);
    camera2D->reset();
  }
}
