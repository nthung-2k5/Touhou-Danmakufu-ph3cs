
#include "../Graphics/Camera.hpp"
#include "../Utility/FpsController.hpp"
#include "Configuration/DnhConfiguration.hpp"
#include "Core/Log.hpp"
#include "Input/Input.hpp"
#include "StgStageController.hpp"
#include "StgSystem.hpp"

// StgStageController.hpp/StgSystem.hpp declare classes deriving from DxScript*-family types
// (GcLib/DxObject.hpp), which live in namespace danmakufu, unqualified - this needs to be in
// scope for those headers' own class declarations to resolve, not just this file's own body.
using namespace danmakufu;

//*******************************************************************
// StgStageController
//*******************************************************************
StgStageController::StgStageController(StgSystemController *systemController) {
  systemController_ = systemController;
  infoSystem_ = systemController_->GetSystemInformation();
}

StgStageController::~StgStageController() {
  if (scriptManager_) {
    scriptManager_->OrphanAllScripts();
  }
}

void StgStageController::Initialize(Rc<StgStageStartData> startData, bool bLoadScripts) {
  // ELogger::GetInstance()/GetInfoPanel() are gone - ELogger : public Singleton<ELogger>, public
  // Logger (Common/DnhGcLibImpl.hpp) has a base class, `Logger`, that's declared nowhere in the
  // repo at all (a genuinely missing type, not just a dead call site - grepped, zero hits). The
  // real, confirmed-working logging replacement is the quill-based DNH_LOG_* macros (Core/Log.hpp,
  // already used elsewhere this session) - used below in place of ELogger::WriteTop(). The
  // ImGui-based debug info panel (infoLog->SetInfo() below) has no confirmed replacement wired up
  // yet - those calls are dropped (documented no-op), not the logging itself.

  Input::instance().clearKeyState();

  auto infoStage = startData->infoStage_;
  auto replayStageData = startData->replayStageData_;
  auto prevStageData = startData->prevStageInfo_;
  auto prevPlayerInfo = startData->prevPlayerInfo_;

  infoStage_ = infoStage;
  infoStage_->SetReplay(replayStageData != nullptr);

  // KeyReplayManager setup (input recording for stage replays) is gone - see the class comment
  // in StgStageController.hpp. replayStageData is still stored on infoStage_ below since
  // GetReplayData()/AddFramePerSecond() etc. (score/graze/FPS-log bookkeeping, not key recording)
  // are read elsewhere unconditionally.
  {
    if (replayStageData == nullptr) replayStageData.reset(new ReplayInformation::StageData());
    infoStage_->SetReplayData(replayStageData);
  }

  {
    // EFpsController doesn't exist post-migration - infoSlow_ used to be centrally ticked by it
    // (a per-frame FPS-throttle registry), but the only reader of GetSlowInformation() is
    // StgStageScript.cpp's pseudo-slow-motion script bindings, which don't need that central
    // ticking - owning it directly is enough.
    slowStorage_ = std::make_unique<PseudoSlowInformation>();
    infoSlow_ = slowStorage_.get();
  }

  if (prevStageData) {
    infoStage_->SetScore(prevStageData->GetScore());
    infoStage_->SetGraze(prevStageData->GetGraze());
    infoStage_->SetPoint(prevStageData->GetPoint());
  }

  if (!infoStage_->IsReplay()) {
    uint32_t randSeed = infoStage_->GetRandProvider()->getSeed();
    replayStageData->SetRandSeed(randSeed);

    Rc<ScriptInformation> infoParent =
        systemController_->GetSystemInformation()->GetMainScriptInformation();
    Rc<ScriptInformation> infoMain = infoStage_->GetMainScriptInformation();
    const String &pathParentScript = infoParent->pathScript_;
    const String &pathMainScript = infoMain->pathScript_;
    String filenameMainScript = PathProperty::GetFileName(pathMainScript);
    String pathMainScriptRelative = PathProperty::GetRelativeDirectory(pathParentScript, pathMainScript);

    replayStageData->SetMainScriptID(infoMain->id_);
    replayStageData->SetMainScriptName(filenameMainScript);
    replayStageData->SetMainScriptRelativePath(pathMainScriptRelative);
    replayStageData->SetStartScore(infoStage_->GetScore());
    replayStageData->SetGraze(infoStage_->GetGraze());
    replayStageData->SetPoint(infoStage_->GetPoint());
  } else { // Replay
    uint32_t randSeed = replayStageData->GetRandSeed();
    infoStage_->GetRandProvider()->initialize(randSeed);

    // keyReplayManager_->ReadRecord(...) is gone along with KeyReplayManager (see the class
    // comment in StgStageController.hpp) - replaying a recorded key sequence isn't possible
    // without it; this branch is unreachable in the VM-free harness anyway (StgHarness never
    // supplies replay data, so infoStage_->IsReplay() is always false there).

    infoStage_->SetScore(replayStageData->GetStartScore());
    infoStage_->SetGraze(replayStageData->GetGraze());
    infoStage_->SetPoint(replayStageData->GetPoint());

    prevPlayerInfo.reset(new StgPlayerInformation());
    prevPlayerInfo->SetLife(replayStageData->GetPlayerLife());
    prevPlayerInfo->SetSpell(replayStageData->GetPlayerBombCount());
    prevPlayerInfo->SetPower(replayStageData->GetPlayerPower());
    prevPlayerInfo->SetRebirthFrame(replayStageData->GetPlayerRebirthFrame());
  }

  objectManagerMain_.reset(new StgStageScriptObjectManager(this));
  scriptManager_.reset(new StgStageScriptManager(this));

  enemyManager_.reset(new StgEnemyManager(this));
  shotManager_.reset(new StgShotManager(this));
  itemManager_.reset(new StgItemManager(this));
  intersectionManager_.reset(new StgIntersectionManager());
  pauseManager_.reset(new StgPauseScene(systemController_));

  // No more priCameraFocusPermit_ to derive from - "just above shots" is a reasonable default
  // ordering for the hitbox debug overlay within RenderLayer::World.
  intersectionManager_->SetVisualizerRenderSubLayer(infoStage->GetShotObjectSubLayer() + 5);

  // It's a package script, link its manager with the stage's
  if (auto packageController = systemController_->GetPackageController()) {
    Rc<ScriptManager> packageScriptManager =
        std::dynamic_pointer_cast<ScriptManager>(packageController->GetScriptManager());
    Rc<ScriptManager> stageScriptManager = std::dynamic_pointer_cast<ScriptManager>(scriptManager_);
    ScriptManager::AddRelativeScriptManagerMutual(packageScriptManager, stageScriptManager);
  }

  // Everything below this point exists purely to load and run old-VM Danmakufu scripts (system/
  // player/main/background). A VM-free harness (Common/StgHarness.hpp) skips all of it - shots/
  // enemies/items/player are driven directly via the new .NET interop instead of a script calling
  // into StgStageScript's Func_* bindings - but still needs every manager constructed above.
  if (bLoadScripts) {
    Rc<ScriptInformation> infoMain = infoStage_->GetMainScriptInformation();
    String dirInfo = PathProperty::GetFileDirectory(infoMain->pathScript_);

    DNH_LOG_INFO(
      "Main script: [{}]", PathProperty::ReduceModuleDirectory(infoMain->pathScript_).c_str()
    );

    {
      String pathSystemScript = infoMain->pathSystem_;
      if (pathSystemScript == ScriptInformation::DEFAULT)
        pathSystemScript = EPathProperty::GetStgDefaultScriptDirectory() + "Default_System.txt";
      if (pathSystemScript.size() > 0) {
        pathSystemScript = EPathProperty::ExtendRelativeToFull(dirInfo, pathSystemScript);
        DNH_LOG_INFO(
          "System script: [{}]", PathProperty::ReduceModuleDirectory(pathSystemScript).c_str()
        );

        auto script = scriptManager_->LoadScript(scriptManager_, pathSystemScript, StgStageScript::TYPE_SYSTEM);
        scriptManager_->StartScript(script);
      }
    }

    Rc<StgPlayerObject> objPlayer = nullptr;
    Rc<ScriptInformation> infoPlayer = infoStage_->GetPlayerScriptInformation();
    const String &pathPlayerScript = infoPlayer->pathScript_;

    if (pathPlayerScript.size() > 0) {
      DNH_LOG_INFO(
        "Player script: [{}]", PathProperty::ReduceModuleDirectory(pathPlayerScript).c_str()
      );
      int idPlayer = scriptManager_->GetObjectManager()->CreatePlayerObject();
      objPlayer = std::dynamic_pointer_cast<StgPlayerObject>(GetMainRenderObject(idPlayer));

      if (systemController_->GetSystemInformation()->IsPackageMode()) objPlayer->SetEnableStateEnd(false);

      auto script = scriptManager_->LoadScript(scriptManager_, pathPlayerScript, StgStageScript::TYPE_PLAYER);
      _SetupReplayTargetCommonDataArea(script);

      Rc<StgStagePlayerScript> scriptPlayer = std::dynamic_pointer_cast<StgStagePlayerScript>(script);
      objPlayer->SetScript(scriptPlayer.get());

      scriptManager_->SetPlayerScript(script);
      scriptManager_->StartScript(script);

      if (prevPlayerInfo) objPlayer->SetPlayerInformation(prevPlayerInfo);
    }
    if (objPlayer) infoStage_->SetPlayerObjectInformation(objPlayer->GetPlayerInformation());

    if (infoMain->type_ == ScriptInformation::TYPE_SINGLE) {
      String pathMainScript = EPathProperty::GetSystemResourceDirectory() + "script/System_SingleStage.txt";
      auto script = scriptManager_->LoadScript(scriptManager_, pathMainScript, StgStageScript::TYPE_STAGE);
      scriptManager_->StartScript(script);
    } else if (infoMain->type_ == ScriptInformation::TYPE_PLURAL) {
      String pathMainScript = EPathProperty::GetSystemResourceDirectory() + "script/System_PluralStage.txt";
      auto script = scriptManager_->LoadScript(scriptManager_, pathMainScript, StgStageScript::TYPE_STAGE);
      scriptManager_->StartScript(script);
    } else {
      const String &pathMainScript = infoMain->pathScript_;
      if (pathMainScript.size() > 0) {
        auto script = scriptManager_->LoadScript(scriptManager_, pathMainScript, StgStageScript::TYPE_STAGE);
        _SetupReplayTargetCommonDataArea(script);
        scriptManager_->StartScript(script);
      }
    }

    {
      String pathBack = infoMain->pathBackground_;
      if (pathBack == ScriptInformation::DEFAULT) pathBack = "";
      if (pathBack.size() > 0) {
        pathBack = EPathProperty::ExtendRelativeToFull(dirInfo, pathBack);
        DNH_LOG_INFO(
          "Background script: [{}]", PathProperty::ReduceModuleDirectory(pathBack).c_str()
        );
        auto script = scriptManager_->LoadScript(scriptManager_, pathBack, StgStageScript::TYPE_STAGE);
        scriptManager_->StartScript(script);
      }
    }

    if (!infoStage_->IsReplay()) {
      Rc<StgPlayerObject> objPlayer = GetPlayerObject();
      if (objPlayer) {
        replayStageData->SetPlayerLife(objPlayer->GetLife());
        replayStageData->SetPlayerBombCount(objPlayer->GetSpell());
        replayStageData->SetPlayerPower(objPlayer->GetPower());
        replayStageData->SetPlayerRebirthFrame(objPlayer->GetRebirthFrame());
      }
      const String &pathPlayerScript = infoPlayer->pathScript_;
      String filenamePlayerScript = PathProperty::GetFileName(pathPlayerScript);
      replayStageData->SetPlayerScriptFileName(filenamePlayerScript);
      replayStageData->SetPlayerScriptID(infoPlayer->id_);
      replayStageData->SetPlayerScriptReplayName(infoPlayer->replayName_);
    }
  }

  infoStage_->SetStageStartTime(monotonicNanoseconds());
}

void StgStageController::CloseScene() {
  // No EFpsController deregistration needed anymore - infoSlow_/slowStorage_ is owned directly
  // (see Initialize()), never registered with any central ticker.

  // リプレイ
  if (!infoStage_->IsReplay()) {
    // keyReplayManager_->WriteRecord(...) is gone along with KeyReplayManager (see the class
    // comment in StgStageController.hpp) - nothing to serialize the recorded key sequence from,
    // so replayStageData is left without one; score/end-frame bookkeeping below is unaffected.
    Rc<ReplayInformation::StageData> replayStageData = infoStage_->GetReplayData();

    // 最終フレーム
    uint32_t stageFrame = infoStage_->GetCurrentFrame();
    replayStageData->SetEndFrame(stageFrame);

    replayStageData->SetLastScore(infoStage_->GetScore());
  }
}

void StgStageController::_SetupReplayTargetCommonDataArea(Rc<ManagedScript> pScript) {
  auto script = std::dynamic_pointer_cast<StgStageScript>(pScript);
  if (script == nullptr) return;

  const gstd::value &res = script->RequestEvent(StgStageScript::EV_REQUEST_REPLAY_TARGET_COMMON_AREA);
  if (!res.has_data()) return;
  type_data::type_kind kindRes = res.get_type()->get_kind();
  if (kindRes != type_data::type_kind::tk_array) return;

  Rc<ReplayInformation::StageData> replayStageData = infoStage_->GetReplayData();
  BTreeSet<String> listArea;

  for (size_t iArray = 0; iArray < res.length_as_array(); ++iArray) {
    const value &arrayValue = res[iArray];
    String area = arrayValue.as_string();
    listArea.insert(area);
  }

  auto scriptCommonDataManager = systemController_->GetCommonDataManager();
  if (!infoStage_->IsReplay()) {
    for (auto &area : listArea) {
      auto areaInManager = scriptCommonDataManager->GetArea(area);
      replayStageData->commonData(area, areaInManager);
    }
  } else {
    for (auto &area : listArea) {
      auto areaInReplay = replayStageData->commonData(area);
      scriptCommonDataManager->SetArea(area, MOVE(areaInReplay));
    }
  }
}

void StgStageController::Work() {
  Input &input = Input::instance();
  auto infoSystem = systemController_->GetSystemInformation();

  bool bPackageMode = infoSystem->IsPackageMode();

  bool bPermitRetryKey = !input.isTargetKeyCode(SDL::SCANCODE_BACKSPACE);
  if (!bPackageMode && bPermitRetryKey && input.getKeyState(SDL::SCANCODE_BACKSPACE) == KeyState::KEY_PUSH) {
    // リトライ
    if (!infoStage_->IsReplay()) {
      infoSystem->SetRetry();
      return;
    }
  }

  bool bCurrentPause = infoStage_->IsPause();
  if (bPackageMode && bCurrentPause) {
    // パッケージモードで停止中の場合は、パッケージスクリプトで処理する
    return;
  }

  bool bPauseKey = (input.getVirtualKeyState(VirtualKey::KEY_PAUSE) == KeyState::KEY_PUSH);
  if (bPauseKey && !bPackageMode) {
    // 停止キー押下
    if (!bCurrentPause)
      pauseManager_->Start();
    else
      pauseManager_->Finish();
  } else {
    if (!bCurrentPause) {
      // keyReplayManager_->Update() is gone along with KeyReplayManager (see the class comment
      // in StgStageController.hpp) - nothing to record key state into.

      // Clean up objects
      objectManagerMain_->CleanupObject();

      // Process all non-player scripts
      scriptManager_->Work(StgStageScript::TYPE_SYSTEM);
      scriptManager_->Work(StgStageScript::TYPE_STAGE);
      scriptManager_->Work(StgStageScript::TYPE_SHOT);
      scriptManager_->Work(StgStageScript::TYPE_ITEM);

      Rc<StgPlayerObject> objPlayer = GetPlayerObject();

      // Move the player
      if (objPlayer) objPlayer->Move();
      // Process the player script
      scriptManager_->Work(StgStageScript::TYPE_PLAYER);

      // Skip all this if the stage has already ended
      if (infoStage_->IsEnd()) return;
      objectManagerMain_->WorkObject();

      enemyManager_->Work();
      shotManager_->Work();
      itemManager_->Work();

      // Process intersections
      enemyManager_->RegistIntersectionTarget();
      shotManager_->RegistIntersectionTarget();
      intersectionManager_->Work();

      // Process graze events
      if (objPlayer) objPlayer->SendGrazeEvent();

      if (!infoStage_->IsReplay()) {
        // Add FPS entry to the replay data
        uint32_t stageFrame = infoStage_->GetCurrentFrame();
        if (stageFrame % 60 == 0) {
          auto replayStageData = infoStage_->GetReplayData();
          float framePerSecond = danmakufu::FpsController::instance().currentWorkFps();
          replayStageData->AddFramePerSecond(framePerSecond);
        }
      }

      infoStage_->AdvanceFrame();
    } else {
      pauseManager_->Work();
    }
  }

  // ELogger's debug info panel (shot/enemy/item counts) is gone along with ELogger itself (see
  // Initialize()'s comment) - no confirmed replacement wired up yet, dropped rather than guessed at.
}

void StgStageController::WorkMinimal() {
  // Cleanup + object work (drives DxScriptRenderObject-family Work()/state), same as Work()'s
  // corresponding lines - just without the script-manager/input/pause/retry/replay wrapping
  // around it, since none of that exists in the VM-free harness.
  objectManagerMain_->CleanupObject();

  // Keyboard-driven movement (StgPlayerObject::Move() reads Input::instance() directly, no
  // script needed) - same ordering as the real Work(): before WorkObject()'s state-machine/
  // intersection dispatch, so a fresh position is what gets registered as an intersection target
  // this frame.
  Rc<StgPlayerObject> objPlayer = GetPlayerObject();
  if (objPlayer) objPlayer->Move();

  objectManagerMain_->WorkObject();

  enemyManager_->Work();
  shotManager_->Work();
  itemManager_->Work();

  enemyManager_->RegistIntersectionTarget();
  shotManager_->RegistIntersectionTarget();
  intersectionManager_->Work();

  // Safe with no player script attached - StgPlayerObject::SendGrazeEvent() null-checks its own
  // script_ pointer (see StgPlayer.cpp) and still updates the real graze count either way.
  if (objPlayer) objPlayer->SendGrazeEvent();

  infoStage_->AdvanceFrame();
}

void StgStageController::Render() {
  bool bPause = infoStage_->IsPause();
  if (!bPause) {
    objectManagerMain_->RenderObject();

    if (infoStage_->IsReplay()) {
      // リプレイ中
    }
  } else {
    // 停止
    pauseManager_->Render();
  }
}

// D3D9-only (DirectGraphics/ETextureManager::GetTexture(TARGET_TRANSITION)/BeginScene-EndScene
// render-to-texture) - no equivalent capability exists in the new OpenGL FrameRenderer yet
// (rendering a subset of layers into an offscreen texture instead of the swapchain), matching
// the Func_RenderToTextureA/B stub precedent (StgControlScript.cpp, M1.4). Stubbed rather than
// guessed at; scene-transition effects that relied on this snapshot won't render one for now.
void StgStageController::RenderToTransitionTexture() {
  DNH_LOG_WARNING("RenderToTransitionTexture: not yet implemented for the layer-based renderer");
}

/*
Rc<DxScriptObjectBase> StgStageController::GetMainRenderObject(int idObject) {
        return objectManagerMain_->GetObject(idObject);
}
Rc<StgPlayerObject> StgStageController::GetPlayerObject() {
        int idPlayer = objectManagerMain_->GetPlayerObjectID();
        if (idPlayer == DxScript::ID_INVALID) return nullptr;
        return std::dynamic_pointer_cast<StgPlayerObject>(GetMainRenderObject(idPlayer));
}
*/

//*******************************************************************
// StgStageInformation
//*******************************************************************
StgStageInformation::StgStageInformation() {
  bEndStg_ = false;
  bPause_ = false;
  bReplay_ = false;
  frame_ = 0;
  stageIndex_ = 0;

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
  result_ = RESULT_UNKNOWN;

  timeStart_ = 0;
}

StgStageInformation::~StgStageInformation() {}

void StgStageInformation::SetStgFrameRect(const irect &rect, bool bUpdateFocusResetValue) {
  float mul = 1.0f; // no more global coordinate multiplier (was Graphics::g_dxCoordsMul_)
  rcStgFrame_ = irect::fromLTRB(static_cast<int>(rect.left() * mul), static_cast<int>(rect.top() * mul),
                                static_cast<int>(rect.right() * mul), static_cast<int>(rect.bottom() * mul));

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

//*******************************************************************
// PseudoSlowInformation
//*******************************************************************
uint32_t PseudoSlowInformation::GetFps() {
  const uint32_t STANDARD_FPS = DnhConfiguration::instance().standardFps;

  uint32_t fps = STANDARD_FPS;
  int target = TARGET_ALL;

  auto itrPlayer = mapDataPlayer_.find(target);
  if (itrPlayer != mapDataPlayer_.end()) fps = std::min(fps, itrPlayer->second.fps);

  auto itrEnemy = mapDataEnemy_.find(target);
  if (itrEnemy != mapDataEnemy_.end()) fps = std::min(fps, itrEnemy->second.fps);

  return fps;
}

bool PseudoSlowInformation::IsValidFrame(int target) {
  auto itr = mapValid_.find(target);
  bool res = itr == mapValid_.end() || itr->second;
  return res;
}

void PseudoSlowInformation::Next() {
  const uint32_t STANDARD_FPS = DnhConfiguration::instance().standardFps;

  uint32_t fps = STANDARD_FPS;
  int target = TARGET_ALL;

  auto itrPlayer = mapDataPlayer_.find(target);
  if (itrPlayer != mapDataPlayer_.end()) fps = std::min(fps, itrPlayer->second.fps);

  auto itrEnemy = mapDataEnemy_.find(target);
  if (itrEnemy != mapDataEnemy_.end()) fps = std::min(fps, itrEnemy->second.fps);

  bool bValid = false;
  if (fps == STANDARD_FPS) {
    bValid = true;
  } else {
    current_ += fps;
    if (current_ >= STANDARD_FPS) {
      current_ %= STANDARD_FPS;
      bValid = true;
    }
  }

  mapValid_[target] = bValid;
}

void PseudoSlowInformation::AddSlow(uint32_t fps, int owner, int target) {
  const uint32_t STANDARD_FPS = DnhConfiguration::instance().standardFps;

  fps = std::clamp<uint32_t>(fps, 1, STANDARD_FPS);
  SlowData data = {fps};

  switch (owner) {
  case OWNER_PLAYER:
    mapDataPlayer_[target] = data;
    break;
  case OWNER_ENEMY:
    mapDataEnemy_[target] = data;
    break;
  }
}

void PseudoSlowInformation::RemoveSlow(int owner, int target) {
  switch (owner) {
  case OWNER_PLAYER:
    mapDataPlayer_.erase(target);
    break;
  case OWNER_ENEMY:
    mapDataEnemy_.erase(target);
    break;
  }
}
