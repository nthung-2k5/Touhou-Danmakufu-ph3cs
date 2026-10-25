
#include "StgControlScript.hpp"
#include "StgSystem.hpp"

#include "Core/Log.hpp"

#include "../File/FileManager.hpp"
#include "Configuration/DnhConfiguration.hpp"
#include "Input/Input.hpp"
#include "Utility/FpsController.hpp"

// The top-level GcLibImpl.hpp (EDirectGraphics/EApplication) used to be included here for
// EDirectGraphics::GetInstance()/EApplication::GetInstance() (window title/focus queries) - both
// deleted below, ported to DnhConfiguration/stubbed respectively. That header's EDirectGraphics
// inherits DirectGraphicsPrimaryWindow/system::SDLWindow, neither of which exist post-SDL3-
// migration (same M2.3 finding that's kept it out of every other file this session), and
// EApplication is declared nowhere in the repo at all - so dropping this include also keeps this
// file out of that unrelated, still-broken chain entirely, matching Common/DnhGcLibImpl.cpp's
// precedent.

//*******************************************************************
// StgControlScriptManager
//*******************************************************************
StgControlScriptManager::StgControlScriptManager() {}

StgControlScriptManager::~StgControlScriptManager() {}

//*******************************************************************
// StgControlScriptInformation
//*******************************************************************
StgControlScriptInformation::StgControlScriptInformation() { replayManager_.reset(new ReplayInformationManager()); }

StgControlScriptInformation::~StgControlScriptInformation() {}

void StgControlScriptInformation::LoadFreePlayerList() {
  const String &dir = EPathProperty::GetPlayerScriptRootDirectory();
  listFreePlayer_ = ScriptInformation::FindPlayerScriptInformationList(dir);

  std::sort(
    listFreePlayer_.begin(), listFreePlayer_.end(), [](const Rc<ScriptInformation> &r, const Rc<ScriptInformation> &l) {
      return ScriptInformation::Sort::Compare(r, l);
    }
  );
}

void StgControlScriptInformation::LoadReplayInformation(String pathMainScript) {
  replayManager_->updateInfoList(pathMainScript);
}

//*******************************************************************
// StgControlScript
//*******************************************************************
static const Vec<function> stgControlFunction = {
  // Common data
  {"SetCommonData", StgControlScript::Func_SetCommonData, 2},
  {"GetCommonData", StgControlScript::Func_GetCommonData, 2},
  {"GetCommonData", StgControlScript::Func_GetCommonData, 1}, // Overloaded
  {"ClearCommonData", StgControlScript::Func_ClearCommonData, 0},
  {"DeleteCommonData", StgControlScript::Func_DeleteCommonData, 1},

  {"SetAreaCommonData", StgControlScript::Func_SetAreaCommonData, 3},
  {"GetAreaCommonData", StgControlScript::Func_GetAreaCommonData, 3},
  {"GetAreaCommonData", StgControlScript::Func_GetAreaCommonData, 2}, // Overloaded
  {"ClearAreaCommonData", StgControlScript::Func_ClearAreaCommonData, 1},
  {"DeleteAreaCommonData", StgControlScript::Func_DeleteAreaCommonData, 2},

  {"DeleteWholeAreaCommonData", StgControlScript::Func_DeleteWholeAreaCommonData, 1},
  {"CreateCommonDataArea", StgControlScript::Func_CreateCommonDataArea, 1},
  {"CopyCommonDataArea", StgControlScript::Func_CopyCommonDataArea, 2},
  {"IsCommonDataAreaExists", StgControlScript::Func_IsCommonDataAreaExists, 1},
  {"GetCommonDataAreaKeyList", StgControlScript::Func_GetCommonDataAreaKeyList, 0},
  {"GetCommonDataValueKeyList", StgControlScript::Func_GetCommonDataValueKeyList, 1},

  {"LoadCommonDataValuePointer", StgControlScript::Func_LoadCommonDataValuePointer, 1},
  {"LoadCommonDataValuePointer", StgControlScript::Func_LoadCommonDataValuePointer, 2}, // Overloaded
  {"LoadAreaCommonDataValuePointer", StgControlScript::Func_LoadAreaCommonDataValuePointer, 2},
  {"LoadAreaCommonDataValuePointer", StgControlScript::Func_LoadAreaCommonDataValuePointer, 3}, // Overloaded
  {"IsValidCommonDataValuePointer", StgControlScript::Func_IsValidCommonDataValuePointer, 1},
  {"SetCommonDataPtr", StgControlScript::Func_SetCommonDataPtr, 2},
  {"GetCommonDataPtr", StgControlScript::Func_GetCommonDataPtr, 1},
  {"GetCommonDataPtr", StgControlScript::Func_GetCommonDataPtr, 2}, // Overloaded

  // Common data save/load
  {"SaveCommonDataAreaA1", StgControlScript::Func_SaveCommonDataAreaA1, 1},
  {"LoadCommonDataAreaA1", StgControlScript::Func_LoadCommonDataAreaA1, 1},
  {"SaveCommonDataAreaA2", StgControlScript::Func_SaveCommonDataAreaA2, 2},
  {"LoadCommonDataAreaA2", StgControlScript::Func_LoadCommonDataAreaA2, 2},

  // STG制御共通関数：キー系
  {"AddVirtualKey", StgControlScript::Func_AddVirtualKey, 3},
  {"AddReplayTargetVirtualKey", StgControlScript::Func_AddReplayTargetVirtualKey, 1},
  {"SetSkipModeKey", StgControlScript::Func_SetSkipModeKey, 1},

  // STG制御共通関数：システム関連
  {"GetScore", StgControlScript::Func_StgStageInformation_int64_void<&StgStageInformation::GetScore>, 0},
  {"SetScore", StgControlScript::Func_StgStageInformation_void_int64<&StgStageInformation::SetScore>, 1},
  {"AddScore", StgControlScript::Func_StgStageInformation_void_int64<&StgStageInformation::AddScore>, 1},
  {"GetGraze", StgControlScript::Func_StgStageInformation_int64_void<&StgStageInformation::GetGraze>, 0},
  {"SetGraze", StgControlScript::Func_StgStageInformation_void_int64<&StgStageInformation::SetGraze>, 1},
  {"AddGraze", StgControlScript::Func_StgStageInformation_void_int64<&StgStageInformation::AddGraze>, 1},
  {"GetPoint", StgControlScript::Func_StgStageInformation_int64_void<&StgStageInformation::GetPoint>, 0},
  {"SetPoint", StgControlScript::Func_StgStageInformation_void_int64<&StgStageInformation::SetPoint>, 1},
  {"AddPoint", StgControlScript::Func_StgStageInformation_void_int64<&StgStageInformation::AddPoint>, 1},

  {"IsReplay", StgControlScript::Func_IsReplay, 0},

  {"AddArchiveFile", StgControlScript::Func_AddArchiveFile, 1},
  {"AddArchiveFile", StgControlScript::Func_AddArchiveFile, 2}, // Overloaded
  {"GetArchiveFilePathList", StgControlScript::Func_GetArchiveFilePathList, 2},

  {"GetCurrentFps", StgControlScript::Func_GetCurrentRenderFps, 0},
  {"GetCurrentUpdateFps", StgControlScript::Func_GetCurrentUpdateFps, 0},
  {"GetCurrentRenderFps", StgControlScript::Func_GetCurrentRenderFps, 0},
  {"GetLastFrameUpdateSpeed", StgControlScript::Func_GetLastFrameUpdateSpeed, 0},
  {"GetLastFrameRenderSpeed", StgControlScript::Func_GetLastFrameRenderSpeed, 0},
  {"GetStageTime", StgControlScript::Func_GetStageTime, 0},
  {"GetStageTimeF", StgControlScript::Func_GetStageTimeF, 0},
  {"GetPackageTime", StgControlScript::Func_GetPackageTime, 0},

  {"GetStgFrameLeft", StgControlScript::Func_GetStgFrameLeft, 0},
  {"GetStgFrameTop", StgControlScript::Func_GetStgFrameTop, 0},
  {"GetStgFrameWidth", StgControlScript::Func_GetStgFrameWidth, 0},
  {"GetStgFrameHeight", StgControlScript::Func_GetStgFrameHeight, 0},

  {"GetMainPackageScriptPath", StgControlScript::Func_GetMainPackageScriptPath, 0},
  {"GetScriptPathList", StgControlScript::Func_GetScriptPathList, 2},
  {"GetScriptInfoA1", StgControlScript::Func_GetScriptInfoA1, 2},

  // Engine utility
  {"IsEngineFastMode", StgControlScript::Func_IsEngineFastMode, 0},
  {"GetConfigWindowSizeIndex", StgControlScript::Func_GetConfigWindowSizeIndex, 0},
  {"GetConfigWindowSizeList", StgControlScript::Func_GetConfigWindowSizeList, 0},
  {"GetConfigVirtualKeyMapping", StgControlScript::Func_GetConfigVirtualKeyMapping, 1},
  {"GetConfigWindowTitle", StgControlScript::Func_GetConfigWindowTitle, 0},
  {"SetWindowTitle", StgControlScript::Func_SetWindowTitle, 1},
  {"SetEnableUnfocusedProcessing", StgControlScript::Func_SetEnableUnfocusedProcessing, 1},
  {"IsWindowFocused", StgControlScript::Func_IsWindowFocused, 0},

  // STG共通関数：描画関連
  {"ClearInvalidRenderPriority", StgControlScript::Func_ClearInvalidRenderPriority, 0},
  {"SetInvalidRenderPriorityA1", StgControlScript::Func_SetInvalidRenderPriorityA1, 2},
  {"GetReservedRenderTargetName", StgControlScript::Func_GetReservedRenderTargetName, 1},
  {"RenderToTextureA1", StgControlScript::Func_RenderToTextureA<false>, 4},
  {"RenderToTextureA2", StgControlScript::Func_RenderToTextureA<true>, 4},
  {"RenderToTextureB1", StgControlScript::Func_RenderToTextureB<false>, 3},
  {"RenderToTextureB2", StgControlScript::Func_RenderToTextureB<true>, 3},
  {"SaveSnapShotA1", StgControlScript::Func_SaveSnapShotA1, 1},
  {"SaveSnapShotA2", StgControlScript::Func_SaveSnapShotA2, 5},
  {"SaveSnapShotA3", StgControlScript::Func_SaveSnapShotA3, 6},

  // STG制御共通関数：自機関連
  {"GetPlayerID", StgControlScript::Func_GetPlayerID, 0},
  {"GetPlayerReplayName", StgControlScript::Func_GetPlayerReplayName, 0},

  // STG制御共通関数：ユーザスクリプト
  {"SetPauseScriptPath", StgControlScript::Func_SetPauseScriptPath, 1},
  {"SetEndSceneScriptPath", StgControlScript::Func_SetEndSceneScriptPath, 1},
  {"SetReplaySaveSceneScriptPath", StgControlScript::Func_SetReplaySaveSceneScriptPath, 1},

  // STG制御共通関数：自機スクリプト
  {"GetLoadFreePlayerScriptList", StgControlScript::Func_GetLoadFreePlayerScriptList, 0},
  {"GetFreePlayerScriptCount", StgControlScript::Func_GetFreePlayerScriptCount, 0},
  {"GetFreePlayerScriptInfo", StgControlScript::Func_GetFreePlayerScriptInfo, 2},

  // STG制御共通関数：リプレイ関連
  {"LoadReplayList", StgControlScript::Func_LoadReplayList, 0},
  {"GetValidReplayIndices", StgControlScript::Func_GetValidReplayIndices, 0},
  {"IsValidReplayIndex", StgControlScript::Func_IsValidReplayIndex, 1},
  {"GetReplayInfo", StgControlScript::Func_GetReplayInfo, 2},
  {"SetReplayInfo", StgControlScript::Func_SetReplayInfo, 2},
  {"GetReplayUserData", StgControlScript::Func_GetReplayUserData, 2},
  {"SetReplayUserData", StgControlScript::Func_SetReplayUserData, 2},
  {"IsReplayUserDataExists", StgControlScript::Func_IsReplayUserDataExists, 2},
  {"SaveReplay", StgControlScript::Func_SaveReplay, 2},
};
static const Vec<constant> stgControlConstant = {
  // Events
  constant("EV_USER_COUNT", StgControlScript::EV_USER_COUNT),
  constant("EV_USER", StgControlScript::EV_USER),
  constant("EV_USER_SYSTEM", StgControlScript::EV_USER_SYSTEM),
  constant("EV_USER_STAGE", StgControlScript::EV_USER_STAGE),
  constant("EV_USER_PLAYER", StgControlScript::EV_USER_PLAYER),
  constant("EV_USER_PACKAGE", StgControlScript::EV_USER_PACKAGE),

  constant("EV_APP_LOSE_FOCUS", StgControlScript::EV_APP_LOSE_FOCUS),
  constant("EV_APP_RESTORE_FOCUS", StgControlScript::EV_APP_RESTORE_FOCUS),

  // GetScriptInfoA1 script types
  constant("TYPE_SCRIPT_AL", StgControlScript::TYPE_SCRIPT_ALL),
  constant("TYPE_SCRIPT_PLAYER", StgControlScript::TYPE_SCRIPT_PLAYER),
  constant("TYPE_SCRIPT_SINGLE", StgControlScript::TYPE_SCRIPT_SINGLE),
  constant("TYPE_SCRIPT_PLURA", StgControlScript::TYPE_SCRIPT_PLURAL),
  constant("TYPE_SCRIPT_STAGE", StgControlScript::TYPE_SCRIPT_STAGE),
  constant("TYPE_SCRIPT_PACKAGE", StgControlScript::TYPE_SCRIPT_PACKAGE),

  // Script infos
  constant("INFO_SCRIPT_TYPE", StgControlScript::INFO_SCRIPT_TYPE),
  constant("INFO_SCRIPT_PATH", StgControlScript::INFO_SCRIPT_PATH),
  constant("INFO_SCRIPT_ID", StgControlScript::INFO_SCRIPT_ID),
  constant("INFO_SCRIPT_TITLE", StgControlScript::INFO_SCRIPT_TITLE),
  constant("INFO_SCRIPT_TEXT", StgControlScript::INFO_SCRIPT_TEXT),
  constant("INFO_SCRIPT_IMAGE", StgControlScript::INFO_SCRIPT_IMAGE),
  constant("INFO_SCRIPT_REPLAY_NAME", StgControlScript::INFO_SCRIPT_REPLAY_NAME),

  // Replay data infos
  constant("REPLAY_FILE_PATH", StgControlScript::REPLAY_FILE_PATH),
  constant("REPLAY_DATE_TIME", StgControlScript::REPLAY_DATE_TIME),
  constant("REPLAY_USER_NAME", StgControlScript::REPLAY_USER_NAME),
  constant("REPLAY_TOTAL_SCORE", StgControlScript::REPLAY_TOTAL_SCORE),
  constant("REPLAY_FPS_AVERAGE", StgControlScript::REPLAY_FPS_AVERAGE),
  constant("REPLAY_PLAYER_NAME", StgControlScript::REPLAY_PLAYER_NAME),
  constant("REPLAY_STAGE_INDEX_LIST", StgControlScript::REPLAY_STAGE_INDEX_LIST),
  constant("REPLAY_STAGE_START_SCORE_LIST", StgControlScript::REPLAY_STAGE_START_SCORE_LIST),
  constant("REPLAY_STAGE_LAST_SCORE_LIST", StgControlScript::REPLAY_STAGE_LAST_SCORE_LIST),
  constant("REPLAY_COMMENT", StgControlScript::REPLAY_COMMENT),

  // Replay index
  constant("REPLAY_INDEX_ACTIVE", ReplayInformation::INDEX_ACTIVE),
  constant("REPLAY_INDEX_DIGIT_MIN", ReplayInformation::INDEX_DIGIT_MIN),
  constant("REPLAY_INDEX_DIGIT_MAX", ReplayInformation::INDEX_DIGIT_MAX),
  constant("REPLAY_INDEX_USER", ReplayInformation::INDEX_USER),

  // Common script results
  constant("RESULT_CANCE", StgControlScript::RESULT_CANCEL),
  constant("RESULT_END", StgControlScript::RESULT_END),
  constant("RESULT_RETRY", StgControlScript::RESULT_RETRY),
  constant("RESULT_SAVE_REPLAY", StgControlScript::RESULT_SAVE_REPLAY),
};

StgControlScript::StgControlScript(StgSystemController *systemController) {
  systemController_ = systemController;

  _AddFunction(&stgControlFunction);
  _AddConstant(&stgControlConstant);

  SetScriptEngineCache(systemController->GetScriptEngineCache());
}

// Common data

value StgControlScript::Func_SetCommonData(script_machine *machine, int argc, const value *argv) {
  StgControlScript *script = reinterpret_cast<StgControlScript *>(machine->data);
  auto commonDataManager = script->systemController_->GetCommonDataManager();

  auto area = commonDataManager->GetDefaultArea();
  String key = argv[0].as_string();

  area->SetValue(key, argv[1]);

  return value();
}

value StgControlScript::Func_GetCommonData(script_machine *machine, int argc, const value *argv) {
  StgControlScript *script = reinterpret_cast<StgControlScript *>(machine->data);
  auto commonDataManager = script->systemController_->GetCommonDataManager();

  auto area = commonDataManager->GetDefaultArea();
  String key = argv[0].as_string();

  value res;

  if (auto pValue = area->GetValueRef(key)) res = *pValue;

  if (!res.has_data() && argc == 2) res = argv[1];

  return res;
}

value StgControlScript::Func_ClearCommonData(script_machine *machine, int argc, const value *argv) {
  StgControlScript *script = reinterpret_cast<StgControlScript *>(machine->data);
  auto commonDataManager = script->systemController_->GetCommonDataManager();

  auto area = commonDataManager->GetDefaultArea();
  area->Clear();

  return value();
}

value StgControlScript::Func_DeleteCommonData(script_machine *machine, int argc, const value *argv) {
  StgControlScript *script = reinterpret_cast<StgControlScript *>(machine->data);
  auto commonDataManager = script->systemController_->GetCommonDataManager();

  auto area = commonDataManager->GetDefaultArea();
  String key = argv[0].as_string();

  area->DeleteValue(key);

  return value();
}

value StgControlScript::Func_SetAreaCommonData(script_machine *machine, int argc, const value *argv) {
  StgControlScript *script = reinterpret_cast<StgControlScript *>(machine->data);
  auto commonDataManager = script->systemController_->GetCommonDataManager();

  String area = argv[0].as_string();
  String key = argv[1].as_string();

  if (auto pArea = commonDataManager->GetArea(area)) {
    pArea->SetValue(key, argv[2]);
  }

  return value();
}

value StgControlScript::Func_GetAreaCommonData(script_machine *machine, int argc, const value *argv) {
  StgControlScript *script = reinterpret_cast<StgControlScript *>(machine->data);
  auto commonDataManager = script->systemController_->GetCommonDataManager();

  String area = argv[0].as_string();
  String key = argv[1].as_string();

  value res;

  if (auto pArea = commonDataManager->GetArea(area)) {
    if (auto pValue = pArea->GetValueRef(key)) res = *pValue;
  }

  if (!res.has_data() && argc == 3) res = argv[2];

  return res;
}

value StgControlScript::Func_ClearAreaCommonData(script_machine *machine, int argc, const value *argv) {
  StgControlScript *script = reinterpret_cast<StgControlScript *>(machine->data);
  auto commonDataManager = script->systemController_->GetCommonDataManager();

  String area = argv[0].as_string();

  if (auto pArea = commonDataManager->GetArea(area)) {
    pArea->Clear();
  }

  return value();
}

value StgControlScript::Func_DeleteAreaCommonData(script_machine *machine, int argc, const value *argv) {
  StgControlScript *script = reinterpret_cast<StgControlScript *>(machine->data);
  auto commonDataManager = script->systemController_->GetCommonDataManager();

  String area = argv[0].as_string();
  String key = argv[1].as_string();

  if (auto pArea = commonDataManager->GetArea(area)) {
    pArea->DeleteValue(key);
  }

  return value();
}

value StgControlScript::Func_CreateCommonDataArea(script_machine *machine, int argc, const value *argv) {
  StgControlScript *script = reinterpret_cast<StgControlScript *>(machine->data);
  auto commonDataManager = script->systemController_->GetCommonDataManager();

  String area = argv->as_string();
  commonDataManager->CreateArea(area);

  return value();
}

value StgControlScript::Func_DeleteWholeAreaCommonData(script_machine *machine, int argc, const value *argv) {
  StgControlScript *script = reinterpret_cast<StgControlScript *>(machine->data);
  auto commonDataManager = script->systemController_->GetCommonDataManager();

  String area = argv->as_string();
  commonDataManager->Erase(area);

  return value();
}

value StgControlScript::Func_CopyCommonDataArea(script_machine *machine, int argc, const value *argv) {
  StgControlScript *script = reinterpret_cast<StgControlScript *>(machine->data);
  auto commonDataManager = script->systemController_->GetCommonDataManager();

  String areaDest = argv[0].as_string();
  String areaSrc = argv[1].as_string();

  if (auto pSrc = commonDataManager->GetArea(areaSrc)) {
    if (auto pDst = commonDataManager->GetArea(areaDest)) {
      pDst->Copy(pSrc);
    }
  }

  return value();
}

value StgControlScript::Func_IsCommonDataAreaExists(script_machine *machine, int argc, const value *argv) {
  StgControlScript *script = reinterpret_cast<StgControlScript *>(machine->data);
  auto commonDataManager = script->systemController_->GetCommonDataManager();

  String area = argv->as_string();
  bool res = commonDataManager->GetArea(area) != nullptr;

  return script->CreateBooleanValue(res);
}

value StgControlScript::Func_GetCommonDataAreaKeyList(script_machine *machine, int argc, const value *argv) {
  StgControlScript *script = reinterpret_cast<StgControlScript *>(machine->data);
  auto commonDataManager = script->systemController_->GetCommonDataManager();

  Vec<String> listKey;
  for (auto &[key, _] : *commonDataManager) {
    listKey.push_back(key);
  }

  return script->CreateStringArrayValue(listKey);
}

value StgControlScript::Func_GetCommonDataValueKeyList(script_machine *machine, int argc, const value *argv) {
  StgControlScript *script = reinterpret_cast<StgControlScript *>(machine->data);
  auto commonDataManager = script->systemController_->GetCommonDataManager();

  String area = argv->as_string();

  Vec<String> listKey;

  if (auto pArea = commonDataManager->GetArea(area)) {
    for (auto &[key, _] : *pArea) {
      listKey.push_back(key);
    }
  }

  return script->CreateStringArrayValue(listKey);
}

value StgControlScript::Func_LoadCommonDataValuePointer(script_machine *machine, int argc, const value *argv) {
  StgControlScript *script = reinterpret_cast<StgControlScript *>(machine->data);
  auto commonDataManager = script->systemController_->GetCommonDataManager();

  auto area = commonDataManager->GetDefaultArea();
  String key = argv[0].as_string();

  uint64_t res = 0;
  {
    value *pData = nullptr;

    if (auto pValue = area->GetValueRef(key)) {
      pData = pValue;
    } else if (argc == 2) {
      area->SetValue(key, argv[1]);
      pData = area->GetValueRef(key);
    }

    res = (uint64_t)ScriptCommonData_Pointer(area, pData);
  }

  return script->CreateIntValue((int64_t &)res);
}

value StgControlScript::Func_LoadAreaCommonDataValuePointer(script_machine *machine, int argc, const value *argv) {
  StgControlScript *script = reinterpret_cast<StgControlScript *>(machine->data);
  auto commonDataManager = script->systemController_->GetCommonDataManager();

  String nameArea = argv[0].as_string();
  String key = argv[1].as_string();

  uint64_t res = 0;
  if (auto area = commonDataManager->GetArea(nameArea)) {
    value *pData = nullptr;

    if (auto pValue = area->GetValueRef(key)) {
      pData = pValue;
    } else if (argc == 3) {
      area->SetValue(key, argv[2]);
      pData = area->GetValueRef(key);
    }

    res = (uint64_t)ScriptCommonData_Pointer(area, pData);
  }

  return script->CreateIntValue((int64_t &)res);
}

value StgControlScript::Func_SetCommonDataPtr(script_machine *machine, int argc, const value *argv) {
  StgControlScript *script = reinterpret_cast<StgControlScript *>(machine->data);
  auto commonDataManager = script->systemController_->GetCommonDataManager();

  int64_t val = argv[0].as_int();

  if (auto cdPtr = ScriptCommonData_Pointer::From((uint64_t &)val)) {
    *cdPtr->data = argv[1];
  }

  return value();
}

value StgControlScript::Func_GetCommonDataPtr(script_machine *machine, int argc, const value *argv) {
  StgControlScript *script = reinterpret_cast<StgControlScript *>(machine->data);
  auto commonDataManager = script->systemController_->GetCommonDataManager();

  int64_t val = argv[0].as_int();

  value res;

  if (auto cdPtr = ScriptCommonData_Pointer::From((uint64_t &)val)) {
    res = *cdPtr->data;
  } else if (argc == 2) {
    res = argv[1];
  }

  return res;
}

value StgControlScript::Func_IsValidCommonDataValuePointer(script_machine *machine, int argc, const value *argv) {
  StgControlScript *script = reinterpret_cast<StgControlScript *>(machine->data);
  auto commonDataManager = script->systemController_->GetCommonDataManager();

  int64_t val = argv[0].as_int();
  auto cdPtr = ScriptCommonData_Pointer::From((uint64_t &)val);

  return script->CreateBooleanValue(cdPtr.has_value());
}

// Common data save/load
gstd::value
StgControlScript::Func_SaveCommonDataAreaA1(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  StgControlScript *script = (StgControlScript *)machine->data;
  auto infoSystem = script->systemController_->GetSystemInformation();

  auto commonDataManager = script->systemController_->GetCommonDataManager();

  String nameAreaW = argv[0].as_string();
  String nameArea = nameAreaW;

  bool res = false;

  if (auto area = commonDataManager->GetArea(nameArea)) {
    const String &pathMain = infoSystem->GetMainScriptInformation()->pathScript_;

    String pathSave = EPathProperty::GetCommonDataPath(pathMain, nameAreaW);
    String dirSave = PathProperty::GetFileDirectory(pathSave);

    File::CreateFileDirectory(dirSave);

    RecordBuffer record;
    area->WriteRecord(record);
    res = record.writeToFile(pathSave, DATA_VERSION_CAREA);
  }

  return script->CreateBooleanValue(res);
}

gstd::value
StgControlScript::Func_LoadCommonDataAreaA1(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  StgControlScript *script = (StgControlScript *)machine->data;
  auto infoSystem = script->systemController_->GetSystemInformation();

  auto commonDataManager = script->systemController_->GetCommonDataManager();

  String nameAreaW = argv[0].as_string();
  String nameArea = nameAreaW;

  bool res = false;

  const String &pathMain = infoSystem->GetMainScriptInformation()->pathScript_;
  String pathSave = EPathProperty::GetCommonDataPath(pathMain, nameAreaW);

  RecordBuffer record;
  res = record.readFromFile(pathSave, DATA_VERSION_CAREA);
  if (res) {
    auto commonData = std::make_unique<ScriptCommonDataArea>();
    commonData->ReadRecord(record);

    commonDataManager->SetArea(nameArea, MOVE(commonData));
  }

  return script->CreateBooleanValue(res);
}

gstd::value
StgControlScript::Func_SaveCommonDataAreaA2(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  StgControlScript *script = (StgControlScript *)machine->data;
  auto infoSystem = script->systemController_->GetSystemInformation();

  auto commonDataManager = script->systemController_->GetCommonDataManager();

  String nameArea = argv[0].as_string();
  String pathSave = argv[1].as_string();

  bool res = false;

  if (auto area = commonDataManager->GetArea(nameArea)) {
    String dirSave = PathProperty::GetFileDirectory(pathSave);
    File::CreateFileDirectory(dirSave);

    RecordBuffer record;
    area->WriteRecord(record);
    res = record.writeToFile(pathSave, DATA_VERSION_CAREA);
  }

  return script->CreateBooleanValue(res);
}

gstd::value
StgControlScript::Func_LoadCommonDataAreaA2(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  StgControlScript *script = (StgControlScript *)machine->data;
  auto infoSystem = script->systemController_->GetSystemInformation();

  auto commonDataManager = script->systemController_->GetCommonDataManager();

  String nameArea = argv[0].as_string();
  String pathSave = argv[1].as_string();

  bool res = false;

  RecordBuffer record;
  res = record.readFromFile(pathSave, DATA_VERSION_CAREA);
  if (res) {
    auto commonData = std::make_unique<ScriptCommonDataArea>();
    commonData->ReadRecord(record);

    commonDataManager->SetArea(nameArea, MOVE(commonData));
  }

  return script->CreateBooleanValue(res);
}

// STG制御共通関数：キー系
gstd::value StgControlScript::Func_AddVirtualKey(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  int16_t id = argv[0].as_int();
  int16_t key = argv[1].as_int();
  int16_t padButton = argv[2].as_int();

  // EDirectInput (base system::VirtualKeyManager, declared by the nonexistent
  // system/SDLInput.hpp) is gone - the real, live replacement is the global Input singleton
  // (already driven every frame, see Common/StgSystem.cpp's _ResetSystem). Its old
  // GetPadIndex()/AddKeyMap(id, VirtualKey*) shape is now addKeyMap(VirtualKey,
  // Rc<InputMapping>) - InputMapping bundles the scancode/gamepad-index/gamepad-button triple
  // the old VirtualKey object used to. The old API had a single global "the" pad index rather
  // than a per-call one, so default to gamepad 0 here, matching that assumption.
  auto mapping =
    std::make_shared<InputMapping>(static_cast<SDL_Scancode>(key), (int16_t)0, static_cast<SDL_GamepadButton>(padButton));
  Input::instance().addKeyMap(static_cast<VirtualKey>(id), mapping);

  return value();
}

gstd::value
StgControlScript::Func_AddReplayTargetVirtualKey(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  StgControlScript *script = (StgControlScript *)machine->data;
  auto infoSystem = script->systemController_->GetSystemInformation();

  int16_t id = argv[0].as_int();
  infoSystem->AddReplayTargetKey(id);
  // KeyReplayManager doesn't exist anywhere in the repo (replay recording/playback is an entire
  // missing subsystem, not just a dead API - see StgStageController.hpp's removal of it) -
  // the target-key bookkeeping above still happens, only the recording integration is gone.

  return value();
}

gstd::value StgControlScript::Func_SetSkipModeKey(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  danmakufu::FpsController::instance().fastModeKey(static_cast<SDL_Scancode>((int16_t)argv[0].as_float()));
  return value();
}

// STG制御共通関数：システム関連
template <int64_t (StgStageInformation::*Func)()>
gstd::value StgControlScript::Func_StgStageInformation_int64_void(
  gstd::script_machine *machine, int argc, const gstd::value *argv
) {
  StgControlScript *script = (StgControlScript *)machine->data;

  int64_t res = 0;

  StgStageController *stageController = script->systemController_->GetStageController();
  if (stageController) {
    auto stgInfo = stageController->GetStageInformation().get();
    res = (stgInfo->*Func)();
  }

  return script->CreateIntValue(res);
}

template <void (StgStageInformation::*Func)(int64_t)>
gstd::value StgControlScript::Func_StgStageInformation_void_int64(
  gstd::script_machine *machine, int argc, const gstd::value *argv
) {
  StgControlScript *script = (StgControlScript *)machine->data;

  StgStageController *stageController = script->systemController_->GetStageController();
  if (stageController) {
    int64_t inc = argv[0].as_int();
    auto stgInfo = stageController->GetStageInformation().get();
    (stgInfo->*Func)(inc);
  }

  return value();
}

gstd::value StgControlScript::Func_IsReplay(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  StgControlScript *script = (StgControlScript *)machine->data;

  bool res = false;

  StgStageController *stageController = script->systemController_->GetStageController();
  if (stageController) res = stageController->GetStageInformation()->IsReplay();

  return script->CreateBooleanValue(res);
}

gstd::value StgControlScript::Func_AddArchiveFile(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  String path = argv[0].as_string();
  // danmakufu::FileManager::addArchiveFile takes no read-offset argument (the old self-extracting-
  // archive-with-header-offset feature has no equivalent on the new archive loader) - the 2-arg
  // overload's offset is silently ignored, matching the documented-no-op precedent used elsewhere
  // this session for a dropped argument rather than a dropped whole function.
  bool res = danmakufu::FileManager::instance().addArchiveFile(path);
  return StgControlScript::CreateBooleanValue(res);
}

gstd::value
StgControlScript::Func_GetArchiveFilePathList(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  // danmakufu::FileManager has no public way to enumerate a loaded archive's entries by name
  // (mArchives/mArchiveEntries are private, no GetArchiveFile()-equivalent accessor) - a real
  // fix needs a new FileManager entry point, not just a rename. Documented no-op until then.
  DNH_LOG_WARNING("GetArchiveFilePathList: not yet implemented - FileManager has no public "
                   "per-archive entry enumeration API");
  return StgControlScript::CreateStringArrayValue(Vec<String>());
}

gstd::value
StgControlScript::Func_GetCurrentUpdateFps(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  return StgControlScript::CreateFloatValue(danmakufu::FpsController::instance().currentWorkFps());
}

gstd::value
StgControlScript::Func_GetCurrentRenderFps(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  return StgControlScript::CreateFloatValue(danmakufu::FpsController::instance().currentRenderFps());
}

gstd::value
StgControlScript::Func_GetLastFrameUpdateSpeed(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  ETaskManager &taskManager = ETaskManager::instance();
  return StgControlScript::CreateIntValue(taskManager.SetWorkTime());
}

gstd::value
StgControlScript::Func_GetLastFrameRenderSpeed(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  ETaskManager &taskManager = ETaskManager::instance();
  return StgControlScript::CreateIntValue(taskManager.GetRenderTime());
}

gstd::value StgControlScript::Func_GetStageTime(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  StgControlScript *script = (StgControlScript *)machine->data;

  uint64_t res = 0;

  StgStageController *stageController = script->systemController_->GetStageController();
  if (stageController) {
    Rc<StgStageInformation> infoStage = stageController->GetStageInformation();

    uint64_t time = monotonicNanoseconds();
    uint64_t timeStart = infoStage->GetStageStartTime();
    res = (timeStart > 0) ? time - timeStart : 0;
  }

  return script->CreateIntValue(res);
}

gstd::value StgControlScript::Func_GetStageTimeF(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  StgControlScript *script = (StgControlScript *)machine->data;

  uint32_t res = 0;

  StgStageController *stageController = script->systemController_->GetStageController();
  if (stageController) {
    Rc<StgStageInformation> infoStage = stageController->GetStageInformation();
    res = infoStage->GetCurrentFrame();
  }

  return script->CreateIntValue(res);
}

gstd::value StgControlScript::Func_GetPackageTime(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  StgControlScript *script = (StgControlScript *)machine->data;

  uint32_t res = 0;

  StgPackageController *packageController = script->systemController_->GetPackageController();
  if (packageController) {
    Rc<StgPackageInformation> infoPackage = packageController->GetPackageInformation();

    uint64_t time = monotonicNanoseconds();
    uint64_t timeStart = infoPackage->GetPackageStartTime();
    res = (timeStart > 0) ? time - timeStart : 0;
  }

  return script->CreateIntValue(res);
}

gstd::value StgControlScript::Func_GetStgFrameLeft(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  StgControlScript *script = (StgControlScript *)machine->data;
  StgStageController *stageController = script->systemController_->GetStageController();

  int32_t res = 0;
  if (stageController) res = stageController->GetStageInformation()->GetStgFrameRect()->left();

  return script->CreateFloatValue(res);
}

gstd::value StgControlScript::Func_GetStgFrameTop(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  StgControlScript *script = (StgControlScript *)machine->data;
  StgStageController *stageController = script->systemController_->GetStageController();

  int32_t res = 0;
  if (stageController) res = stageController->GetStageInformation()->GetStgFrameRect()->top();

  return script->CreateFloatValue(res);
}

gstd::value StgControlScript::Func_GetStgFrameWidth(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  StgControlScript *script = (StgControlScript *)machine->data;
  StgStageController *stageController = script->systemController_->GetStageController();

  int32_t res = 0;
  if (stageController) {
    irect *rect = stageController->GetStageInformation()->GetStgFrameRect();
    res = rect->right() - rect->left();
  }

  return script->CreateFloatValue(res);
}

gstd::value StgControlScript::Func_GetStgFrameHeight(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  StgControlScript *script = (StgControlScript *)machine->data;
  StgStageController *stageController = script->systemController_->GetStageController();

  int32_t res = 0;
  if (stageController) {
    irect *rect = stageController->GetStageInformation()->GetStgFrameRect();
    res = rect->bottom() - rect->top();
  }

  return script->CreateFloatValue(res);
}

gstd::value
StgControlScript::Func_GetMainPackageScriptPath(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  StgControlScript *script = (StgControlScript *)machine->data;
  StgPackageController *packageController = script->systemController_->GetPackageController();

  String path = "";
  if (packageController) {
    Rc<ScriptInformation> infoScript = packageController->GetPackageInformation()->GetMainScriptInformation();
    path = infoScript->pathScript_;
  }

  return script->CreateStringValue(path);
}

gstd::value StgControlScript::Func_GetScriptPathList(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  StgControlScript *script = (StgControlScript *)machine->data;

  Vec<String> listRes;
  String dir = argv[0].as_string();
  dir = PathProperty::GetFileDirectory(dir);

  int typeScript = argv[1].as_int();

  Vec<String> listFile = File::GetFilePathList(dir);
  for (auto &path : listFile) {
    String ext = PathProperty::GetFileExtension(path);
    if (ScriptInformation::IsExcludeExtension(ext)) continue;

    path = PathProperty::GetUnique(path);
    Rc<ScriptInformation> infoScript = ScriptInformation::CreateScriptInformation(path, true);
    if (infoScript == nullptr) continue;
    if (typeScript != TYPE_SCRIPT_ALL && typeScript != infoScript->type_) continue;

    script->mapScriptInfo_[path] = infoScript;
    listRes.push_back(path);
  }

  return script->CreateStringArrayValue(listRes);
}

gstd::value StgControlScript::Func_GetScriptInfoA1(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  StgControlScript *script = (StgControlScript *)machine->data;

  String path = argv[0].as_string();
  int type = argv[1].as_int();

  Rc<ScriptInformation> infoScript = nullptr;

  auto itr = script->mapScriptInfo_.find(path);
  if (itr != script->mapScriptInfo_.end())
    infoScript = itr->second;
  else {
    infoScript = ScriptInformation::CreateScriptInformation(path, true);
    script->mapScriptInfo_[path] = infoScript;
  }
  if (infoScript == nullptr)
    throw Exception("GetScriptInfoA1: " + ErrorUtility::GetFileNotFoundErrorMessage(path, true));

  value res;
  switch (type) {
  case INFO_SCRIPT_TYPE:
    res = script->CreateIntValue(infoScript->type_);
    break;
  case INFO_SCRIPT_PATH:
    res = script->CreateStringValue(infoScript->pathScript_);
    break;
  case INFO_SCRIPT_ID:
    res = script->CreateStringValue(infoScript->id_);
    break;
  case INFO_SCRIPT_TITLE:
    res = script->CreateStringValue(infoScript->title_);
    break;
  case INFO_SCRIPT_TEXT:
    res = script->CreateStringValue(infoScript->text_);
    break;
  case INFO_SCRIPT_IMAGE:
    res = script->CreateStringValue(infoScript->pathImage_);
    break;
  case INFO_SCRIPT_REPLAY_NAME:
    res = script->CreateStringValue(infoScript->replayName_);
    break;
  }

  return res;
}

gstd::value StgControlScript::Func_IsEngineFastMode(script_machine *machine, int argc, const value *argv) {
  return StgControlScript::CreateBooleanValue(danmakufu::FpsController::instance().isFastMode());
}

gstd::value StgControlScript::Func_GetConfigWindowSizeIndex(script_machine *machine, int argc, const value *argv) {
  size_t index = DnhConfiguration::instance().windowSizeIndex;
  return StgControlScript::CreateIntValue(index);
}

gstd::value StgControlScript::Func_GetConfigWindowSizeList(script_machine *machine, int argc, const value *argv) {
  StgControlScript *script = (StgControlScript *)machine->data;
  const auto &sizeList = DnhConfiguration::instance().windowSizeList;
  Vec<gstd::value> resListSizes;
  for (const glm::ivec2 &size : sizeList) {
    const int32_t pair[2] = {size.x, size.y};
    resListSizes.push_back(StgControlScript::CreateIntArrayValue(pair, 2U));
  }
  return script->CreateValueArrayValue(resListSizes);
}

gstd::value StgControlScript::Func_GetConfigVirtualKeyMapping(script_machine *machine, int argc, const value *argv) {
  VirtualKey vk = static_cast<VirtualKey>((int16_t)argv->as_int());

  int16_t key_pad[2] = {
    static_cast<int16_t>(VirtualKey::KEY_INVALID),
    static_cast<int16_t>(VirtualKey::KEY_INVALID),
  };

  auto &keyMap = DnhConfiguration::instance().keyMap;
  auto itr = keyMap.find(vk);
  if (itr != keyMap.end()) {
    key_pad[0] = static_cast<int16_t>(itr->second->scancode);
    key_pad[1] = static_cast<int16_t>(itr->second->gamepadButton);
  }

  return StgControlScript::CreateIntArrayValue(key_pad, 2U);
}

gstd::value StgControlScript::Func_GetConfigWindowTitle(script_machine *machine, int argc, const value *argv) {
  // EDirectGraphics (base DirectGraphicsPrimaryWindow/system::SDLWindow) is gone - the "config"
  // window title (as opposed to the live window's current title, see Func_SetWindowTitle below)
  // is just the configured value, still real and unrelated to any dead API.
  return StgControlScript::CreateStringValue(DnhConfiguration::instance().windowTitle);
}

gstd::value StgControlScript::Func_SetWindowTitle(script_machine *machine, int argc, const value *argv) {
  // Unlike GetConfigWindowTitle above, this retitles the *live* window - danmakufu::Graphics only
  // holds a `const MainWindow*` with no public accessor, and MainWindow itself exposes no title
  // setter (only BaseWindow::window() -> SDL::WindowRef, which isn't reachable from here). No
  // live window handle is wired through to the scripting layer yet - documented no-op.
  DNH_LOG_WARNING("SetWindowTitle: not yet implemented - no live window handle reachable here");
  return value();
}

gstd::value StgControlScript::Func_SetEnableUnfocusedProcessing(script_machine *machine, int argc, const value *argv) {
  bool enable = argv[0].as_boolean();
  DnhConfiguration::instance().enableUnfocusedProcessing = enable;

  return value();
}

value StgControlScript::Func_IsWindowFocused(gstd::script_machine *machine, int argc, const value *argv) {
  // EApplication is declared nowhere in the repo at all (not even a broken declaration, like
  // ELogger's/KeyReplayManager's - a genuinely missing type). No focus-query API has been wired
  // up to replace it (see StgSystemController::_ControlScene's matching stub) - assume focused
  // rather than assume unfocused, so scripts gating behavior on focus don't spuriously skip work.
  return StgControlScript::CreateBooleanValue(true);
}

// STG共通関数：描画関連
// The old "invalid render priority window" mapped a numeric range to "don't draw this"; that's
// SubLayer::visible now (see StgSystemController::SetSubLayerVisible/ClearSubLayerVisibility).
// Targets RenderLayer::World, matching where the StgFrame priority band used to live.
gstd::value
StgControlScript::Func_ClearInvalidRenderPriority(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  StgControlScript *script = (StgControlScript *)machine->data;
  script->systemController_->ClearSubLayerVisibility(RenderLayer::World);
  return value();
}

gstd::value
StgControlScript::Func_SetInvalidRenderPriorityA1(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  StgControlScript *script = (StgControlScript *)machine->data;

  u16 subLayerMin = static_cast<u16>(argv[0].as_int());
  u16 subLayerMax = static_cast<u16>(argv[1].as_int());
  script->systemController_->ClearSubLayerVisibility(RenderLayer::World);
  script->systemController_->SetSubLayerVisible(RenderLayer::World, subLayerMin, subLayerMax, false);

  return value();
}

gstd::value
StgControlScript::Func_GetReservedRenderTargetName(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  // ETextureManager (Singleton<ETextureManager>, TextureManager) is gone - the new TextureManager
  // has no reserved-render-target-name concept at all (a D3D9-era named-target scheme). Its only
  // caller, RenderToTextureA/B below, is itself stubbed - documented no-op alongside it.
  StgControlScript *script = (StgControlScript *)machine->data;
  DNH_LOG_WARNING("GetReservedRenderTargetName: not yet implemented for the layer-based renderer");
  return script->CreateStringValue(String());
}

template <bool OVERRIDE_RT>
gstd::value StgControlScript::Func_RenderToTextureA(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  // FrameRenderer has no "render a subset of the scene to an offscreen texture" capability yet -
  // it always composites all three layers into the accumulator (see Graphics/FrameRenderer.hpp).
  // The old priMin/priMax range this took no longer means anything (StgSystemController::
  // RenderScriptObject(int,int) is gone, replaced by RenderScriptObject(RenderLayer)). Real
  // support needs a FrameRenderer::renderLayerToTexture(RenderLayer, Texture&)-shaped method;
  // until then this is a documented no-op rather than a force-fit onto the old semantics.
  DNH_LOG_WARNING("RenderToTexture: not yet implemented for the layer-based renderer");
  return value();
}

template <bool OVERRIDE_RT>
gstd::value StgControlScript::Func_RenderToTextureB(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  // Same gap as Func_RenderToTextureA above, plus this variant's own render-target-swap path
  // (DirectGraphics::GetBase()/SetRenderTarget/BeginScene-EndScene) is entirely D3D9 - the SDL
  // GPU FrameRenderer has no offscreen-texture render target concept yet. Documented no-op.
  DNH_LOG_WARNING("RenderToTexture: not yet implemented for the layer-based renderer");
  return value();
}

// The 3 SaveSnapShot* functions below captured the D3D9 backbuffer surface directly
// (IDirect3DSurface9/D3DXSaveSurfaceToFile) - that whole capture path is gone with D3D9. Real
// support needs a texture-readback pipeline against the default framebuffer, which doesn't exist
// yet; stubbed to compile, matching the Func_RenderToTextureA precedent (M1.4).
gstd::value StgControlScript::Func_SaveSnapShotA1(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  StgControlScript *script = (StgControlScript *)machine->data;
  DNH_LOG_WARNING("SaveSnapShot: not yet implemented for the OpenGL renderer");
  return script->CreateBooleanValue(false);
}

gstd::value StgControlScript::Func_SaveSnapShotA2(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  StgControlScript *script = (StgControlScript *)machine->data;
  DNH_LOG_WARNING("SaveSnapShot: not yet implemented for the OpenGL renderer");
  return script->CreateBooleanValue(false);
}

gstd::value StgControlScript::Func_SaveSnapShotA3(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  StgControlScript *script = (StgControlScript *)machine->data;
  DNH_LOG_WARNING("SaveSnapShot: not yet implemented for the OpenGL renderer");
  return script->CreateBooleanValue(false);
}

// STG制御共通関数：自機関連
gstd::value StgControlScript::Func_GetPlayerID(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  StgControlScript *script = (StgControlScript *)machine->data;

  String id = "";

  StgStageController *stageController = script->systemController_->GetStageController();
  if (stageController) id = stageController->GetStageInformation()->GetPlayerScriptInformation()->id_;

  return script->CreateStringValue(id);
}

gstd::value
StgControlScript::Func_GetPlayerReplayName(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  StgControlScript *script = (StgControlScript *)machine->data;

  String replayName = "";

  StgStageController *stageController = script->systemController_->GetStageController();
  if (stageController) replayName = stageController->GetStageInformation()->GetPlayerScriptInformation()->replayName_;

  return script->CreateStringValue(replayName);
}

// STG制御共通関数：ユーザスクリプト
gstd::value
StgControlScript::Func_SetPauseScriptPath(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  StgControlScript *script = (StgControlScript *)machine->data;
  auto info = script->systemController_->GetSystemInformation();

  String path = argv[0].as_string();
  info->SetPauseScriptPath(path);

  return value();
}

gstd::value
StgControlScript::Func_SetEndSceneScriptPath(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  StgControlScript *script = (StgControlScript *)machine->data;
  auto info = script->systemController_->GetSystemInformation();

  String path = argv[0].as_string();
  info->SetEndSceneScriptPath(path);

  return value();
}

gstd::value
StgControlScript::Func_SetReplaySaveSceneScriptPath(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  StgControlScript *script = (StgControlScript *)machine->data;
  auto info = script->systemController_->GetSystemInformation();

  String path = argv[0].as_string();
  info->SetReplaySaveSceneScriptPath(path);

  return value();
}

// STG制御共通関数：自機スクリプト
gstd::value
StgControlScript::Func_GetLoadFreePlayerScriptList(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  StgControlScript *script = (StgControlScript *)machine->data;
  StgControlScriptInformation *infoControlScript = script->systemController_->GetControlScriptInformation();

  infoControlScript->LoadFreePlayerList();
  Vec<Rc<ScriptInformation>> &listFreePlayer = infoControlScript->GetFreePlayerList();

  return script->CreateFloatValue(listFreePlayer.size());
}

gstd::value
StgControlScript::Func_GetFreePlayerScriptCount(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  StgControlScript *script = (StgControlScript *)machine->data;
  StgControlScriptInformation *infoControlScript = script->systemController_->GetControlScriptInformation();

  Vec<Rc<ScriptInformation>> &listFreePlayer = infoControlScript->GetFreePlayerList();

  return script->CreateFloatValue(listFreePlayer.size());
}

gstd::value
StgControlScript::Func_GetFreePlayerScriptInfo(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  StgControlScript *script = (StgControlScript *)machine->data;
  StgControlScriptInformation *infoControlScript = script->systemController_->GetControlScriptInformation();

  Vec<Rc<ScriptInformation>> &listFreePlayer = infoControlScript->GetFreePlayerList();

  int index = argv[0].as_int();
  int type = argv[1].as_int();
  if (index < 0 || index >= listFreePlayer.size())
    script->RaiseError(ErrorUtility::GetErrorMessage(ErrorUtility::ERROR_OUTOFRANGE_INDEX));

  Rc<ScriptInformation> infoPlayer = listFreePlayer[index];
  value res;
  switch (type) {
  case INFO_SCRIPT_PATH:
    res = script->CreateStringValue(infoPlayer->pathScript_);
    break;
  case INFO_SCRIPT_ID:
    res = script->CreateStringValue(infoPlayer->id_);
    break;
  case INFO_SCRIPT_TITLE:
    res = script->CreateStringValue(infoPlayer->title_);
    break;
  case INFO_SCRIPT_TEXT:
    res = script->CreateStringValue(infoPlayer->text_);
    break;
  case INFO_SCRIPT_IMAGE:
    res = script->CreateStringValue(infoPlayer->pathImage_);
    break;
  case INFO_SCRIPT_REPLAY_NAME:
    res = script->CreateStringValue(infoPlayer->replayName_);
    break;
  }

  return res;
}

// STG制御共通関数：リプレイ関連
gstd::value StgControlScript::Func_LoadReplayList(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  StgControlScript *script = (StgControlScript *)machine->data;

  StgControlScriptInformation *infoControlScript = script->systemController_->GetControlScriptInformation();
  auto infoSystem = script->systemController_->GetSystemInformation();

  String &pathMainScript = infoSystem->GetMainScriptInformation()->pathScript_;
  infoControlScript->LoadReplayInformation(pathMainScript);

  return value();
}

gstd::value
StgControlScript::Func_GetValidReplayIndices(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  StgControlScript *script = (StgControlScript *)machine->data;

  StgControlScriptInformation *infoControlScript = script->systemController_->GetControlScriptInformation();
  Rc<ReplayInformationManager> replayInfoManager = infoControlScript->GetReplayInformationManager();

  Vec<int> listValidIndices = replayInfoManager->indexList();
  return script->CreateIntArrayValue(listValidIndices);
}

gstd::value
StgControlScript::Func_IsValidReplayIndex(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  StgControlScript *script = (StgControlScript *)machine->data;

  StgControlScriptInformation *infoControlScript = script->systemController_->GetControlScriptInformation();
  Rc<ReplayInformationManager> replayInfoManager = infoControlScript->GetReplayInformationManager();

  int index = argv[0].as_int();
  return script->CreateBooleanValue(replayInfoManager->info(index) != nullptr);
}

gstd::value StgControlScript::Func_GetReplayInfo(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  StgControlScript *script = (StgControlScript *)machine->data;

  StgControlScriptInformation *infoControlScript = script->systemController_->GetControlScriptInformation();
  auto infoSystem = script->systemController_->GetSystemInformation();

  Rc<ReplayInformationManager> replayInfoManager = infoControlScript->GetReplayInformationManager();

  int index = argv[0].as_int();
  int type = argv[1].as_int();

  Rc<ReplayInformation> replayInfo;
  if (index == ReplayInformation::INDEX_ACTIVE)
    replayInfo = infoSystem->GetActiveReplayInformation();
  else
    replayInfo = replayInfoManager->info(index);

  if (replayInfo == nullptr) script->RaiseError(ErrorUtility::GetErrorMessage(ErrorUtility::ERROR_OUTOFRANGE_INDEX));

  value res;
  switch (type) {
  case REPLAY_FILE_PATH:
    res = script->CreateStringValue(replayInfo->GetPath());
    break;
  case REPLAY_DATE_TIME:
    res = script->CreateStringValue(replayInfo->GetDateAsString());
    break;
  case REPLAY_USER_NAME:
    res = script->CreateStringValue(replayInfo->GetUserName());
    break;
  case REPLAY_TOTAL_SCORE:
    res = script->CreateIntValue(replayInfo->GetTotalScore());
    break;
  case REPLAY_FPS_AVERAGE:
    res = script->CreateFloatValue(replayInfo->GetAverageFps());
    break;
  case REPLAY_PLAYER_NAME:
    res = script->CreateStringValue(replayInfo->GetPlayerScriptReplayName());
    break;
  case REPLAY_STAGE_INDEX_LIST: {
    Vec<int> listStageI = replayInfo->GetStageIndexList();
    res = script->CreateIntArrayValue(listStageI);
    break;
  }
  case REPLAY_STAGE_START_SCORE_LIST: {
    Vec<int64_t> listScoreD;
    for (int iStage : replayInfo->GetStageIndexList()) {
      Rc<ReplayInformation::StageData> data = replayInfo->GetStageData(iStage);
      listScoreD.push_back(data->GetStartScore());
    }
    res = script->CreateIntArrayValue(listScoreD);
    break;
  }
  case REPLAY_STAGE_LAST_SCORE_LIST: {
    Vec<int64_t> listScoreD;
    for (int iStage : replayInfo->GetStageIndexList()) {
      Rc<ReplayInformation::StageData> data = replayInfo->GetStageData(iStage);
      listScoreD.push_back(data->GetLastScore());
    }
    res = script->CreateIntArrayValue(listScoreD);
    break;
  }
  case REPLAY_COMMENT:
    res = script->CreateStringValue(replayInfo->GetComment());
    break;
  }

  return res;
}

gstd::value StgControlScript::Func_SetReplayInfo(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  StgControlScript *script = (StgControlScript *)machine->data;

  StgControlScriptInformation *infoControlScript = script->systemController_->GetControlScriptInformation();
  auto infoSystem = script->systemController_->GetSystemInformation();

  Rc<ReplayInformationManager> replayInfoManager = infoControlScript->GetReplayInformationManager();

  Rc<ReplayInformation> replayInfo = infoSystem->GetActiveReplayInformation();
  if (replayInfo == nullptr) script->RaiseError("Cannot find a target replay data.");

  int type = argv[0].as_int();

  switch (type) {
  case REPLAY_COMMENT:
    replayInfo->SetComment(argv[1].as_string());
    break;
  }

  return value();
}

gstd::value StgControlScript::Func_GetReplayUserData(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  StgControlScript *script = (StgControlScript *)machine->data;

  StgControlScriptInformation *infoControlScript = script->systemController_->GetControlScriptInformation();
  auto infoSystem = script->systemController_->GetSystemInformation();

  Rc<ReplayInformationManager> replayInfoManager = infoControlScript->GetReplayInformationManager();

  int index = argv[0].as_int();
  String key = argv[1].as_string();

  Rc<ReplayInformation> replayInfo;
  if (index == ReplayInformation::INDEX_ACTIVE)
    replayInfo = infoSystem->GetActiveReplayInformation();
  else
    replayInfo = replayInfoManager->info(index);

  if (replayInfo == nullptr) script->RaiseError(ErrorUtility::GetErrorMessage(ErrorUtility::ERROR_OUTOFRANGE_INDEX));

  return replayInfo->GetUserData(key);
}

gstd::value StgControlScript::Func_SetReplayUserData(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  StgControlScript *script = (StgControlScript *)machine->data;

  StgControlScriptInformation *infoControlScript = script->systemController_->GetControlScriptInformation();
  auto infoSystem = script->systemController_->GetSystemInformation();

  Rc<ReplayInformationManager> replayInfoManager = infoControlScript->GetReplayInformationManager();

  Rc<ReplayInformation> replayInfo = infoSystem->GetActiveReplayInformation();
  if (replayInfo == nullptr) script->RaiseError("The replay data is not found.");

  String key = argv[0].as_string();
  gstd::value val = argv[1];
  replayInfo->SetUserData(key, val);

  return value();
}

gstd::value
StgControlScript::Func_IsReplayUserDataExists(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  StgControlScript *script = (StgControlScript *)machine->data;

  StgControlScriptInformation *infoControlScript = script->systemController_->GetControlScriptInformation();
  auto infoSystem = script->systemController_->GetSystemInformation();

  Rc<ReplayInformationManager> replayInfoManager = infoControlScript->GetReplayInformationManager();

  int index = argv[0].as_int();
  String key = argv[1].as_string();

  Rc<ReplayInformation> replayInfo;
  if (index == ReplayInformation::INDEX_ACTIVE)
    replayInfo = infoSystem->GetActiveReplayInformation();
  else
    replayInfo = replayInfoManager->info(index);

  if (replayInfo == nullptr) script->RaiseError(ErrorUtility::GetErrorMessage(ErrorUtility::ERROR_OUTOFRANGE_INDEX));

  return script->CreateBooleanValue(replayInfo->IsUserDataExists(key));
}

gstd::value StgControlScript::Func_SaveReplay(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  StgControlScript *script = (StgControlScript *)machine->data;

  auto infoSystem = script->systemController_->GetSystemInformation();
  auto infoMain = script->systemController_->GetSystemInformation()->GetMainScriptInformation();

  Rc<ReplayInformation> replayInfoActive = infoSystem->GetActiveReplayInformation();
  if (replayInfoActive == nullptr) script->RaiseError("The replay data is not found.");

  int index = argv[0].as_int();
  if (index <= 0) script->RaiseError("Invalid replay index.");

  String userName = argv[1].as_string();
  replayInfoActive->SetUserName(userName);

  bool res = replayInfoActive->SaveToFile(infoMain->pathScript_, index);
  return script->CreateBooleanValue(res);
}

// ScriptInfoPanel (a debug ImGui panel listing running/loaded scripts) is gone - its base class
// gstd::ILoggerPanel is declared nowhere in the repo (a genuinely missing type, same failure
// shape as ELogger's Logger base - see Common/DnhGcLibImpl.hpp's comment), so this whole class
// was a hard compile error at the declaration itself, not just a dead call site. It had zero
// external references anywhere in the repo (nothing constructed or registered it as a panel -
// the panel-hosting infrastructure it would have plugged into was ELogger's own EAddPanel,
// also gone), so it was deleted outright rather than stubbed - the declaration in
// StgControlScript.hpp was removed alongside this implementation.
