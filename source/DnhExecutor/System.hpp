#pragma once

#include "../../GcLib/pch.h"

#include "Common.hpp"
#include "GcLibImpl.hpp"

class SystemController;
class SceneManager;
class TransitionManager;
class SystemInformation;
//*******************************************************************
// SystemController
//*******************************************************************
class SystemController : public Singleton<SystemController> {
  friend Singleton<SystemController>;

private:
  Box<SceneManager> sceneManager_;
  Box<TransitionManager> transitionManager_;
  Box<SystemInformation> infoSystem_;

public:
  SystemController();
  virtual ~SystemController();

  void Reset();
  void ClearTaskWithoutSystem();

  SceneManager *GetSceneManager() { return sceneManager_.get(); }
  TransitionManager *GetTransitionManager() { return transitionManager_.get(); }
  SystemInformation *GetSystemInformation() { return infoSystem_.get(); }

  void ShowErrorDialog(const String &msg);

  void ResetWindowTitle();
};

//*******************************************************************
// SceneManager
//*******************************************************************
class SceneManager {
public:
  SceneManager();
  virtual ~SceneManager();

  void TransTitleScene();

  void TransScriptSelectScene(int type);
  void TransScriptSelectScene_All();
  void TransScriptSelectScene_Single();
  void TransScriptSelectScene_Plural();
  void TransScriptSelectScene_Stage();
  void TransScriptSelectScene_Package();
  void TransScriptSelectScene_Directory();
  void TransScriptSelectScene_Last();

  void TransStgScene(Rc<ScriptInformation> infoMain, Rc<ScriptInformation> infoPlayer,
                     Rc<ReplayInformation> infoReplay);
  void TransStgScene(Rc<ScriptInformation> infoMain, Rc<ReplayInformation> infoReplay);

  void TransPackageScene(Rc<ScriptInformation> infoMain, bool bOnlyPackage = false);
};

//*******************************************************************
// TransitionManager
//*******************************************************************
class TransitionManager {
  enum {
    TASK_PRI = 8,
  };

private:
  void _CreateCurrentSceneTexture();
  void _AddTask(shared_ptr<TransitionEffect> effect);

public:
  TransitionManager();
  virtual ~TransitionManager();

  void DoFadeOut();
};

class SystemTransitionEffectTask : public TransitionEffectTask {
public:
  void Work();
  void Render();
};

//*******************************************************************
// SystemInformation
//*******************************************************************
class SystemInformation {
  int lastTitleSelectedIndex_;
  String dirLastScriptSearch_;
  String pathLastSelectedScript_;
  int lastSelectScriptSceneType_;

  int lastPlayerSelectIndex_;
  Vec<Rc<ScriptInformation>> listLastPlayerSelect_;
  Vec<Rc<ScriptInformation>> listFreePlayer_;

  void _SearchFreePlayerScript(const String &dir);

public:
  SystemInformation();
  virtual ~SystemInformation();

  int GetLastTitleSelectedIndex() { return lastTitleSelectedIndex_; }
  void SetLastTitleSelectedIndex(int index) { lastTitleSelectedIndex_ = index; }
  String &GetLastScriptSearchDirectory() { return dirLastScriptSearch_; }
  void SetLastScriptSearchDirectory(const String &dir) { dirLastScriptSearch_ = dir; }
  String &GetLastSelectedScriptPath() { return pathLastSelectedScript_; }
  void SetLastSelectedScriptPath(const String &path) { pathLastSelectedScript_ = path; }
  int GetLastSelectScriptSceneType() { return lastSelectScriptSceneType_; }
  void SetLastSelectScriptSceneType(int type) { lastSelectScriptSceneType_ = type; }

  int GetLastSelectedPlayerIndex() { return lastPlayerSelectIndex_; }
  Vec<Rc<ScriptInformation>> &GetLastPlayerSelectedList() { return listLastPlayerSelect_; }
  void SetLastSelectedPlayerIndex(int index, Vec<Rc<ScriptInformation>> &list) {
    lastPlayerSelectIndex_ = index;
    listLastPlayerSelect_ = list;
  }

  void UpdateFreePlayerScriptInformationList();
  Vec<Rc<ScriptInformation>> &GetFreePlayerScriptInformationList() { return listFreePlayer_; }
};

//*******************************************************************
// SystemResidentTask
//*******************************************************************
class SystemResidentTask : public TaskBase {
public:
  enum {
    TASK_PRI_RENDER_FPS = 9,
  };

private:
  DxText textFps_;

public:
  SystemResidentTask();
  ~SystemResidentTask();
  void RenderFps();
};