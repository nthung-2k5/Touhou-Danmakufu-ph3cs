
#include "StgPackageController.hpp"
#include "StgPackageScript.hpp"
#include "StgSystem.hpp"

#include "../File/FileManager.hpp"

namespace {
// FileManager::GetBase()->GetFileReader(path)->ReadToString() was the old blocking file-read API -
// the new danmakufu::FileManager::getFileStream() returns a Stream instead (same fix already
// applied to DnhCommon.cpp/StgShot.cpp/StgItem.cpp/DnhReplay.cpp this session).
String ReadWholeStreamAsString(Stream &stream) {
  Vec<byte> buffer(stream.length());
  stream.read(buffer);
  return String(reinterpret_cast<const char *>(buffer.data()), buffer.size());
}
} // namespace

//*******************************************************************
// StgPackageScriptManager
//*******************************************************************
StgPackageScriptManager::StgPackageScriptManager(StgSystemController *controller) {
  systemController_ = controller;
  objectManager_ = Rc<DxScriptObjectManager>(new DxScriptObjectManager);
}

StgPackageScriptManager::~StgPackageScriptManager() {}

void StgPackageScriptManager::Work() {
  if (!IsError()) {
    objectManager_->CleanupObject();
    StgControlScriptManager::Work();
    objectManager_->WorkObject();
  } else {
    systemController_->GetSystemInformation()->SetError(error_);
  }
}

void StgPackageScriptManager::Render() { objectManager_->RenderObject(); }

Rc<ManagedScript> StgPackageScriptManager::Create(Rc<ScriptManager> manager, int type) {
  Rc<ManagedScript> res;
  switch (type) {
  case StgPackageScript::TYPE_PACKAGE_MAIN:
    res = std::make_shared<StgPackageScript>(systemController_->GetPackageController());
    break;
  }

  if (res) {
    res->SetObjectManager(objectManager_);
    res->SetScriptManager(manager);
  }

  return res;
}

//*******************************************************************
// StgPackageScript
//*******************************************************************
static const Vec<function> stgPackageFunction = {
    // パッケージ共通関数：パッケージ操作
    {"ClosePackage", StgPackageScript::Func_ClosePackage, 0},

    // パッケージ共通関数：ステージ操作
    {"InitializeStageScene", StgPackageScript::Func_InitializeStageScene, 0},
    {"FinalizeStageScene", StgPackageScript::Func_FinalizeStageScene, 0},
    {"StartStageScene", StgPackageScript::Func_StartStageScene, 0},
    {"SetStageIndex", StgPackageScript::Func_SetStageIndex, 1},
    {"SetStageMainScript", StgPackageScript::Func_SetStageMainScript, 1},
    {"SetStagePlayerScript", StgPackageScript::Func_SetStagePlayerScript, 1},
    {"SetStageReplayFile", StgPackageScript::Func_SetStageReplayFile, 1},
    {"GetStageSceneState", StgPackageScript::Func_GetStageSceneState, 0},
    {"GetStageSceneResult", StgPackageScript::Func_GetStageSceneResult, 0},
    {"PauseStageScene", StgPackageScript::Func_PauseStageScene, 1},
    {"TerminateStageScene", StgPackageScript::Func_TerminateStageScene, 0},
};
static const Vec<constant> stgPackageConstant = {
    // GetStageSceneState state
    constant("STAGE_STATE_FINISHED", StgPackageScript::STAGE_STATE_FINISHED),

    // TerminateStageScene results
    constant("STAGE_RESULT_BREAK_OFF", StgStageInformation::RESULT_BREAK_OFF),
    constant("STAGE_RESULT_PLAYER_DOWN", StgStageInformation::RESULT_PLAYER_DOWN),
    constant("STAGE_RESULT_CLEARED", StgStageInformation::RESULT_CLEARED),
};

StgPackageScript::StgPackageScript(StgPackageController *packageController)
    : StgControlScript(packageController->GetSystemController()) {
  _AddFunction(&stgPackageFunction);
  _AddConstant(&stgPackageConstant);
  {
    definedMacro_["SCRIPT_PACKAGE"] = "";
  }

  typeScript_ = TYPE_PACKAGE_MAIN;
  packageController_ = packageController;
}

void StgPackageScript::_CheckNextStageExists() {
  Rc<StgPackageInformation> infoPackage = packageController_->GetPackageInformation();
  Rc<StgStageStartData> nextStageData = infoPackage->GetNextStageData();
  if (nextStageData == nullptr) RaiseError("Stage data not initialized.");
}

// パッケージ共通関数：パッケージ操作
gstd::value StgPackageScript::Func_ClosePackage(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  StgPackageScript *script = (StgPackageScript *)machine->data;
  StgPackageController *packageController = script->packageController_;

  Rc<StgPackageInformation> infoPackage = packageController->GetPackageInformation();
  infoPackage->SetEnd();

  return value();
}

// パッケージ共通関数：ステージ操作
gstd::value StgPackageScript::Func_InitializeStageScene(gstd::script_machine *machine, int argc,
                                                        const gstd::value *argv) {
  StgPackageScript *script = (StgPackageScript *)machine->data;
  StgPackageController *packageController = script->packageController_;

  StgSystemController *systemController = packageController->GetSystemController();
  auto infoSystem = systemController->GetSystemInformation();
  infoSystem->SetActiveReplayInformation(nullptr);

  Rc<StgPackageInformation> infoPackage = packageController->GetPackageInformation();
  infoPackage->InitializeStageData();

  return value();
}

gstd::value StgPackageScript::Func_FinalizeStageScene(gstd::script_machine *machine, int argc,
                                                      const gstd::value *argv) {
  StgPackageScript *script = (StgPackageScript *)machine->data;
  StgPackageController *packageController = script->packageController_;
  StgSystemController *systemController = packageController->GetSystemController();
  auto infoSystem = systemController->GetSystemInformation();

  Rc<StgPackageInformation> infoPackage = packageController->GetPackageInformation();
  if (infoPackage->GetNextStageData() != nullptr && infoPackage->GetNextStageData()->prevStageInfo_ == nullptr)
    script->RaiseError("Stage not yet finished.");

  auto &listStage = infoPackage->GetStageDataList();
  if (!listStage.empty()) {
    auto &stageData = listStage.back();
    auto &infoStage = stageData->infoStage_;

    bool bReplay = infoStage->IsReplay();
    if (bReplay) return value();
  }

  Rc<ReplayInformation> infoReplay = systemController->CreateReplayInformation();
  infoSystem->SetActiveReplayInformation(infoReplay);

  return value();
}

gstd::value StgPackageScript::Func_StartStageScene(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  StgPackageScript *script = (StgPackageScript *)machine->data;
  StgPackageController *packageController = script->packageController_;
  script->_CheckNextStageExists();

  StgSystemController *systemController = packageController->GetSystemController();
  auto infoSystem = systemController->GetSystemInformation();

  Rc<StgPackageInformation> infoPackage = packageController->GetPackageInformation();
  Rc<StgStageStartData> nextStageData = infoPackage->GetNextStageData();
  Rc<StgStageInformation> infoStage = nextStageData->infoStage_;

  int stageIndex = infoStage->GetStageIndex();
  Rc<ReplayInformation> infoReplay = infoPackage->GetReplayInformation();
  String replayPlayerID;
  String replayPlayerScriptFileName;
  if (infoReplay) {
    Rc<ReplayInformation::StageData> replayStageData = infoReplay->GetStageData(stageIndex);
    if (replayStageData == nullptr) script->RaiseError("Invalid stage replay index.");
    nextStageData->replayStageData_ = replayStageData;

    // 自機スクリプト
    replayPlayerID = replayStageData->GetPlayerScriptID();
    replayPlayerScriptFileName = replayStageData->GetPlayerScriptFileName();
  } else {
    Rc<ScriptInformation> infoPlayer = infoStage->GetPlayerScriptInformation();
    if (infoPlayer) {
      replayPlayerID = infoPlayer->id_;
      replayPlayerScriptFileName = PathProperty::GetFileName(infoPlayer->pathScript_);
    }
  }

  // 自機を検索
  infoStage->SetPlayerScriptInformation(nullptr);
  Rc<ScriptInformation> infoMain = infoSystem->GetMainScriptInformation();

  Vec<Rc<ScriptInformation>> listPlayer;
  if (infoMain->listPlayer_.size() == 0) {
    const String &dir = EPathProperty::GetPlayerScriptRootDirectory();
    listPlayer = ScriptInformation::FindPlayerScriptInformationList(dir);
  } else {
    listPlayer = infoMain->CreatePlayerScriptInformationList();
  }

  for (auto &player : listPlayer) {
    if (player->id_ != replayPlayerID) continue;

    auto playerScriptFileName = PathProperty::GetFileName(player->pathScript_);
    if (playerScriptFileName != replayPlayerScriptFileName) continue;

    infoStage->SetPlayerScriptInformation(player);
    break;
  }

  if (infoStage->GetPlayerScriptInformation() == nullptr) script->RaiseError("Player not found.");

  // packageController->RenderToTransitionTexture();

  systemController->StartStgScene(nextStageData);

  return value();
}

gstd::value StgPackageScript::Func_SetStageIndex(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  StgPackageScript *script = (StgPackageScript *)machine->data;
  StgPackageController *packageController = script->packageController_;
  script->_CheckNextStageExists();

  Rc<StgPackageInformation> infoPackage = packageController->GetPackageInformation();
  Rc<StgStageStartData> nextStageData = infoPackage->GetNextStageData();
  Rc<StgStageInformation> infoStage = nextStageData->infoStage_;

  int stageIndex = argv[0].as_int();
  Vec<Rc<StgStageStartData>> listStage = infoPackage->GetStageDataList();
  for (size_t iStage = 0; iStage < listStage.size(); iStage++) {
    Rc<StgStageStartData> stageData = listStage[iStage];
    if (stageIndex == stageData->infoStage_->GetStageIndex()) script->RaiseError("Stage index already used.");
  }

  infoStage->SetStageIndex(stageIndex);

  return value();
}

gstd::value StgPackageScript::Func_SetStageMainScript(gstd::script_machine *machine, int argc,
                                                      const gstd::value *argv) {
  StgPackageScript *script = (StgPackageScript *)machine->data;
  StgPackageController *packageController = script->packageController_;
  script->_CheckNextStageExists();

  Rc<StgPackageInformation> infoPackage = packageController->GetPackageInformation();
  Rc<StgStageStartData> nextStageData = infoPackage->GetNextStageData();
  Rc<StgStageInformation> infoStage = nextStageData->infoStage_;

  String path = argv[0].as_string();
  Rc<Stream> stream = danmakufu::FileManager::instance().getFileStream(path);
  if (!stream) {
    String error = ErrorUtility::GetFileNotFoundErrorMessage(path, true);
    script->RaiseError("SetStageMainScript: " + error);
  }

  String source = ReadWholeStreamAsString(*stream);

  Rc<ScriptInformation> infoScript = ScriptInformation::CreateScriptInformation(path, "", source, false);
  if (infoScript == nullptr)
    script->RaiseError("SetStageMainScript: " + ErrorUtility::GetFileNotFoundErrorMessage(path, true));

  infoStage->SetMainScriptInformation(infoScript);

  return value();
}

gstd::value StgPackageScript::Func_SetStagePlayerScript(gstd::script_machine *machine, int argc,
                                                        const gstd::value *argv) {
  StgPackageScript *script = (StgPackageScript *)machine->data;
  StgPackageController *packageController = script->packageController_;
  script->_CheckNextStageExists();

  Rc<StgPackageInformation> infoPackage = packageController->GetPackageInformation();
  Rc<StgStageStartData> nextStageData = infoPackage->GetNextStageData();
  Rc<StgStageInformation> infoStage = nextStageData->infoStage_;

  String path = argv[0].as_string();
  Rc<Stream> stream = danmakufu::FileManager::instance().getFileStream(path);
  if (!stream) {
    String error = ErrorUtility::GetFileNotFoundErrorMessage(path, true);
    script->RaiseError("SetStagePlayerScript: " + error);
  }

  String source = ReadWholeStreamAsString(*stream);

  Rc<ScriptInformation> infoScript = ScriptInformation::CreateScriptInformation(path, "", source);
  infoStage->SetPlayerScriptInformation(infoScript);

  return script->CreateBooleanValue(true);
}

gstd::value StgPackageScript::Func_SetStageReplayFile(gstd::script_machine *machine, int argc,
                                                      const gstd::value *argv) {
  StgPackageScript *script = (StgPackageScript *)machine->data;
  StgPackageController *packageController = script->packageController_;
  script->_CheckNextStageExists();

  Rc<StgPackageInformation> infoPackage = packageController->GetPackageInformation();

  String pathReplay = argv[0].as_string();
  Rc<ReplayInformation> infoReplay = ReplayInformation::CreateFromFile(pathReplay);
  if (infoReplay == nullptr) {
    String path = ErrorUtility::GetFileNotFoundErrorMessage(pathReplay, true);
    script->RaiseError("SetStageReplayFile: " + path);
  }
  infoPackage->SetReplayInformation(infoReplay);
  return value();
}

gstd::value StgPackageScript::Func_GetStageSceneState(gstd::script_machine *machine, int argc,
                                                      const gstd::value *argv) {
  StgPackageScript *script = (StgPackageScript *)machine->data;

  StgPackageController *packageController = script->packageController_;
  StgSystemController *systemController = packageController->GetSystemController();
  auto infoSystem = systemController->GetSystemInformation();

  int res = -1;
  int scene = infoSystem->GetScene();
  if (scene == StgSystemInformation::SCENE_PACKAGE_CONTROL) res = STAGE_STATE_FINISHED;

  return script->CreateIntValue(res);
}

gstd::value StgPackageScript::Func_GetStageSceneResult(gstd::script_machine *machine, int argc,
                                                       const gstd::value *argv) {
  StgPackageScript *script = (StgPackageScript *)machine->data;
  StgPackageController *packageController = script->packageController_;
  script->_CheckNextStageExists();

  int res = StgStageInformation::RESULT_UNKNOWN;
  Rc<StgPackageInformation> infoPackage = packageController->GetPackageInformation();
  Vec<Rc<StgStageStartData>> listStage = infoPackage->GetStageDataList();
  if (listStage.size() > 0) {
    Rc<StgStageStartData> stageData = listStage[listStage.size() - 1];
    Rc<StgStageInformation> infoStage = stageData->infoStage_;
    res = infoStage->GetResult();
  }

  return script->CreateIntValue(res);
}

gstd::value StgPackageScript::Func_PauseStageScene(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  StgPackageScript *script = (StgPackageScript *)machine->data;

  StgPackageController *packageController = script->packageController_;
  StgSystemController *systemController = packageController->GetSystemController();
  StgStageController *stageController = systemController->GetStageController();

  if (stageController) {
    bool bPause = argv[0].as_boolean();

    auto stageScriptManager = stageController->GetScriptManager();
    Rc<StgStageInformation> infoStage = stageController->GetStageInformation();
    if (bPause && !infoStage->IsPause())
      stageScriptManager->RequestEventAll(StgStageScript::EV_PAUSE_ENTER);
    else if (!bPause && infoStage->IsPause())
      stageScriptManager->RequestEventAll(StgStageScript::EV_PAUSE_LEAVE);

    infoStage->SetPause(bPause);
  }
  return value();
}

gstd::value StgPackageScript::Func_TerminateStageScene(gstd::script_machine *machine, int argc,
                                                       const gstd::value *argv) {
  StgPackageScript *script = (StgPackageScript *)machine->data;

  StgPackageController *packageController = script->packageController_;
  StgSystemController *systemController = packageController->GetSystemController();
  StgStageController *stageController = systemController->GetStageController();

  if (stageController) {
    Rc<StgStageInformation> infoStage = stageController->GetStageInformation();
    infoStage->SetResult(StgStageInformation::RESULT_BREAK_OFF);
    infoStage->SetEnd();
  }
  return value();
}