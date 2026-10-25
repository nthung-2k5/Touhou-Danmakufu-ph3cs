
#include "ScriptManager.hpp"

using namespace gstd;
using namespace danmakufu;

//*******************************************************************
// ScriptManager
//*******************************************************************
std::atomic<int64_t> ScriptManager::idScript_ = 0;

ScriptManager::ScriptManager() {
  mainThreadID_ = static_cast<int>(SDL_GetCurrentThreadID());

  bCancelLoad_ = false;
  nActiveScriptLoad_ = 0;

  bHasCloseScriptWork_ = false;
}

ScriptManager::~ScriptManager() {}

void ScriptManager::Work() { Work(ManagedScript::TYPE_ALL); }

void ScriptManager::Work(int targetType) {
  bHasCloseScriptWork_ = false;

  for (auto itr = listScriptRun_.begin(); itr != listScriptRun_.end();) {
    Rc<ManagedScript> script = *itr;
    int type = script->GetScriptType();

    if (script->IsPaused()) script->runTime_ = 0;
    if (script->IsPaused() || (targetType != ManagedScript::TYPE_ALL && targetType != type)) {
      ++itr;
      continue;
    }

    const auto startTime = std::chrono::steady_clock::now();
    if (script->IsEndScript()) {
      BTreeMap<String, script_block *>::iterator itrEvent;
      if (script->IsEventExists("Finalize", itrEvent)) script->Run(itrEvent);

      bHasCloseScriptWork_ |= true;
      itr = listScriptRun_.erase(itr);
    } else {
      BTreeMap<String, script_block *>::iterator itrEvent;
      if (script->IsEventExists("MainLoop", itrEvent)) script->Run(itrEvent);

      bHasCloseScriptWork_ |= script->IsEndScript();
      ++itr;
    }
    const auto endTime = std::chrono::steady_clock::now();

    script->runTime_ = std::chrono::duration_cast<std::chrono::microseconds>(endTime - startTime).count();
  }
}

void ScriptManager::Render() {
  // What?
}

Rc<ManagedScript> ScriptManager::GetScript(int64_t id, bool bSearchInLoad, bool bSearchRelative) {
  Rc<ManagedScript> res = nullptr;
  {
    Lock lock(lock_);

    if (bSearchInLoad) {
      auto itr = mapScriptLoad_.find(id);
      if (itr != mapScriptLoad_.end()) {
        res = itr->second;
      }
    }
    if (res == nullptr) {
      for (auto pScriptRun : listScriptRun_) {
        if (pScriptRun && pScriptRun->GetScriptID() == id) {
          res = pScriptRun;
          goto get_script_res;
        }
      }

      if (bSearchRelative) {
        for (auto pWeakManager : listRelativeManager_) {
          if (auto pManager = (pWeakManager).lock()) {
            for (auto pScript : pManager->listScriptRun_) {
              if (pScript && pScript->GetScriptID() == id) {
                res = pScript;
                goto get_script_res;
              }
            }
          }
        }
      }
    }
  get_script_res:;
  }
  return res;
}

void ScriptManager::StartScript(int64_t id, bool bUnload) {
  BTreeMap<int64_t, Rc<ManagedScript>>::iterator itrMap;
  {
    Lock lock(lock_);

    itrMap = mapScriptLoad_.find(id);
    if (itrMap == mapScriptLoad_.end()) return;

    StartScript(itrMap->second, bUnload);
  }
}

void ScriptManager::StartScript(Rc<ManagedScript> script, bool bUnload) {
  if (!script->IsLoad()) {
    uint32_t count = 0;
    while (!script->IsLoad()) {
      if (count % 100 == 0) {
        DNH_LOG_WARNING(
          "ScriptManager: Script is still loading... [{}]",
          PathProperty::ReduceModuleDirectory(script->GetPath())
        );
      }
      std::this_thread::sleep_for(10ms);
      ++count;
    }
  }

  {
    Lock lock(lock_);

    for (auto &iScript : listScriptRun_) {
      if (iScript->GetScriptID() == script->GetScriptID()) {
        DNH_LOG_ERROR(
          "ScriptManager: Cannot run multiple instances of the same loaded script simultaneously. [{}]\r\n",
          PathProperty::ReduceModuleDirectory(script->GetPath())
        );
        return;
      }
    }

    if (bUnload) mapScriptLoad_.erase(script->GetScriptID());
    listScriptRun_.push_back(script);
  }

  if (script) {
    TryThrowError(); // Rethrows the error (for scripts loaded in the load thread)

    script->Reset();
    script->bRunning_ = true;

    script->Run(); // Execute code in the global scope

    BTreeMap<String, script_block *>::iterator itrEvent;
    if (script->IsEventExists("Initialize", itrEvent)) script->Run(itrEvent);
  }
}

void ScriptManager::CloseScript(int64_t id) {
  for (auto &pScript : listScriptRun_) {
    if (pScript->GetScriptID() == id) {
      CloseScript(pScript);
      break;
    }
  }
}

void ScriptManager::CloseScript(Rc<ManagedScript> id) {
  if (id == nullptr) return;

  id->SetEndScript();
  id->bRunning_ = false;

  mapClosedScriptResult_[id->GetScriptID()] = id->GetResultValue();
  if (mapClosedScriptResult_.size() > MAX_CLOSED_SCRIPT_RESULT)
    mapClosedScriptResult_.erase(mapClosedScriptResult_.begin());

  if (id->IsAutoDeleteObject()) id->GetObjectManager()->DeleteObjectByScriptID(id->GetScriptID());
}

void ScriptManager::CloseScriptOnType(int type) {
  for (auto &pScript : listScriptRun_) {
    if (pScript->GetScriptType() == type) {
      CloseScript(pScript);
    }
  }
}

bool ScriptManager::IsCloseScript(int64_t id) {
  Rc<ManagedScript> script = GetScript(id, true, true);
  bool res = script == nullptr || script->IsEndScript();
  return res;
}

size_t ScriptManager::GetAllScriptThreadCount() {
  size_t res = 0;
  {
    // Lock lock(mMutex);
    for (auto &pScript : listScriptRun_) {
      res += pScript->GetThreadCount();
    }
  }
  return res;
}

void ScriptManager::TerminateScriptAll(const String &message) {
  {
    Lock lock(lock_);
    for (auto &pScript : listScriptRun_) {
      pScript->Terminate(message);
    }
  }
}

void ScriptManager::OrphanAllScripts() {
  {
    Lock lock(lock_);

    mapScriptLoad_.clear();
    listScriptRun_.clear();

    /*
    for (auto itr = listRelativeManager_.begin(); itr != listRelativeManager_.end(); ++itr) {
            if (auto pManager = itr->lock())
                    pManager->OrphanAllScripts();
    }
    */
  }
}

int64_t ScriptManager::_LoadScript(const String &path, Rc<ManagedScript> script) {
  ++nActiveScriptLoad_;
  int64_t res = script->GetScriptID();

  script->bBeginLoad_ = true;

  script->SetSourceFromFile(path);
  script->Compile();

  BTreeMap<String, script_block *>::iterator itrEvent;
  if (script->IsEventExists("Loading", itrEvent)) script->Run(itrEvent);

  script->bLoad_ = true;
  script->bRunning_ = false;
  {
    // Lock lock(mMutex);
    StaticLock lock = StaticLock();
    mapScriptLoad_[res] = script;
  }

  --nActiveScriptLoad_;
  return res;
}

int64_t ScriptManager::LoadScript(const String &path, Rc<ManagedScript> script) {
  int64_t res = _LoadScript(path, script);
  return res;
}

Rc<ManagedScript> ScriptManager::LoadScript(Rc<ScriptManager> manager, const String &path, int type) {
  Rc<ManagedScript> script = Create(manager, type);
  this->LoadScript(path, script);
  return script;
}

// gstd::FileManager's async load-thread mechanism (LoadThreadEvent/AddLoadThreadEvent/
// LoadThreadListener) doesn't exist anywhere in the repo (see the class-level comment in
// ScriptManager.hpp) - LoadScriptInThread now loads synchronously instead of queuing to a
// background thread. This preserves every script-facing behavior (the script still loads and
// becomes runnable) at the cost of the "doesn't block this frame" property, same trade-off
// already made for StgEnemyManager's boss-scene preloading and StgIntersection.cpp's ParallelFor.
int64_t ScriptManager::LoadScriptInThread(const String &path, Rc<ManagedScript> script) {
  return _LoadScript(path, script);
}

Rc<ManagedScript>
ScriptManager::LoadScriptInThread(Rc<ScriptManager> manager, const String &path, int type) {
  Rc<ManagedScript> script = Create(manager, type);
  LoadScriptInThread(path, script);
  return script;
}

void ScriptManager::UnloadScript(int64_t id) {
  Lock lock(lock_);
  mapScriptLoad_.erase(id);
}

void ScriptManager::UnloadScript(Rc<ManagedScript> script) { UnloadScript(script->GetScriptID()); }

void ScriptManager::RequestEventAll(int type, const gstd::value *listValue, size_t countArgument) {
  {
    for (auto &pScript : listScriptRun_) {
      if (pScript->IsEndScript() /*|| pScript->IsPaused()*/) continue;
      pScript->RequestEvent(type, listValue, countArgument);
    }
  }

  for (auto itrManager = listRelativeManager_.begin(); itrManager != listRelativeManager_.end();) {
    if (auto manager = itrManager->lock()) {
      for (auto &pScript : manager->listScriptRun_) {
        if (pScript->IsEndScript() /*|| pScript->IsPaused()*/) continue;
        pScript->RequestEvent(type, listValue, countArgument);
      }
      ++itrManager;
    } else {
      itrManager = listRelativeManager_.erase(itrManager);
    }
  }
}

gstd::value ScriptManager::GetScriptResult(int64_t idScript) {
  gstd::value res;
  Rc<ManagedScript> script = GetScript(idScript, false, true);
  if (script) {
    res = script->GetResultValue();
  } else {
    auto itr = mapClosedScriptResult_.find(idScript);
    if (itr != mapClosedScriptResult_.end()) {
      res = itr->second;
    }
  }

  return res;
}

void ScriptManager::AddRelativeScriptManagerMutual(Weak<ScriptManager> manager1, Weak<ScriptManager> manager2) {
  auto lManager1 = manager1.lock();
  auto lManager2 = manager2.lock();
  if (lManager1 != nullptr && lManager2 != nullptr) {
    lManager1->AddRelativeScriptManager(manager2);
    lManager2->AddRelativeScriptManager(manager1);
  }
}

//*******************************************************************
// ManagedScript
//*******************************************************************
static const Vec<function> managedScriptFunction = {
  {"LoadScript", ManagedScript::Func_LoadScript, 1},
  {"LoadScriptInThread", ManagedScript::Func_LoadScriptInThread, 1},
  {"UnloadScript", ManagedScript::Func_UnloadScript, 1},
  {"UnloadScriptFromCache", ManagedScript::Func_UnloadScriptFromCache, 1},

  {"StartScript", ManagedScript::Func_StartScript, 1},
  {"StartScript", ManagedScript::Func_StartScript, 2}, // Overloaded

  {"CloseScript", ManagedScript::Func_CloseScript, 1},

  {"IsCloseScript", ManagedScript::Func_IsCloseScript, 1},
  {"GetOwnScriptID", ManagedScript::Func_GetOwnScriptID, 0},

  {"GetEventType", ManagedScript::Func_GetEventType, 0},
  {"GetEventArgument", ManagedScript::Func_GetEventArgument, 1},
  {"GetEventArgumentCount", ManagedScript::Func_GetEventArgumentCount, 0},
  {"SetScriptArgument", ManagedScript::Func_SetScriptArgument, 3},
  {"GetScriptResult", ManagedScript::Func_GetScriptResult, 1},
  {"SetAutoDeleteObject", ManagedScript::Func_SetAutoDeleteObject, 1},
  {"GetAllObjectIdInScript", ManagedScript::Func_GetAllObjectIdInScript, 0},
  {"GetAllObjectIdInScript", ManagedScript::Func_GetAllObjectIdInScript, 1}, // Overloaded
  {"GetAllObjectIdInPoo", ManagedScript::Func_GetAllObjectIdInPool, 0},

  {"NotifyEvent", ManagedScript::Func_NotifyEvent, -3},       // 2 fixed (+ ...) -> 2 minimum
  {"NotifyEventOwn", ManagedScript::Func_NotifyEventOwn, -2}, // 1 fixed (+ ...) -> 1 minimum
  {"NotifyEventAl", ManagedScript::Func_NotifyEventAll, -2},  // 1 fixed (+ ...) -> 1 minimum
  {"PauseScript", ManagedScript::Func_PauseScript, 2},

  {"GetScriptStatus", ManagedScript::Func_GetScriptStatus, 1},
};
static const Vec<constant> managedScriptConstant = {
  constant("STATUS_INVALID", ManagedScript::STATUS_INVALID),
  constant("STATUS_LOADED", ManagedScript::STATUS_LOADED),
  constant("STATUS_LOADING", ManagedScript::STATUS_LOADING),
  constant("STATUS_RUNNING", ManagedScript::STATUS_RUNNING),
  constant("STATUS_PAUSED", ManagedScript::STATUS_PAUSED),
  constant("STATUS_CLOSING", ManagedScript::STATUS_CLOSING),
};

ManagedScript::ManagedScript() {
  scriptManager_ = nullptr;

  _AddFunction(&managedScriptFunction);
  _AddConstant(&managedScriptConstant);

  bBeginLoad_ = false;
  bLoad_ = false;

  bEndScript_ = false;
  bAutoDeleteObject_ = false;
  bRunning_ = false;
  bPaused_ = false;

  runTime_ = 0;

  typeEvent_ = -1;
  listValueEvent_ = nullptr;
  listValueEventSize_ = 0;
}

ManagedScript::~ManagedScript() {
  // listValueEvent_ shouldn't be delete'd, that's the job of whatever was calling RequestEvent,
  //	doing so will cause a memory corruption + crash if there was a script error in Run().

  // delete[] listValueEvent_, listValueEvent_ = nullptr;
  listValueEventSize_ = 0;

  /*
  Logger::WriteTop(StringUtils::Format(
          "Released script: %s (Manager=%08x, Type=%d)",
          PathProperty::GetFileName(GetPath()).c_str(), (int)scriptManager_, typeScript_));
  */
}

void ManagedScript::Reset() {
  ScriptClientBase::Reset();

  bEndScript_ = false;
  bRunning_ = false;
  bPaused_ = false;
}

void ManagedScript::SetScriptManager(Rc<ScriptManager> manager) {
  scriptManager_ = manager;
  mainThreadID_ = scriptManager_->GetMainThreadID();
  idScript_ = scriptManager_->IssueScriptID();
}

gstd::value ManagedScript::RequestEvent(int type) { return RequestEvent(type, nullptr, 0); }

gstd::value ManagedScript::RequestEvent(int type, const gstd::value *listValue, size_t countArgument) {
  gstd::value res;
  BTreeMap<String, script_block *>::iterator itrEvent;
  if (!IsEventExists("Event", itrEvent)) {
    return res;
  }

  // Run() may overwrite these if it invokes another RequestEvent
  int prevEventType = typeEvent_;
  gstd::value *prevArgv = listValueEvent_;
  size_t prevArgc = listValueEventSize_;
  gstd::value prevValue = valueRes_;

  typeEvent_ = type;
  listValueEvent_ = const_cast<value *>(listValue);
  listValueEventSize_ = countArgument;
  valueRes_ = gstd::value();

  Run(itrEvent);
  res = GetResultValue();

  // Restore previous values
  typeEvent_ = prevEventType;
  listValueEvent_ = prevArgv;
  listValueEventSize_ = prevArgc;
  valueRes_ = prevValue;

  return res;
}

// STG制御共通関数：スクリプト操作
gstd::value ManagedScript::Func_LoadScript(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  ManagedScript *script = (ManagedScript *)machine->data;
  auto scriptManager = script->scriptManager_;

  String path = argv[0].as_string();
  int type = script->GetScriptType();
  Rc<ManagedScript> target = scriptManager->Create(scriptManager, type);
  target->scriptParam_ = script->scriptParam_;

  int64_t res = scriptManager->LoadScript(path, target);
  return script->CreateIntValue(res);
}

gstd::value ManagedScript::Func_LoadScriptInThread(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  ManagedScript *script = (ManagedScript *)machine->data;
  auto scriptManager = script->scriptManager_;

  String path = argv[0].as_string();
  int type = script->GetScriptType();
  Rc<ManagedScript> target = scriptManager->Create(scriptManager, type);
  target->scriptParam_ = script->scriptParam_;

  int64_t res = scriptManager->LoadScriptInThread(path, target);
  return script->CreateIntValue(res);
}

gstd::value ManagedScript::Func_UnloadScript(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  ManagedScript *script = (ManagedScript *)machine->data;
  auto scriptManager = script->scriptManager_;

  int64_t idScript = argv[0].as_int();
  scriptManager->UnloadScript(idScript);

  return value();
}

gstd::value
ManagedScript::Func_UnloadScriptFromCache(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  ManagedScript *script = (ManagedScript *)machine->data;

  auto cache = script->GetScriptEngineCache();
  cache->RemoveCache(argv[0].as_string());

  return value();
}

gstd::value ManagedScript::Func_StartScript(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  ManagedScript *script = (ManagedScript *)machine->data;
  auto scriptManager = script->scriptManager_;

  bool bUnload = true;
  if (argc == 2) bUnload = argv[1].as_boolean();

  int64_t idScript = argv[0].as_int();
  scriptManager->StartScript(idScript, bUnload);

  return value();
}

gstd::value ManagedScript::Func_CloseScript(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  ManagedScript *script = (ManagedScript *)machine->data;
  auto scriptManager = script->scriptManager_;

  int64_t idScript = argv[0].as_int();
  scriptManager->CloseScript(idScript);
  return value();
}

gstd::value ManagedScript::Func_IsCloseScript(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  ManagedScript *script = (ManagedScript *)machine->data;
  auto scriptManager = script->scriptManager_;

  int64_t idScript = argv[0].as_int();
  bool res = scriptManager->IsCloseScript(idScript);

  return script->CreateBooleanValue(res);
}

gstd::value ManagedScript::Func_GetOwnScriptID(gstd::script_machine *machine, int argc, const gstd::value *argv) {
  ManagedScript *script = (ManagedScript *)machine->data;
  int64_t res = script->GetScriptID();
  return script->CreateIntValue(res);
}

gstd::value ManagedScript::Func_GetEventType(script_machine *machine, int argc, const value *argv) {
  ManagedScript *script = (ManagedScript *)machine->data;
  int res = script->typeEvent_;
  return script->CreateIntValue(res);
}

gstd::value ManagedScript::Func_GetEventArgument(script_machine *machine, int argc, const value *argv) {
  ManagedScript *script = (ManagedScript *)machine->data;
  int index = argv[0].as_int();
  if (index < 0 || index >= script->listValueEventSize_) {
    script->RaiseError(
      std::format("Invalid event argument index: {}. [max={}]", index, script->listValueEventSize_)
    );
  }
  return script->listValueEvent_[index];
}

gstd::value ManagedScript::Func_GetEventArgumentCount(script_machine *machine, int argc, const value *argv) {
  ManagedScript *script = (ManagedScript *)machine->data;
  return script->CreateIntValue(script->listValueEventSize_);
}

gstd::value ManagedScript::Func_SetScriptArgument(script_machine *machine, int argc, const value *argv) {
  ManagedScript *script = (ManagedScript *)machine->data;
  auto scriptManager = script->scriptManager_;

  int64_t idScript = argv[0].as_int();
  Rc<ManagedScript> target = scriptManager->GetScript(idScript, true, true);
  if (target) {
    int index = argv[1].as_int();
    target->SetArgumentValue(argv[2], index);
  }
  return value();
}

gstd::value ManagedScript::Func_GetScriptResult(script_machine *machine, int argc, const value *argv) {
  ManagedScript *script = (ManagedScript *)machine->data;
  auto scriptManager = script->scriptManager_;

  int64_t idScript = argv[0].as_int();
  gstd::value res = scriptManager->GetScriptResult(idScript);
  return res;
}

gstd::value ManagedScript::Func_SetAutoDeleteObject(script_machine *machine, int argc, const value *argv) {
  ManagedScript *script = (ManagedScript *)machine->data;
  script->SetAutoDeleteObject(argv[0].as_boolean());
  return value();
}

gstd::value ManagedScript::Func_GetAllObjectIdInScript(script_machine *machine, int argc, const value *argv) {
  ManagedScript *script = (ManagedScript *)machine->data;
  int64_t idScript = script->idScript_;
  if (argc == 1) idScript = argv[0].as_int();

  Vec<int> res = script->GetObjectManager()->GetObjectByScriptID(idScript);

  return script->CreateIntArrayValue(res);
}

gstd::value ManagedScript::Func_GetAllObjectIdInPool(script_machine *machine, int argc, const value *argv) {
  ManagedScript *script = (ManagedScript *)machine->data;

  Vec<int> res = script->GetObjectManager()->GetValidObjectIdentifier();

  return script->CreateIntArrayValue(res);
}

gstd::value ManagedScript::Func_NotifyEvent(script_machine *machine, int argc, const value *argv) {
  ManagedScript *script = (ManagedScript *)machine->data;
  script->CheckRunInMainThread();
  auto scriptManager = script->scriptManager_;

  gstd::value res;

  int64_t idScript = argv[0].as_int();
  Rc<ManagedScript> target = scriptManager->GetScript(idScript, false, true);
  if (target) {
    //(script id, event type, ...)
    int type = argv[1].as_int();
    res = target->RequestEvent(type, (const value *)(argv + 2), argc - 2);
  }

  return res;
}

gstd::value ManagedScript::Func_NotifyEventOwn(script_machine *machine, int argc, const value *argv) {
  ManagedScript *script = (ManagedScript *)machine->data;
  script->CheckRunInMainThread();

  //(event type, ...)
  int type = argv[0].as_int();
  return script->RequestEvent(type, (const value *)(argv + 1), argc - 1);
}

gstd::value ManagedScript::Func_NotifyEventAll(script_machine *machine, int argc, const value *argv) {
  ManagedScript *script = (ManagedScript *)machine->data;
  script->CheckRunInMainThread();

  //(event type, ...)
  int type = argv[0].as_int();
  script->scriptManager_->RequestEventAll(type, (const value *)(argv + 1), argc - 1);

  return value();
}

gstd::value ManagedScript::Func_PauseScript(script_machine *machine, int argc, const value *argv) {
  ManagedScript *script = (ManagedScript *)machine->data;
  script->CheckRunInMainThread();

  auto scriptManager = script->scriptManager_;

  int64_t idScript = argv[0].as_int();
  bool state = argv[1].as_boolean();
  if (idScript == script->GetScriptID()) script->RaiseError("A script is not allowed to pause itself.");

  Rc<ManagedScript> target = scriptManager->GetScript(idScript, false, true);
  if (target) target->bPaused_ = state;

  return value();
}

gstd::value ManagedScript::Func_GetScriptStatus(script_machine *machine, int argc, const value *argv) {
  ManagedScript *script = (ManagedScript *)machine->data;
  auto scriptManager = script->scriptManager_;

  int res = STATUS_INVALID;
  int64_t idScript = argv[0].as_int();

  Rc<ManagedScript> pScript = scriptManager->GetScript(idScript, true, true);
  if (pScript) {
    if (pScript->bEndScript_)
      res = STATUS_CLOSING;
    else if (pScript->bRunning_)
      res = pScript->bPaused_ ? STATUS_PAUSED : STATUS_RUNNING;
    else if (pScript->bBeginLoad_)
      res = pScript->bLoad_ ? STATUS_LOADED : STATUS_LOADING;
  }

  return CreateIntValue(res);
}
