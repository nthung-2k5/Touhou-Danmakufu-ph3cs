#include "DnhCommon.hpp"
#include "DnhGcLibImpl.hpp"

#if defined(DNH_PROJ_EXECUTOR)
//*******************************************************************
// ScriptInformation
//*******************************************************************
const String ScriptInformation::DEFAULT = "DEFAULT";

Rc<ScriptInformation> ScriptInformation::CreateScriptInformation(const String &pathScript,
                                                                              bool bNeedHeader) {
  shared_ptr<FileReader> reader = FileManager::GetBase()->GetFileReader(pathScript);
  if (reader == nullptr || !reader->Open()) {
    Logger::WriteError("CreateScriptInformation: " + ErrorUtility::GetFileNotFoundErrorMessage(pathScript, true));
    return nullptr;
  }

  String source = reader->ReadToString();

  return CreateScriptInformation(pathScript, "", source, bNeedHeader);
}

Rc<ScriptInformation> ScriptInformation::CreateScriptInformation(const String &pathScript,
                                                                              const String &pathArchive,
                                                                              const String &source,
                                                                              bool bNeedHeader) {
  Rc<ScriptInformation> res;

  Scanner scanner(source);
  Encoding::Type encoding = scanner.GetEncoding();
  try {
    struct Info {
      String idScript = "";
      String title = "";
      String text = "";
      String pathImage = "";
      String pathSystem = DEFAULT;
      String pathBackground = DEFAULT;
      Vec<String> listPlayer;
      String replayName = "";
    } info;

    bool bScript = false;
    int type = TYPE_SINGLE;
    if (!bNeedHeader) {
      type = TYPE_UNKNOWN;
      bScript = true;
    }

    while (scanner.HasNext()) {
      Token &tok = scanner.Next();
      if (tok.GetType() == Token::Type::TK_EOF)
        break;
      else if (tok.GetType() == Token::Type::TK_SHARP) {
        tok = scanner.Next();
        String element = tok.GetElement();

        bool bValidDanmakufuHeader = false;
        if (element == "TouhouDanmakufu" || element == "東方弾幕風") {
          bValidDanmakufuHeader = true;
        } else {
          int start = tok.GetStartPointer();
          int end = tok.GetEndPointer();
          if (encoding == Encoding::UTF8 || encoding == Encoding::UTF8BOM) {
            static String multiThDmfANSI = StringUtility::ConvertWideToMulti("東方弾幕風", CP_ACP);
            static String multiThDmfUTF8 = StringUtility::ConvertWideToMulti("東方弾幕風", CP_UTF8);

            // Try ANSI, then UTF-8
            bValidDanmakufuHeader = scanner.CompareMemory(start, end, multiThDmfANSI.data()) ||
                                    scanner.CompareMemory(start, end, multiThDmfUTF8.data());
          }
        }

        if (bValidDanmakufuHeader) {
          bScript = true;
          if (scanner.Next().GetType() != Token::Type::TK_OPENB) continue;
          tok = scanner.Next();
          String strType = tok.GetElement();
          if (scanner.Next().GetType() != Token::Type::TK_CLOSEB) throw gstd::wexception();

          static const HashMap<String, int> mapTypes = {
              {"Single", TYPE_SINGLE},   {"Plural", TYPE_PLURAL}, {"Stage", TYPE_STAGE},
              {"Package", TYPE_PACKAGE}, {"Player", TYPE_PLAYER},
          };
          auto itrFind = mapTypes.find(strType);
          if (itrFind != mapTypes.end())
            type = itrFind->second;
          else if (!bNeedHeader)
            throw gstd::wexception();
        } else {
#define LAMBDA_GETSTR(m) [](Info *i, Scanner &sc) { i->m = _GetString(sc); }
          // Do NOT use [&] lambdas
          static const HashMap<String, std::function<void(Info *, Scanner &)>> mapFunc = {
              {"ID", LAMBDA_GETSTR(idScript)},
              {"Title", LAMBDA_GETSTR(title)},
              {"Text", LAMBDA_GETSTR(text)},
              {"Image", LAMBDA_GETSTR(pathImage)},
              {"System", LAMBDA_GETSTR(pathSystem)},
              {"Background", LAMBDA_GETSTR(pathBackground)},
              {"Player", [](Info *i, Scanner &sc) { i->listPlayer = _GetStringList(sc); }},
              {"ReplayName", LAMBDA_GETSTR(replayName)},
          };
#undef LAMBDA_GETSTR
          auto itrFind = mapFunc.find(element);
          if (itrFind != mapFunc.end()) itrFind->second(&info, scanner);
        }
      }
    }

    if (bScript && info.title.size() > 0) {
      if (info.idScript.size() == 0) info.idScript = PathProperty::GetFileNameWithoutExtension(pathScript);

      if (info.replayName.size() == 0) info.replayName = info.idScript.substr(0, std::min(8U, info.replayName.size()));

      if (info.pathImage.size() > 2) {
        String &pathImage = info.pathImage;
        if (pathImage[0] == L'.' && (pathImage[1] == L'/' || pathImage[1] == L'\\')) {
          pathImage = pathImage.substr(2);
          pathImage = PathProperty::GetFileDirectory(pathScript) + pathImage;
        }
      }

      res.reset(new ScriptInformation());

      res->pathScript_ = pathScript;
      res->pathArchive_ = pathArchive;
      res->type_ = type;

      res->id_ = info.idScript;
      res->title_ = info.title;
      res->text_ = info.text;
      res->pathImage_ = info.pathImage;
      res->pathSystem_ = info.pathSystem;
      res->pathBackground_ = info.pathBackground;
      res->listPlayer_ = info.listPlayer;
      res->replayName_ = info.replayName;
    }
  } catch (...) {
    res = nullptr;
  }

  return res;
}

bool ScriptInformation::IsExcludeExtension(const String &ext) {
  static BTreeSet<String> setExt = {
      ".dat",

      ".ttf", ".otf",

      ".mid", ".wav",  ".mp3", ".ogg",

      ".dxt", ".bmp",  ".jpg", ".jpeg", ".tga", ".png", ".ppm", ".dib", ".hdr", ".pfm",

      ".mqo", ".elem",
  };
  return setExt.find(ext) != setExt.end();
}

String ScriptInformation::_GetString(Scanner &scanner) {
  String res = DEFAULT;
  scanner.CheckType(scanner.Next(), Token::Type::TK_OPENB);
  Token &tok = scanner.Next();
  if (tok.GetType() == Token::Type::TK_STRING) {
    res = tok.GetString();
  }
  scanner.CheckType(scanner.Next(), Token::Type::TK_CLOSEB);
  return res;
}

Vec<String> ScriptInformation::_GetStringList(Scanner &scanner) {
  Vec<String> res;

  scanner.CheckType(scanner.Next(), Token::Type::TK_OPENB);
  while (true) {
    Token &tok = scanner.Next();
    Token::Type type = tok.GetType();
    if (type == Token::Type::TK_CLOSEB)
      break;
    else if (type == Token::Type::TK_STRING) {
      String wstr = tok.GetString();
      res.push_back(wstr);
    }
  }

  return res;
}

Vec<Rc<ScriptInformation>> ScriptInformation::CreatePlayerScriptInformationList() {
  Vec<Rc<ScriptInformation>> res;

  String dirInfo = PathProperty::GetFileDirectory(pathScript_);
  for (const String &pathPlayer : listPlayer_) {
    String path = EPathProperty::ExtendRelativeToFull(dirInfo, pathPlayer);

    auto reader = FileManager::GetBase()->GetFileReader(path);
    if (reader == nullptr || !reader->Open()) {
      Logger::WriteError("CreatePlayerScriptInformationList: " +
                         ErrorUtility::GetFileNotFoundErrorMessage(path, true));
      continue;
    }

    auto source = reader->ReadToString();

    auto info = ScriptInformation::CreateScriptInformation(path, "", source);
    if (info != nullptr && info->type_ == ScriptInformation::TYPE_PLAYER) {
      res.push_back(info);
    }
  }

  return res;
}

Vec<Rc<ScriptInformation>> ScriptInformation::CreateScriptInformationList(const String &path,
                                                                                               bool bNeedHeader) {
  Vec<Rc<ScriptInformation>> res;

  File file(path);
  if (!file.Open()) return res;
  if (file.GetSize() < ArchiveFileHeader::MAGIC_LENGTH) return res;

  char header[ArchiveFileHeader::MAGIC_LENGTH]{};
  file.Read(&header, ArchiveFileHeader::MAGIC_LENGTH);

  // New format stores the magic in plaintext — no XOR decryption needed

  // Found a .dat, open it to read script files within
  if (memcmp(header, ArchiveEncryption::HEADER_ARCHIVEFILE, ArchiveFileHeader::MAGIC_LENGTH) == 0) {
    file.Close();

    ArchiveFile archive(path, 0);
    if (!archive.Open()) return res;

    for (auto &[_, entry] : archive.GetEntryMap()) {
      String ext = PathProperty::GetFileExtension(entry.path);
      if (ScriptInformation::IsExcludeExtension(ext)) continue;

      String tPath = PathProperty::GetModuleDirectory() + entry.fullPath;

      auto buffer = archive.CreateEntryBuffer(&entry);
      auto source = buffer->ReadToString();

      auto info = CreateScriptInformation(tPath, path, source, bNeedHeader);
      if (info) res.push_back(info);
    }
  } else {
    String ext = PathProperty::GetFileExtension(path);
    if (ScriptInformation::IsExcludeExtension(ext)) return res;

    file.SetFilePointerBegin();
    auto source = file.ReadToString();

    auto info = CreateScriptInformation(path, "", source, bNeedHeader);
    if (info) res.push_back(info);
  }

  return res;
}

Vec<Rc<ScriptInformation>>
ScriptInformation::FindPlayerScriptInformationList(const String &dir) {
  Vec<Rc<ScriptInformation>> res;

  if (stdfs::exists(dir) && stdfs::is_directory(dir)) {
    for (auto &itr : stdfs::directory_iterator(dir)) {
      if (itr.is_directory()) {
        String tDir = PathProperty::ReplaceYenToSlash(itr.path());
        tDir = PathProperty::AppendSlash(tDir);

        auto infoList = FindPlayerScriptInformationList(tDir);
        for (auto &info : infoList) {
          res.push_back(info);
        }
      } else {
        String tPath = PathProperty::ReplaceYenToSlash(itr.path());

        auto infoList = CreateScriptInformationList(tPath, true);
        for (auto &info : infoList) {
          if (info != nullptr && info->type_ == ScriptInformation::TYPE_PLAYER) res.push_back(info);
        }
      }
    }
  }

  return res;
}
#endif

//*******************************************************************
// ErrorDialog
//*******************************************************************
HWND ErrorDialog::hWndParentStatic_ = nullptr;

ErrorDialog::ErrorDialog(HWND hParent) { hParent_ = hParent; }

LRESULT ErrorDialog::_WindowProcedure(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
  switch (uMsg) {
  case WM_DESTROY: {
    _FinishMessageLoop();
    break;
  }
  case WM_CLOSE:
    DestroyWindow(hWnd_);
    break;
  case WM_KEYDOWN:
    if (wParam == VK_RETURN) {
      DestroyWindow(hWnd_);
    }
    break;
  case WM_COMMAND: {
    int param = wParam & 0xffff;
    if (param == button_.GetWindowId()) {
      DestroyWindow(hWnd_);
    }

    break;
  }
  case WM_SIZE: {
    RECT rect;
    ::GetClientRect(hWnd_, &rect);
    int wx = rect.left;
    int wy = rect.top;
    int wWidth = rect.right - rect.left;
    int wHeight = rect.bottom - rect.top;

    RECT rcButton = button_.GetClientRect();
    int widthButton = rcButton.right - rcButton.left;
    int heightButton = rcButton.bottom - rcButton.top;
    button_.SetBounds(wWidth / 2 - widthButton / 2, wHeight - heightButton - 8, widthButton, heightButton);

    edit_.SetBounds(wx + 8, wy + 8, wWidth - 16, wHeight - heightButton - 24);

    break;
  }
  }
  return _CallPreviousWindowProcedure(hWnd, uMsg, wParam, lParam);
}

bool ErrorDialog::ShowModal(String msg) {
  HINSTANCE hInst = ::GetModuleHandle(NULL);
  String wName = "ErrorWindow";

  WNDCLASSEX wcex;
  ZeroMemory(&wcex, sizeof(wcex));
  wcex.cbSize = sizeof(WNDCLASSEX);
  wcex.lpfnWndProc = (WNDPROC)WindowBase::_StaticWindowProcedure;
  wcex.hInstance = hInst;
  wcex.hIcon = NULL;
  wcex.hCursor = LoadCursor(NULL, IDC_ARROW);
  wcex.hbrBackground = (HBRUSH)(COLOR_WINDOW);
  wcex.lpszMenuName = NULL;
  wcex.lpszClassName = wName.c_str();
  wcex.hIconSm = NULL;
  RegisterClassEx(&wcex);

  hWnd_ = ::CreateWindow(wcex.lpszClassName, wName.c_str(), WS_OVERLAPPEDWINDOW, 0, 0, 480, 320, hParent_, (HMENU)NULL,
                         hInst, NULL);
  ::ShowWindow(hWnd_, SW_HIDE);
  this->Attach(hWnd_);

  gstd::WEditBox::Style styleEdit;
  styleEdit.SetStyle(WS_CHILD | WS_VISIBLE | ES_MULTILINE | ES_READONLY | ES_AUTOHSCROLL | ES_AUTOVSCROLL | WS_HSCROLL |
                     WS_VSCROLL);
  styleEdit.SetStyleEx(WS_EX_CLIENTEDGE);
  edit_.Create(hWnd_, styleEdit);
  edit_.SetText(msg);

  button_.Create(hWnd_);
  button_.SetText("OK");
  button_.SetBounds(0, 0, 88, 20);

  MoveWindowCenter();
  SetWindowVisible(true);
  _RunMessageLoop();
  return true;
}
