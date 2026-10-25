#ifndef __DIRECTX_SCRIPTMANAGER__
#define __DIRECTX_SCRIPTMANAGER__

#include "DxScript.hpp"

namespace danmakufu {
class ManagedScript;

//*******************************************************************
// ScriptManager
//*******************************************************************
// gstd::FileManager (with its LoadThreadListener/LoadObject/LoadThreadEvent async-load-callback
// interfaces) doesn't exist anywhere in the repo - the new danmakufu::FileManager is a plain
// synchronous getFileStream() API with no listener/callback mechanism. Same discovery already
// made for StgEnemyManager (Common/StgEnemy.hpp) - the background-loading feature this backed
// (LoadScriptInThread) is stubbed to load synchronously instead, see the .cpp.
class ScriptManager {
public:
  enum {
    MAX_CLOSED_SCRIPT_RESULT = 100,
    ID_INVALID = -1,
  };

protected:
  static std::atomic<int64_t> idScript_;

  Mutex lock_;

  std::atomic<bool> bCancelLoad_;
  std::atomic<int> nActiveScriptLoad_;

  bool bHasCloseScriptWork_;

  String error_;
  BTreeMap<int64_t, Rc<ManagedScript>> mapScriptLoad_;
  std::list<Rc<ManagedScript>> listScriptRun_;
  BTreeMap<int64_t, gstd::value> mapClosedScriptResult_;
  std::list<Weak<ScriptManager>> listRelativeManager_;

  int mainThreadID_;

  int64_t _LoadScript(const String &path, Rc<ManagedScript> script);

public:
  ScriptManager();
  virtual ~ScriptManager();

  virtual void CancelLoad() { bCancelLoad_ = true; }

  virtual bool CancelLoadComplete() { return nActiveScriptLoad_ <= 0; }

  virtual void Work();
  virtual void Work(int targetType);
  virtual void Render();

  virtual void SetError(const String &error) { error_ = error; }

  virtual bool IsError() { return error_.size() > 0; }

  void TryThrowError() {
    if (IsError()) throw Exception(error_);
  }

  int GetMainThreadID() { return mainThreadID_; }

  int64_t IssueScriptID() { return ++idScript_; }

  BTreeMap<int64_t, Rc<ManagedScript>> &GetMapScriptLoad() { return mapScriptLoad_; }

  std::list<Rc<ManagedScript>> &GetRunningScriptList() { return listScriptRun_; }

  std::list<Weak<ScriptManager>> &GetRelativeManagerList() { return listRelativeManager_; }

  Rc<ManagedScript> GetScript(int64_t id, bool bSearchInLoad, bool bSearchRelative);
  void StartScript(int64_t id, bool bUnload = true);
  void StartScript(Rc<ManagedScript> id, bool bUnload = true);
  void CloseScript(int64_t id);
  void CloseScript(Rc<ManagedScript> id);
  void CloseScriptOnType(int type);
  bool IsCloseScript(int64_t id);

  bool HasCloseScriptWork() { return bHasCloseScriptWork_; }

  size_t GetAllScriptThreadCount();
  void TerminateScriptAll(const String &message);

  void OrphanAllScripts();

  int64_t LoadScript(const String &path, Rc<ManagedScript> script);
  Rc<ManagedScript> LoadScript(Rc<ScriptManager> manager, const String &path, int type);

  int64_t LoadScriptInThread(const String &path, Rc<ManagedScript> script);
  Rc<ManagedScript> LoadScriptInThread(Rc<ScriptManager> manager, const String &path, int type);

  void UnloadScript(int64_t id);
  void UnloadScript(Rc<ManagedScript> script);

  virtual Rc<ManagedScript> Create(Rc<ScriptManager> manager, int type) = 0;

  virtual void RequestEventAll(int type, const gstd::value *listValue = nullptr, size_t countArgument = 0);

  gstd::value GetScriptResult(int64_t idScript);

  void AddRelativeScriptManager(Weak<ScriptManager> manager) { listRelativeManager_.push_back(manager); }

  static void AddRelativeScriptManagerMutual(Weak<ScriptManager> manager1, Weak<ScriptManager> manager2);
};

//*******************************************************************
// ManagedScript
//*******************************************************************
class ManagedScriptParameter {
public:
  ManagedScriptParameter() {}

  virtual ~ManagedScriptParameter() {}
};

class ManagedScript : public DxScript {
  friend ScriptManager;

public:
  enum {
    TYPE_ALL = -1,

    STATUS_INVALID = 0,
    STATUS_LOADING,
    STATUS_LOADED,
    STATUS_RUNNING,
    STATUS_PAUSED,
    STATUS_CLOSING,
  };

protected:
  Rc<ScriptManager> scriptManager_;

  std::atomic<bool> bBeginLoad_;
  std::atomic<bool> bLoad_;

  int typeScript_;
  Rc<ManagedScriptParameter> scriptParam_;

  bool bEndScript_;
  bool bAutoDeleteObject_;
  std::atomic<bool> bRunning_;
  std::atomic<bool> bPaused_;

  uint64_t runTime_;

  int typeEvent_;
  gstd::value *listValueEvent_;
  size_t listValueEventSize_;

public:
  ManagedScript();
  virtual ~ManagedScript();

  virtual void Reset();

  virtual void SetScriptManager(Rc<ScriptManager> manager);

  virtual void SetScriptParameter(Rc<ManagedScriptParameter> param) { scriptParam_ = param; }

  Rc<ManagedScriptParameter> GetScriptParameter() { return scriptParam_; }

  Rc<ScriptManager> GetScriptManager() { return scriptManager_; }

  bool IsBeginLoad() { return bBeginLoad_; }

  bool IsLoad() { return bLoad_; }

  int GetScriptType() { return typeScript_; }

  bool IsEndScript() { return bEndScript_; }

  void SetEndScript() { bEndScript_ = true; }

  bool IsAutoDeleteObject() { return bAutoDeleteObject_; }

  void SetAutoDeleteObject(bool bEnable) { bAutoDeleteObject_ = bEnable; }

  bool IsRunning() { return bRunning_; }

  bool IsPaused() { return bPaused_; }

  uint64_t GetScriptRunTime() { return runTime_; }

  gstd::value RequestEvent(int type);
  gstd::value RequestEvent(int type, const gstd::value *listValue, size_t countArgument);

  // 制御共通関数：共通データ
  static gstd::value Func_SaveCommonDataAreaA1(gstd::script_machine *machine, int argc, const gstd::value *argv);
  static gstd::value Func_LoadCommonDataAreaA1(gstd::script_machine *machine, int argc, const gstd::value *argv);

  // 制御共通関数：スクリプト操作
  static gstd::value Func_LoadScript(gstd::script_machine *machine, int argc, const gstd::value *argv);
  static gstd::value Func_LoadScriptInThread(gstd::script_machine *machine, int argc, const gstd::value *argv);
  static gstd::value Func_UnloadScript(gstd::script_machine *machine, int argc, const gstd::value *argv);
  static gstd::value Func_UnloadScriptFromCache(gstd::script_machine *machine, int argc, const gstd::value *argv);
  static gstd::value Func_StartScript(gstd::script_machine *machine, int argc, const gstd::value *argv);
  static gstd::value Func_CloseScript(gstd::script_machine *machine, int argc, const gstd::value *argv);
  static gstd::value Func_IsCloseScript(gstd::script_machine *machine, int argc, const gstd::value *argv);
  static gstd::value Func_GetOwnScriptID(gstd::script_machine *machine, int argc, const gstd::value *argv);
  static gstd::value Func_GetEventType(gstd::script_machine *machine, int argc, const gstd::value *argv);
  static gstd::value Func_GetEventArgument(gstd::script_machine *machine, int argc, const gstd::value *argv);
  DNH_FUNCAPI_DECL_(Func_GetEventArgumentCount);
  static gstd::value Func_SetScriptArgument(gstd::script_machine *machine, int argc, const gstd::value *argv);
  static gstd::value Func_GetScriptResult(gstd::script_machine *machine, int argc, const gstd::value *argv);
  static gstd::value Func_SetAutoDeleteObject(gstd::script_machine *machine, int argc, const gstd::value *argv);
  static gstd::value Func_GetAllObjectIdInScript(gstd::script_machine *machine, int argc, const gstd::value *argv);
  static gstd::value Func_GetAllObjectIdInPool(gstd::script_machine *machine, int argc, const gstd::value *argv);
  static gstd::value Func_NotifyEvent(gstd::script_machine *machine, int argc, const gstd::value *argv);
  DNH_FUNCAPI_DECL_(Func_NotifyEventOwn);
  static gstd::value Func_NotifyEventAll(gstd::script_machine *machine, int argc, const gstd::value *argv);
  DNH_FUNCAPI_DECL_(Func_PauseScript);

  DNH_FUNCAPI_DECL_(Func_GetScriptStatus);
};
} // namespace danmakufu

#endif
