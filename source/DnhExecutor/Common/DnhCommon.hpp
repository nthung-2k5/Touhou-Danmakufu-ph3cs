#pragma once

#include "Configuration/DnhConfiguration.hpp"

#include "../Utility/Utility.hpp"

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
  static Rc<ScriptInformation> CreateScriptInformation(const String &pathScript, bool bNeedHeader = true);
  static Rc<ScriptInformation> CreateScriptInformation(
    const String &pathScript, const String &pathArchive, const String &source, bool bNeedHeader = true
  );

  static Vec<Rc<ScriptInformation>> CreateScriptInformationList(const String &path, bool bNeedHeader = true);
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
    const String &rPath = rf->pathScript_;
    return _stricmp(lPath.c_str(), rPath.c_str()) < 0;
  }
};

//*******************************************************************
// ErrorDialog
//	The old implementation was a hand-rolled Win32 modal dialog (ModalDialog base + WEditBox/
//	WButton child controls) - none of those types exist post-SDL3-migration. A blocking message
//	box is all this ever needed to do (show the user a fatal error, wait for acknowledgement), so
//	this now just calls SDL_ShowSimpleMessageBox.
//*******************************************************************
class ErrorDialog {
public:
  static void ShowErrorDialog(const String &msg);
};
