#include "Configuration/DnhConfiguration.hpp"
#include "DnhCommon.hpp"
#include "DnhGcLibImpl.hpp"

// The top-level GcLibImpl.hpp (EDirectGraphics/EApplication/EDirectSoundManager - the Win32/D3D9
// scene-management layer) used to be included here, but nothing in this file actually needs it -
// EApplication::GetInstance() was the only reference, removed along with ETextureManager above.
// That header transitively depends on DirectGraphicsPrimaryWindow, which doesn't exist post-
// SDL3-migration, so dropping this include also keeps this file out of that unrelated blocker.

//*******************************************************************
// EPathProperty
//*******************************************************************
const String &EPathProperty::GetSystemResourceDirectory() {
  static String path = GetModuleDirectory() + "resource/";
  return path;
}

const String &EPathProperty::GetSystemImageDirectory() {
  static String path = GetSystemResourceDirectory() + "img/";
  return path;
}

const String &EPathProperty::GetSystemBgmDirectory() {
  static String path = GetSystemResourceDirectory() + "bgm/";
  return path;
}

const String &EPathProperty::GetSystemSeDirectory() {
  static String path = GetSystemResourceDirectory() + "se/";
  return path;
}

const String &EPathProperty::GetStgScriptRootDirectory() {
  static String path = GetModuleDirectory() + "script/";
  return path;
}

const String &EPathProperty::GetStgDefaultScriptDirectory() {
  static String path = GetStgScriptRootDirectory() + "default_system/";
  return path;
}

const String &EPathProperty::GetPlayerScriptRootDirectory() {
  static String path = GetModuleDirectory() + "script/player/";
  return path;
}

String EPathProperty::GetReplaySaveDirectory(const String &scriptPath) {
  String scriptName = PathProperty::GetFileNameWithoutExtension(scriptPath);
  String dir = PathProperty::GetFileDirectory(scriptPath) + "replay/";
  return dir;
}

String EPathProperty::GetCommonDataPath(const String &scriptPath, const String &area) {
  String dirSave = PathProperty::GetFileDirectory(scriptPath) + "data/";
  String nameMain = PathProperty::GetFileNameWithoutExtension(scriptPath);
  String path = dirSave + nameMain + std::format("_common_{}.dat", area);
  return path;
}

// ELogger's entire implementation is gone along with the class declaration (DnhGcLibImpl.hpp) -
// see that header's comment for why (its `Logger` base doesn't exist anywhere in the repo).

//*******************************************************************
// ETaskManager
//*******************************************************************
ETaskManager::ETaskManager() {
  timeSpentOnRender_ = 0;
  timeSpentOnWork_ = 0;
}

bool ETaskManager::Initialize() {
  InitializeFunctionDivision(TASK_WORK_PRI_MAX, TASK_RENDER_PRI_MAX);
  return true;
}

// ETextureManager's Initialize()/GetReservedRenderTargetName() are gone along with the class
// declaration (DnhGcLibImpl.hpp) - this body was entirely D3D9 (DirectGraphics::GetBase(), the
// old Texture::CreateRenderTarget/GetTextureData API), already broken before this pass. Also
// removed a stray #endif here with no matching #if/#ifdef anywhere in this file - looks like an
// earlier edit deleted the guard but not its closer.

// EDirectInput::Initialize()/ResetVirtualKeyMap() are gone along with the class declaration
// (DnhGcLibImpl.hpp) - the key-map bootstrap this did is ported onto the real Input singleton in
// StgSystemController::_ResetSystem() (Common/StgSystem.cpp) instead.
