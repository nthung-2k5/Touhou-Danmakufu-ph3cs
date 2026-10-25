#pragma once

#include "../../Utility/Utility.hpp"

namespace gstd {
class TaskBase;
class TaskFunction;
class TaskManager;

enum {
  TASK_FREE_ID = 0xffffffff,
  TASK_GROUP_FREE_ID = 0xffffffff,
};

//****************************************************************************
// TaskFunction
//****************************************************************************
class TaskFunction : public IStringInfo {
  friend TaskManager;

protected:
  Rc<TaskBase> task_;
  int id_;
  bool bEnable_;
  int delay_;

public:
  TaskFunction() : task_(nullptr), id_(TASK_FREE_ID), bEnable_(true), delay_(0) {}

  virtual ~TaskFunction() {}

  virtual void Call() = 0;

  Rc<TaskBase> GetTask() { return task_; }

  int GetID() { return id_; }

  bool IsEnable() { return bEnable_; }

  int GetDelay() { return delay_; }

  void SetDelay(int delay) { delay_ = delay; }

  bool IsDelay() { return delay_ > 0; }

  String infoAsString() override;
};

template <class T> class TTaskFunction : public TaskFunction {
public:
  typedef void (T::*Function)();

protected:
  Function pFunc;

public:
  TTaskFunction(Rc<T> task, Function func) {
    task_ = task;
    pFunc = func;
  }

  virtual void Call() {
    if (task_) ((T *)task_.get()->*pFunc)();
  }

  static Rc<TaskFunction> Create(Rc<TaskBase> task, Function func) {
    Rc<TaskFunction> dTask = std::dynamic_pointer_cast<TaskFunction>(task);
    return Rc<TTaskFunction<T>>::Create(dTask, func);
  }

  static Rc<TaskFunction> Create(Rc<T> task, Function func) {
    return Rc<TTaskFunction<T>>(new TTaskFunction<T>(task, func));
  }
};

//****************************************************************************
// TaskBase
//****************************************************************************
class TaskBase : public IStringInfo {
  friend TaskManager;

protected:
  int64_t indexTask_;
  int idTask_;
  int idTaskGroup_;

public:
  TaskBase();
  virtual ~TaskBase();

  int GetTaskID() { return idTask_; }

  int64_t GetTaskIndex() { return indexTask_; }
};

//****************************************************************************
// TaskManager
//****************************************************************************
class TaskManager : public TaskBase {
public:
  typedef BTreeMap<int, Vec<std::list<Rc<TaskFunction>>>> function_map;

protected:
  static Mutex lockStatic_;

  std::list<Rc<TaskBase>> listTask_;
  function_map mapFunc_;     // Map of <division, vector<priority, functions>>
  int64_t indexTaskManager_; // Unique ID for created tasks

  uint64_t timeSpentLastCall_;

  void _CheckInvalidFunctionDivision(int divFunc);

public:
  TaskManager();
  virtual ~TaskManager();

  void ArrangeTask(); // Erase finished tasks

  void Clear();
  void ClearTask();

  Rc<TaskBase> GetTask(int idTask);
  Rc<TaskBase> GetTask(const std::type_info &info);

  std::list<Rc<TaskBase>> &GetTaskList() { return listTask_; }

  void AddTask(Rc<TaskBase> task);
  void RemoveTask(TaskBase *task);
  void RemoveTask(int idTask);
  void RemoveTaskGroup(int idGroup);
  void RemoveTask(const std::type_info &info);
  void RemoveTaskWithoutTypeInfo(BTreeSet<const std::type_info *> listInfo);

  void InitializeFunctionDivision(int divFunc, int maxPri);
  void CallFunction(int divFunc);
  void AddFunction(int divFunc, Rc<TaskFunction> func, int pri, int idFunc = TASK_FREE_ID);
  void RemoveFunction(TaskBase *task);
  void RemoveFunction(TaskBase *task, int divFunc, int idFunc);
  void RemoveFunction(const std::type_info &info);

  function_map GetFunctionMap() { return mapFunc_; }

  void SetFunctionEnable(bool bEnable);
  void SetFunctionEnable(bool bEnable, int divFunc);
  void SetFunctionEnable(bool bEnable, int idTask, int divFunc);
  void SetFunctionEnable(bool bEnable, int idTask, int divFunc, int idFunc);
  void SetFunctionEnable(bool bEnable, TaskBase *task, int divFunc);
  void SetFunctionEnable(bool bEnable, TaskBase *task, int divFunc, int idFunc);
  void SetFunctionEnable(bool bEnable, const std::type_info &info, int divFunc);

  Mutex &GetStaticLock() { return lockStatic_; }

  uint32_t GetTimeSpentOnLastFuncCall() { return timeSpentLastCall_; }
};

// TaskInfoPanel (a debug panel for inspecting running tasks) is gone - same failure shape as
// every other *InfoPanel this session (StgControlScript.cpp's ScriptInfoPanel, StgCommonData.cpp's
// ScriptCommonDataInfoPanel): its base class ILoggerPanel is declared nowhere in the repo. Its own
// body was already mostly commented out (WSplitter/WTreeView/WListView, none of which exist), and
// TaskManager's own use of it (panelInfo_/SetInfoPanel) was already dead (set to nullptr and never
// read except in a commented-out line) - deleted outright, same as its siblings.

//****************************************************************************
// WorkRenderTaskManager
//	Manages update and render loops
//****************************************************************************
class WorkRenderTaskManager : public TaskManager {
  enum {
    DIV_FUNC_WORK,
    DIV_FUNC_RENDER,
  };

public:
  WorkRenderTaskManager();
  ~WorkRenderTaskManager();

  virtual void InitializeFunctionDivision(int maxPriWork, int maxPriRender);

  void CallWorkFunction();
  void AddWorkFunction(Rc<TaskFunction> func, int pri, int idFunc = TASK_FREE_ID);
  void RemoveWorkFunction(TaskBase *task, int idFunc);
  void SetWorkFunctionEnable(bool bEnable);
  void SetWorkFunctionEnable(bool bEnable, int idTask);
  void SetWorkFunctionEnable(bool bEnable, int idTask, int idFunc);
  void SetWorkFunctionEnable(bool bEnable, TaskBase *task);
  void SetWorkFunctionEnable(bool bEnable, TaskBase *task, int idFunc);
  void SetWorkFunctionEnable(bool bEnable, const std::type_info &info);

  void CallRenderFunction();
  void AddRenderFunction(Rc<TaskFunction> func, int pri, int idFunc = TASK_FREE_ID);
  void RemoveRenderFunction(TaskBase *task, int idFunc);
  void SetRenderFunctionEnable(bool bEnable);
  void SetRenderFunctionEnable(bool bEnable, int idTask);
  void SetRenderFunctionEnable(bool bEnable, int idTask, int idFunc);
  void SetRenderFunctionEnable(bool bEnable, TaskBase *task);
  void SetRenderFunctionEnable(bool bEnable, TaskBase *task, int idFunc);
  void SetRenderFunctionEnable(bool bEnable, const std::type_info &info);
};
} // namespace gstd