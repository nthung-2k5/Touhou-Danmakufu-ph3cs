#pragma once

#include "Configuration/DnhConfiguration.hpp"

//*******************************************************************
// ScriptInformation
//*******************************************************************
class ScriptInformation {
public:
  enum {
    TYPE_UNKNOWN,
    TYPE_PLAYER,
    TYPE_SINGLE,
    TYPE_PLURAL,
    TYPE_STAGE,
    TYPE_PACKAGE,

    MAX_ID = 8,
  };

  const static String DEFAULT;
  class Sort;
  struct PlayerListSort;

public:
  int type_;
  String pathArchive_;
  String pathScript_;

  String id_;
  String title_;
  String text_;
  String pathImage_;
  String pathSystem_;
  String pathBackground_;
  Vec<String> listPlayer_;

  String replayName_;

public:
  ScriptInformation() {}

  virtual ~ScriptInformation() {}

  Vec<Rc<ScriptInformation>> CreatePlayerScriptInformationList();

public:
  static Rc<ScriptInformation> CreateScriptInformation(const String &pathScript,
                                                                    bool bNeedHeader = true);
  static Rc<ScriptInformation> CreateScriptInformation(const String &pathScript,
                                                                    const String &pathArchive,
                                                                    const String &source, bool bNeedHeader = true);

  static Vec<Rc<ScriptInformation>> CreateScriptInformationList(const String &path,
                                                                                     bool bNeedHeader = true);
  static Vec<Rc<ScriptInformation>> FindPlayerScriptInformationList(const String &dir);
  static bool IsExcludeExtension(const String &ext);

private:
  static String _GetString(Scanner &scanner);
  static Vec<String> _GetStringList(Scanner &scanner);
};

// Fuck?????
class ScriptInformation::Sort {
public:
  static bool Compare(const Rc<ScriptInformation> &lf, const Rc<ScriptInformation> &rf) {
    const String &lPath = lf->pathScript_;
    const String &rPath = lf->pathScript_;
    int res = ::CompareStringW(LOCALE_SYSTEM_DEFAULT, NORM_IGNORECASE, lPath.c_str(), -1, rPath.c_str(), -1);
    return res == CSTR_LESS_THAN;
  }
};

//*******************************************************************
// ErrorDialog
//*******************************************************************
class ErrorDialog : public ModalDialog {
protected:
  static HWND hWndParentStatic_;

  WEditBox edit_;
  WButton button_;

  virtual LRESULT _WindowProcedure(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam);

public:
  ErrorDialog(HWND hParent);

  bool ShowModal(String msg);

  static void SetParentWindowHandle(HWND hWndParent) { hWndParentStatic_ = hWndParent; }

  static void ShowErrorDialog(String msg) {
    ErrorDialog dialog(hWndParentStatic_);
    dialog.ShowModal(msg);
  }
};
