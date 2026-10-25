#include "StgSystem.hpp"
#include "../Graphics/Camera.hpp"

#include "../File/FileManager.hpp"
#include "Audio/Audio.hpp"
#include "Configuration/DnhConfiguration.hpp"
#include "Input/Input.hpp"
#include "Utility/InputBindings.hpp"
#include "StgPackageController.hpp"
#include "StgPlayer.hpp"
#include "StgStageScript.hpp"

//****************************************************************************
// StgSystemController
//****************************************************************************
StgSystemController *StgSystemController::base_ = nullptr;

StgSystemController::StgSystemController() {
  stageController_ = nullptr;
  packageController_ = nullptr;
  bPrevWindowFocused_ = true;
}

StgSystemController::~StgSystemController() { _ResetSystem(); }

// DirectGraphics/DirectSoundManager/EFpsController/EFileManager::ClearArchiveFileCache don't
// exist post-migration and have no drop-in replacement identified yet (unlike EFileManager::
// AddArchiveFile in Start(), below, which does). This only ever ran before starting a new game/
// retrying (~StgSystemController, Start()) - both bypassed entirely by the VM-free harness
// (Common/StgHarness.hpp) - so it's stubbed to just the parts that still have a real target
// (script-engine/resource-cache clearing, input remapping) rather than guessed at for the rest.
void StgSystemController::_ResetSystem() {
  ScriptClientBase::randCalls_ = 0;
  ScriptClientBase::prandCalls_ = 0;
  if (scriptEngineCache_) scriptEngineCache_->Clear();

  if (DxScriptResourceCache *dxRsrcCache = DxScriptResourceCache::GetBase()) dxRsrcCache->ClearResource();

  // Ported from the old EDirectInput::ResetVirtualKeyMap() (Common/DnhGcLibImpl.hpp/.cpp, now
  // deleted) - bridges DnhConfiguration's user-configured key bindings into the live Input
  // singleton (source/Input/include/Input/Input.hpp). Nothing else in the codebase currently
  // populates Input's key map at all (grepped - zero other addKeyMap() call sites), so this is
  // the one real place virtual keys become usable.
  applyInputBindings();
}

void StgSystemController::Initialize(Rc<StgSystemInformation> infoSystem) {
  base_ = this;

  infoSystem_ = infoSystem;

  scriptEngineCache_.reset(new ScriptEngineCache());
  commonDataManager_.reset(new ScriptCommonDataManager());
  infoControlScript_.reset(new StgControlScriptInformation());
}

void StgSystemController::Start(Rc<ScriptInformation> infoPlayer, Rc<ReplayInformation> infoReplay) {
  _ResetSystem();

  auto infoMain = infoSystem_->GetMainScriptInformation();

  danmakufu::FileManager &fileManager = danmakufu::FileManager::instance();
  const String &archiveMain = infoMain->pathArchive_;
  if (archiveMain.size() > 0) {
    fileManager.addArchiveFile(archiveMain);
  }

  if (infoPlayer) {
    const String &archivePlayer = infoPlayer->pathArchive_;
    if (archivePlayer.size() > 0) {
      fileManager.addArchiveFile(archivePlayer);
    }
  }

  if (infoSystem_->IsPackageMode()) {
    infoSystem_->SetScene(StgSystemInformation::SCENE_PACKAGE_CONTROL);
    packageController_ = std::make_unique<StgPackageController>(this);
    packageController_->Initialize();
  } else {
    Rc<ReplayInformation::StageData> replayStageData = nullptr;
    if (infoReplay) replayStageData = infoReplay->GetStageData(0);
    Rc<StgStageInformation> infoStage(new StgStageInformation());

    infoStage->SetMainScriptInformation(infoMain);
    infoStage->SetPlayerScriptInformation(infoPlayer);

    StartStgScene(infoStage, replayStageData);
  }
}

void StgSystemController::Work() {
  try {
    _ControlScene();
  } catch (Exception &e) {
    DNH_LOG_ERROR("{}", e.what());
    infoSystem_->SetError(e.what());
  }

  if (infoSystem_->IsRetry()) {
    infoSystem_->SetError("Retry");

    AudioManager::instance().stopAll(); // stop-all-sounds-on-retry

    if (infoSystem_->IsPackageMode()) {
      Rc<StgStageStartData> oldStageStartData;
      Rc<StgPackageInformation> infoPackage = packageController_->GetPackageInformation();
      Vec<Rc<StgStageStartData>> listStageData = infoPackage->GetStageDataList();

      if (listStageData.size() > 0) {
        oldStageStartData = *listStageData.begin();
      } else {
        oldStageStartData = infoPackage->GetNextStageData();
      }

      Rc<StgStageInformation> oldStageInformation = oldStageStartData->infoStage_;

      Rc<StgStageStartData> newStageStartData(new StgStageStartData());
      Rc<StgStageInformation> newStageInformaiton(new StgStageInformation());

      newStageInformaiton->SetMainScriptInformation(oldStageInformation->GetMainScriptInformation());
      newStageInformaiton->SetPlayerScriptInformation(oldStageInformation->GetPlayerScriptInformation());
      newStageInformaiton->SetStageIndex(oldStageInformation->GetStageIndex());
      newStageStartData->infoStage_ = newStageInformaiton;

      infoPackage->SetNextStageData(newStageStartData);
      infoSystem_->ResetRetry();

      StartStgScene(newStageStartData);
    } else {
      DoRetry();
    }
    return;
  }

  if (infoSystem_->IsError() || infoSystem_->IsStgEnd()) {
    bool bRetry = false;
    if (infoSystem_->IsError()) {
      String error = infoSystem_->GetErrorMessage();
      if (error.size() > 0) {
        ErrorDialog::ShowErrorDialog(error);
      } else {
        bRetry = true;
      }
    }

    AudioManager::instance().stopAll(); // stop-all-sounds-on-end

    DoEnd();
    return;
  }
}

void StgSystemController::Render() {
  if (infoSystem_->IsError()) return;

  try {
    int scene = infoSystem_->GetScene();
    switch (scene) {
    case StgSystemInformation::SCENE_STG:
    case StgSystemInformation::SCENE_PACKAGE_CONTROL: {
      RenderScriptObject();
      break;
    }
    case StgSystemInformation::SCENE_END: {
      if (endScene_) endScene_->Render();
      break;
    }
    case StgSystemInformation::SCENE_REPLAY_SAVE: {
      if (replaySaveScene_) replaySaveScene_->Render();
      break;
    }
    }
  } catch (Exception &e) {
    auto &camera2D = danmakufu::Graphics::instance().camera2D();

    camera2D->isEnabled(false);
    camera2D->reset();

    DNH_LOG_ERROR("{}", e.what());
    infoSystem_->SetError(e.what());
  }
}

void StgSystemController::RenderScriptObject() {
  int scene = infoSystem_->GetScene();
  bool bPackageMode = infoSystem_->IsPackageMode();
  bool bPause = false;
  if (scene == StgSystemInformation::SCENE_STG) {
    Rc<StgStageInformation> infoStage = stageController_->GetStageInformation();
    bPause = infoStage->IsPause();
  }

  if (bPause && !bPackageMode) {
    stageController_->GetPauseManager()->Render();
  } else {
    // The old countRender/invalidPriMin/invalidPriMax numeric-range split is gone: there's no
    // single global priority space to split anymore, and the "invalid window" it implemented is
    // now SubLayer::visible (see SetSubLayerVisible/ClearSubLayerVisibility) instead of a call-
    // range split here.
    RenderScriptObject(RenderLayer::Background);
    RenderScriptObject(RenderLayer::World);
    RenderScriptObject(RenderLayer::Stage);

    // (the old replay-FPS-overlay block here was already dead/commented-out code - dropped)
  }
}

// Rewritten from ~250 lines of D3D9-shaped code (manual per-layer camera/viewport push-pop,
// D3DX-Effect per-shader-pass Begin/BeginPass/EndPass/End loops, DirectGraphics fog/render-
// target-clear calls) down to a plain collect pass: FrameRenderer::drawLayer() (Graphics/
// FrameRenderer.cpp) already owns per-layer camera/viewport/depth setup and per-sub-layer shader
// override (SubLayer::shaderOverride, written by DxScriptObjectManager::SetShader - see M2.1),
// so none of that needs doing here anymore. This just walks each (layer, subLayer)'s render list
// and calls obj->Render(), which enqueues into FrameRenderer via DxScriptRenderObject::Render()
// (SetRenderState() then FrameRenderer::instance().layers().enqueue()) - same as every other
// collect-pass call site this session (EnqueueSmokeTestSprite, ScriptObjectRegistry::renderAll()).
// CheckMeshAndClearZBuffer's mid-sequence Z-buffer clear is also gone - it's an unconditional
// `return false` no-op since M2.6 (per-layer depth targets make it moot), so calling it added
// nothing. The STG-frame camera focus/clip itself is pushed into Graphics::instance().camera2D()
// separately, by StgStageInformation::SetStgFrameRect() - not this loop's job.
void StgSystemController::RenderScriptObject(const RenderLayer layer) {
  Rc<StgStageScriptObjectManager> objManagerStage;
  DxScriptObjectManager *objManagerPackage = nullptr;

  Vec<DxScriptObjectManager::RenderList> *pRenderListStage = nullptr;
  Vec<DxScriptObjectManager::RenderList> *pRenderListPackage = nullptr;

  int scene = infoSystem_->GetScene();
  bool bPause = false;
  if (scene == StgSystemInformation::SCENE_STG) {
    Rc<StgStageInformation> infoStage = stageController_->GetStageInformation();
    bPause = infoStage->IsPause();
  }

  bool bValidStage = (scene == StgSystemInformation::SCENE_STG || !infoSystem_->IsPackageMode()) &&
                     stageController_ != nullptr && !bPause;
  if (bValidStage) {
    objManagerStage = stageController_->GetMainObjectManager();
    objManagerStage->PrepareRenderObject();
    pRenderListStage = objManagerStage->GetRenderObjectListPointer(layer);
  }
  if (infoSystem_->IsPackageMode()) {
    objManagerPackage = packageController_->GetMainObjectManager();
    objManagerPackage->PrepareRenderObject();
    pRenderListPackage = objManagerPackage->GetRenderObjectListPointer(layer);
  }

  const bool isWorldLayer = layer == RenderLayer::World;

  if (bValidStage && isWorldLayer) {
    stageController_->GetItemManager()->LoadRenderQueue();
    stageController_->GetShotManager()->LoadRenderQueue();
  }

  const size_t subLayerCount = std::max(
    pRenderListStage ? pRenderListStage->size() : size_t(0), pRenderListPackage ? pRenderListPackage->size() : size_t(0)
  );

  for (size_t iSub = 0; iSub < subLayerCount; ++iSub) {
    if (objManagerStage != nullptr && !bPause) {
      if (bValidStage && isWorldLayer) {
        stageController_->GetItemManager()->Render(static_cast<u16>(iSub));
        stageController_->GetShotManager()->Render(static_cast<u16>(iSub));
      }

      DxScriptObjectManager::RenderList &renderList = (*pRenderListStage)[iSub];
      for (auto &objBase : renderList) {
        if (DxScriptRenderObject *obj = dynamic_cast<DxScriptRenderObject *>(objBase.get())) obj->Render();
      }
      renderList.Clear();

      // Intersection visualizer
      if (isWorldLayer) {
        StgIntersectionManager *itscMgr = stageController_->GetIntersectionManager();
        if (iSub == itscMgr->GetVisualizerRenderSubLayer()) itscMgr->RenderVisualizer();
      }
    }

    if (objManagerPackage) {
      DxScriptObjectManager::RenderList &renderList = (*pRenderListPackage)[iSub];
      for (auto &objBase : renderList) {
        if (DxScriptRenderObject *obj = dynamic_cast<DxScriptRenderObject *>(objBase.get())) obj->Render();
      }
      renderList.Clear();
    }
  }

  if (objManagerStage) objManagerStage->ClearRenderObject();
  if (objManagerPackage) objManagerPackage->ClearRenderObject();
}

void StgSystemController::SetSubLayerVisible(
  const RenderLayer layer, const u16 subLayerMin, const u16 subLayerMax, const bool visible
) {
  RenderLayerStack &layers = FrameRenderer::instance().layers();
  for (u16 i = subLayerMin; i <= subLayerMax; ++i) {
    layers.subLayer(layer, i).visible = visible;
  }
}

void StgSystemController::ClearSubLayerVisibility(const RenderLayer layer) {
  RenderLayerStack &layers = FrameRenderer::instance().layers();
  for (SubLayer &sub : layers.sublayers(layer))
    sub.visible = true;
}

// The old D3D9 immediate-mode renderer mixed 2D and 3D draws within a single scene and needed
// to manually clear the Z-buffer when a "2D coordinate mode" mesh appeared mid-sequence, so
// later 2D draws wouldn't be occluded by 3D depth left behind by the mesh. Mesh (Graphics/
// Mesh.hpp, M2.6) no longer has a coordinate-mode concept - DxScriptMeshObject's
// SetCoordinate2D is now a documented inert no-op - and the OpenGL FrameRenderer's per-layer
// depth targets make this manual mid-sequence clear unnecessary regardless. Always false;
// kept only so the two RenderScriptObject call sites below (still D3D9-shaped, unrewired -
// see M1.7/M2.3) keep compiling.
bool StgSystemController::CheckMeshAndClearZBuffer(DxScriptRenderObject * /*obj*/) { return false; }

void StgSystemController::_ControlScene() {
  // EApplication::IsWindowFocused() (top-level GcLibImpl.hpp) doesn't exist - EApplication is
  // itself unreachable (depends on the same EDirectGraphics/DirectGraphicsPrimaryWindow gap as
  // the real SystemController chain, see plan M2.3) and no other window-focus query has been
  // wired up yet. Window-focus-change notification (EV_APP_LOSE_FOCUS/EV_APP_RESTORE_FOCUS) is
  // stubbed out - documented no-op - rather than guessed at; enableUnfocusedProcessing's other
  // effect (unrelated to this notification) is unaffected.
  if (DnhConfiguration::instance().enableUnfocusedProcessing) {
    // (stubbed - see above)
  }

  if (infoSystem_->IsPackageMode()) {
    packageController_->Work();

    Rc<StgPackageInformation> infoPackage = packageController_->GetPackageInformation();
    if (infoPackage->IsEnd()) {
      infoSystem_->SetStgEnd();
    }
  }

  int scene = infoSystem_->GetScene();
  switch (scene) {
  case StgSystemInformation::SCENE_STG: {
    Rc<StgStageInformation> infoStage = stageController_->GetStageInformation();
    if (!infoStage->IsEnd()) stageController_->Work();

    if (infoStage->IsEnd()) {
      stageController_->CloseScene();
      if (infoSystem_->IsPackageMode()) {
        stageController_->RenderToTransitionTexture();
        if (infoStage->GetResult() == StgStageInformation::RESULT_UNKNOWN) {
          int sceneResult = StgStageInformation::RESULT_CLEARED;
          Rc<StgPlayerObject> objPlayer = stageController_->GetPlayerObject();
          if (objPlayer) {
            int statePlayer = objPlayer->GetState();
            if (statePlayer == StgPlayerObject::STATE_END) sceneResult = StgStageInformation::RESULT_PLAYER_DOWN;
          }
          infoStage->SetResult(sceneResult);
        }
        infoSystem_->SetScene(StgSystemInformation::SCENE_PACKAGE_CONTROL);

        Rc<StgPackageInformation> infoPackage = packageController_->GetPackageInformation();
        infoPackage->FinishCurrentStage();

        if (auto scriptManager = stageController_->GetScriptManager()) {
          scriptManager->CloseScriptOnType(StgStageScript::TYPE_STAGE);
          scriptManager->CloseScriptOnType(StgStageScript::TYPE_ITEM);
          scriptManager->CloseScriptOnType(StgStageScript::TYPE_SHOT);
          scriptManager->CloseScriptOnType(StgStageScript::TYPE_PLAYER);
          scriptManager->CloseScriptOnType(StgStageScript::TYPE_SYSTEM);
          scriptManager->OrphanAllScripts();
        }
      } else
        TransStgEndScene();
    }
    break;
  }
  case StgSystemInformation::SCENE_END:
    endScene_->Work();
    break;
  case StgSystemInformation::SCENE_REPLAY_SAVE:
    replaySaveScene_->Work();
    break;
  }

  if (infoSystem_->IsPackageMode()) {
    // シーン変化時には即座にパッケージ管理機能を実行する
    // パッケージスクリプト内で起動するシーン遷移の描画などが追いつかなくなるため
    if (scene != infoSystem_->GetScene()) {
      packageController_->Work();
    }
  }

  // ELogger's debug info panel (task/object counts) is gone - ELogger : public Singleton<ELogger>,
  // public Logger (Common/DnhGcLibImpl.hpp) has a base class, `Logger`, that's declared nowhere
  // in the repo at all (a genuinely missing type). No confirmed replacement wired up yet, dropped
  // rather than guessed at - unrelated to and doesn't affect the actual scene/script work above.
}

void StgSystemController::StartStgScene(
  Rc<StgStageInformation> infoStage, Rc<ReplayInformation::StageData> replayStageData
) {
  Rc<StgStageStartData> startData(new StgStageStartData());
  startData->infoStage_ = infoStage;
  startData->replayStageData_ = replayStageData;
  StartStgScene(startData);
}

void StgSystemController::StartStgScene(Rc<StgStageStartData> startData) {
  Input::instance().clearKeyState();

  infoSystem_->SetScene(StgSystemInformation::SCENE_STG);

  stageController_ = std::make_unique<StgStageController>(this);
  stageController_->Initialize(startData);
}

void StgSystemController::TransStgEndScene() {
  bool bReplay = false;
  if (stageController_) {
    Rc<StgStageInformation> infoStage = stageController_->GetStageInformation();
    bReplay = infoStage->IsReplay();
  }

  if (!bReplay) {
    Rc<ReplayInformation> infoReplay = CreateReplayInformation();
    infoSystem_->SetActiveReplayInformation(infoReplay);
    endScene_ = std::make_unique<StgEndScene>(this);
    endScene_->Start();
    infoSystem_->SetScene(StgSystemInformation::SCENE_END);
  } else {
    infoSystem_->SetStgEnd();
  }
}

void StgSystemController::TransReplaySaveScene() {
  replaySaveScene_ = std::make_unique<StgReplaySaveScene>(this);
  replaySaveScene_->Start();
  infoSystem_->SetScene(StgSystemInformation::SCENE_REPLAY_SAVE);
}

Rc<ReplayInformation> StgSystemController::CreateReplayInformation() {
  Rc<ReplayInformation> res(new ReplayInformation());

  // メインスクリプト関連
  Rc<StgStageInformation> infoLastStage = stageController_->GetStageInformation();
  Rc<ScriptInformation> infoMain = infoSystem_->GetMainScriptInformation();
  const String &pathMainScript = infoMain->pathScript_;
  String nameMainScript = PathProperty::GetFileName(pathMainScript);

  // 自機関連
  Rc<ScriptInformation> infoPlayer = infoLastStage->GetPlayerScriptInformation();
  const String &pathPlayerScript = infoPlayer->pathScript_;
  String filenamePlayerScript = PathProperty::GetFileName(pathPlayerScript);
  res->SetPlayerScriptFileName(filenamePlayerScript);
  res->SetPlayerScriptID(infoPlayer->id_);
  res->SetPlayerScriptReplayName(infoPlayer->replayName_);

  // システム関連
  int64_t totalScore = infoLastStage->GetScore();
  double fpsAverage = 0;

  // ステージ
  if (infoSystem_->IsPackageMode()) {
    Rc<StgPackageInformation> infoPackage = packageController_->GetPackageInformation();

    auto &listStageData = infoPackage->GetStageDataList();
    for (auto &stageData : listStageData) {
      auto &infoStage = stageData->infoStage_;
      auto replayStageData = infoStage->GetReplayData();
      res->SetStageData(infoStage->GetStageIndex(), replayStageData);

      fpsAverage += replayStageData->GetFramePerSecondAverage();
    }

    if (listStageData.size() > 0) fpsAverage = fpsAverage / listStageData.size();
  } else {
    Rc<ReplayInformation::StageData> replayStageData = infoLastStage->GetReplayData();
    res->SetStageData(0, replayStageData);
    fpsAverage = replayStageData->GetFramePerSecondAverage();
  }

  auto sysTime = LocalDateTime::now();
  res->SetDate(sysTime);
  res->SetTotalScore(totalScore);
  res->SetAverageFps(fpsAverage);

  return res;
}

void StgSystemController::TerminateScriptAll() {
  String error = "Forced termination.";
  if (packageController_) {
    auto scriptManager = packageController_->GetScriptManager();
    if (scriptManager) scriptManager->TerminateScriptAll(error);
  }

  if (stageController_) {
    auto scriptManager = stageController_->GetScriptManager();
    if (scriptManager) scriptManager->TerminateScriptAll(error);

    Rc<StgPauseScene> pauseScene = stageController_->GetPauseManager();
    if (pauseScene) {
      ScriptManager *pauseScriptManager = pauseScene->GetScriptManager();
      if (pauseScriptManager) pauseScriptManager->TerminateScriptAll(error);
    }
  }

  if (endScene_) {
    ScriptManager *scriptManager = endScene_->GetScriptManager();
    if (scriptManager) scriptManager->TerminateScriptAll(error);
  }

  if (replaySaveScene_) {
    ScriptManager *scriptManager = replaySaveScene_->GetScriptManager();
    if (scriptManager) scriptManager->TerminateScriptAll(error);
  }
}

Vec<Weak<ScriptManager>> StgSystemController::GetScriptManagers() {
  Vec<Weak<ScriptManager>> res;

  if (packageController_) res.push_back(packageController_->GetScriptManager());
  if (stageController_) {
    res.push_back(stageController_->GetScriptManager());

    Rc<StgPauseScene> pauseScene = stageController_->GetPauseManager();
    if (pauseScene) res.push_back(pauseScene->GetScriptManagerRef());
  }

  if (endScene_) res.push_back(endScene_->GetScriptManagerRef());
  if (replaySaveScene_) res.push_back(replaySaveScene_->GetScriptManagerRef());

  return res;
}

//****************************************************************************
// StgSystemInformation
//****************************************************************************
StgSystemInformation::StgSystemInformation() {
  scene_ = SCENE_NULL;
  bEndStg_ = false;
  bRetry_ = false;

  pathPauseScript_ = EPathProperty::GetStgDefaultScriptDirectory() + "Default_Pause.txt";
  pathEndSceneScript_ = EPathProperty::GetStgDefaultScriptDirectory() + "Default_EndScene.txt";
  pathReplaySaveSceneScript_ = EPathProperty::GetStgDefaultScriptDirectory() + "Default_ReplaySaveScene.txt";
}

StgSystemInformation::~StgSystemInformation() {}

String StgSystemInformation::GetErrorMessage() {
  String res = "";
  for (auto &str : listError_) {
    if (str == "Retry") continue;
    res += str + "\r\n" + "\r\n";
  }
  return res;
}

bool StgSystemInformation::IsPackageMode() { return infoMain_->type_ == ScriptInformation::TYPE_PACKAGE; }

void StgSystemInformation::ResetRetry() {
  bEndStg_ = false;
  bRetry_ = false;
  listError_.clear();
}
