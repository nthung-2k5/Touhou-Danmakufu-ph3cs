#pragma once

#include "../GcLib/gstd/Task.hpp"

using namespace gstd;

//*******************************************************************
// EPathProperty
//*******************************************************************
class EPathProperty : public Singleton<EPathProperty>, public PathProperty {
public:
  static const String &GetSystemResourceDirectory();
  static const String &GetSystemImageDirectory();
  static const String &GetSystemBgmDirectory();
  static const String &GetSystemSeDirectory();

  static const String &GetStgScriptRootDirectory();
  static const String &GetStgDefaultScriptDirectory();
  static const String &GetPlayerScriptRootDirectory();

  static String GetReplaySaveDirectory(const String &scriptPath);
  static String GetCommonDataPath(const String &scriptPath, const String &area);
};

// ELogger (Singleton<ELogger>, Logger) is gone - its base class `Logger` is declared nowhere in
// the repo at all (a genuinely missing type - grepped the whole tree, zero hits for `class
// Logger`/`struct Logger`/`namespace Logger`), so this was a hard compile error at the class
// declaration itself, not just a dead call site: `Logger::SetTop`/`Logger::Initialize`/
// `AddLogger`/`GetLogger<T>`/`listLogger_`/`GetLock`/`_Close`/`_ResetDevice`/`bRun_`/`Loop()` -
// a whole GUI logger-window-with-panels interface that never existed post-migration. The real,
// confirmed-working replacement for actual logging is the quill-based DNH_LOG_* macros
// (Core/Log.hpp, already used throughout this session) - every ELogger::GetInstance()->
// WriteTop/WriteError-equivalent call site in this session's touched files was ported to it.
// The debug info-panel/log-window GUI feature itself (EAddPanel/GetInfoPanel/GetWindowLogger)
// has no confirmed replacement wired up yet - those call sites were dropped, not guessed at.

//*******************************************************************
// ETaskManager
//*******************************************************************
class ETaskManager final : public Singleton<ETaskManager>, public WorkRenderTaskManager {
  enum {
    TASK_WORK_PRI_MAX = 10,
    TASK_RENDER_PRI_MAX = 10,
  };

  uint64_t timeSpentOnRender_;
  uint64_t timeSpentOnWork_;

public:
  ETaskManager();

  bool Initialize();

  uint64_t GetRenderTime() { return timeSpentOnRender_; }

  void SetRenderTime(uint64_t t) { timeSpentOnRender_ = t; }

  uint64_t SetWorkTime() { return timeSpentOnWork_; }

  void SetWorkTime(uint64_t t) { timeSpentOnWork_ = t; }
};

// ETextureManager (Singleton<ETextureManager>, TextureManager) is gone - the new TextureManager
// (Graphics/Texture.hpp) has a private constructor with only `friend class AssetRegistry`, so
// this multiple-inheritance shape could never actually construct; it's already its own proper
// Singleton via TextureManager::instance(). Same fix as EMeshManager's deletion (M2.6).

// EDirectInput (Singleton<EDirectInput>, system::VirtualKeyManager) is gone too - its base class
// system::VirtualKeyManager was declared by "system/SDLInput.hpp", which doesn't exist anywhere
// in the repo (a genuinely missing header, not just a stale include - grepped, zero hits). The
// real, already-built, already-live replacement is the global `Input` singleton (source/Input/
// include/Input/Input.hpp, already driven every frame via Input::instance().update() in
// Application::loop()) - same VirtualKey enum (Core/Types.hpp) and near-identical method set
// (getVirtualKeyState/addKeyMap/clearKeyMap/clearKeyState/isTargetKeyCode, camelCase instead of
// PascalCase). Every EDirectInput::GetInstance()->X(...) call site in this session's touched
// files was ported to Input::instance().x(...) directly.