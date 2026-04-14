#pragma once

#include "../../GcLib/pch.h"

#include "Common.hpp"
#include "GcLibImpl.hpp"

class ScriptSelectSceneMenuItem;
class ScriptSelectModel;
//*******************************************************************
// ScriptSelectScene
//*******************************************************************
class ScriptSelectScene : public TaskBase, public MenuTask {
public:
  enum {
    TASK_PRI_WORK = 5,
    TASK_PRI_RENDER = 5,
  };
  enum {
    TYPE_SINGLE,
    TYPE_PLURAL,
    TYPE_STAGE,
    TYPE_PACKAGE,
    TYPE_DIR,
    TYPE_ALL,
  };
  enum {
    COUNT_MENU_TEXT = 10,
  };
  class Sort;

private:
  shared_ptr<ScriptSelectModel> model_;
  shared_ptr<Sprite2D> spriteBack_;
  shared_ptr<Sprite2D> spriteImage_;
  Vec<shared_ptr<DxTextRenderObject>> objMenuText_;
  int frameSelect_;

  virtual void _ChangePage();

public:
  ScriptSelectScene();
  ~ScriptSelectScene();

  virtual void Work();
  virtual void Render();
  virtual void Clear();

  int GetType();
  void SetModel(shared_ptr<ScriptSelectModel> model);
  void ClearModel();
  void AddMenuItem(const std::list<shared_ptr<ScriptSelectSceneMenuItem>> &listItem);
};

class ScriptSelectSceneMenuItem : public MenuItem {
  friend ScriptSelectScene;

public:
  enum {
    TYPE_SINGLE,
    TYPE_PLURAL,
    TYPE_STAGE,
    TYPE_PACKAGE,
    TYPE_DIR,
  };

private:
  int type_;
  String path_;
  Rc<ScriptInformation> info_;

  ScriptSelectScene *_GetScriptSelectScene() { return (ScriptSelectScene *)menu_; }

public:
  ScriptSelectSceneMenuItem(int type, const String &path, Rc<ScriptInformation> info);
  ~ScriptSelectSceneMenuItem();

  int GetType() { return type_; }
  String &GetPath() { return path_; }
  Rc<ScriptInformation> GetScriptInformation() { return info_; }
};

class ScriptSelectScene::Sort {
public:
  static bool Compare(MenuItem *lf, MenuItem *rf) {
    auto lp = dcast(ScriptSelectSceneMenuItem *, lf);
    auto rp = dcast(ScriptSelectSceneMenuItem *, rf);

    if (lp->GetType() == ScriptSelectSceneMenuItem::TYPE_DIR && rp->GetType() != ScriptSelectSceneMenuItem::TYPE_DIR)
      return TRUE;
    if (lp->GetType() != ScriptSelectSceneMenuItem::TYPE_DIR && rp->GetType() == ScriptSelectSceneMenuItem::TYPE_DIR)
      return FALSE;

    int res =
        ::CompareStringW(LOCALE_SYSTEM_DEFAULT, NORM_IGNORECASE, lp->GetPath().c_str(), -1, rp->GetPath().c_str(), -1);
    return res == CSTR_LESS_THAN;
  }
};

//*******************************************************************
// ScriptSelectModel
//*******************************************************************
class ScriptSelectModel {
  friend ScriptSelectScene;

protected:
  bool bCreated_;
  ScriptSelectScene *scene_;

public:
  ScriptSelectModel();
  virtual ~ScriptSelectModel();

  virtual void CreateMenuItem() = 0;
  bool IsCreated() { return bCreated_; }
};

class ScriptSelectFileModel : public ScriptSelectModel, public Thread {
public:
  enum {
    TYPE_SINGLE = ScriptSelectScene::TYPE_SINGLE,
    TYPE_PLURAL = ScriptSelectScene::TYPE_PLURAL,
    TYPE_STAGE = ScriptSelectScene::TYPE_STAGE,
    TYPE_PACKAGE = ScriptSelectScene::TYPE_PACKAGE,
    TYPE_DIR = ScriptSelectScene::TYPE_DIR,
    TYPE_ALL = ScriptSelectScene::TYPE_ALL,
  };

protected:
  int type_;
  String dir_;
  String pathWait_;

  uint64_t timeLastUpdate_;

  std::list<shared_ptr<ScriptSelectSceneMenuItem>> listItem_;

  virtual void _Run();
  virtual void _SearchScript(const String &dir);
  void _CreateMenuItem(const String &path);
  bool _IsValidScriptInformation(Rc<ScriptInformation> info);
  int _ConvertTypeInfoToItem(int typeInfo);

public:
  ScriptSelectFileModel(int type, const String &dir);
  virtual ~ScriptSelectFileModel();

  virtual void CreateMenuItem();

  int GetType() { return type_; }
  String &GetDirectory() { return dir_; }

  String &GetWaitPath() { return pathWait_; }
  void SetWaitPath(const String &path) { pathWait_ = path; }
};

//*******************************************************************
// PlayTypeSelectScene
//*******************************************************************
class PlayTypeSelectScene : public TaskBase, public MenuTask {
public:
  enum {
    TASK_PRI_WORK = 6,
    TASK_PRI_RENDER = 6,
  };

private:
  Rc<ScriptInformation> info_;
  Rc<ReplayInformationManager> replayInfoManager_;

public:
  PlayTypeSelectScene(Rc<ScriptInformation> info);

  void Work();
  void Render();
};
class PlayTypeSelectMenuItem : public TextLightUpMenuItem {
  shared_ptr<DxTextRenderObject> objText_;
  POINT pos_;

  PlayTypeSelectScene *_GetTitleScene() { return (PlayTypeSelectScene *)menu_; }

public:
  PlayTypeSelectMenuItem(const String &text, int x, int y);
  virtual ~PlayTypeSelectMenuItem();

  void Work();
  void Render();
};

//*******************************************************************
// PlayerSelectScene
//*******************************************************************
class PlayerSelectScene : public TaskBase, public MenuTask {
public:
  enum {
    TASK_PRI_WORK = 7,
    TASK_PRI_RENDER = 7,
  };

private:
  shared_ptr<Sprite2D> spriteBack_;
  shared_ptr<Sprite2D> spriteImage_;
  Rc<ScriptInformation> info_;
  Vec<Rc<ScriptInformation>> listPlayer_;
  int frameSelect_;

  virtual void _ChangePage() { frameSelect_ = 0; };

public:
  PlayerSelectScene(Rc<ScriptInformation> info);

  void Work();
  void Render();
};
class PlayerSelectMenuItem : public TextLightUpMenuItem {
  Rc<ScriptInformation> info_;

  PlayerSelectScene *_GetTitleScene() { return (PlayerSelectScene *)menu_; }

public:
  PlayerSelectMenuItem(Rc<ScriptInformation> info);
  virtual ~PlayerSelectMenuItem();

  void Work();
  void Render();

  Rc<ScriptInformation> GetScriptInformation() { return info_; }
};