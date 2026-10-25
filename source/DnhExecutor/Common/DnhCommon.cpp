#include "DnhCommon.hpp"
#include "DnhGcLibImpl.hpp"
#include <Archive/ArchiveFile.hpp>
#include <fstream>

#include "../File/FileManager.hpp"
#include "Core/Log.hpp"

using namespace danmakufu;

namespace {
// FileManager::GetBase()->GetFileReader(path)->ReadToString() was the old blocking file-read API
// - the new danmakufu::FileManager::getFileStream() returns a Stream instead, so this reads the
// whole thing into a string the same way Mesh::Loader/Texture::Loader already read a whole
// stream into a Vec<byte> (Graphics/Mesh.cpp).
String ReadWholeStreamAsString(Stream &stream) {
  Vec<byte> buffer(stream.length());
  stream.read(buffer);
  return String(reinterpret_cast<const char *>(buffer.data()), buffer.size());
}
} // namespace

//*******************************************************************
// ScriptInformation
//*******************************************************************
const String ScriptInformation::DEFAULT = "DEFAULT";

Rc<ScriptInformation> ScriptInformation::CreateScriptInformation(const String &pathScript, bool bNeedHeader) {
  Rc<Stream> stream = FileManager::instance().getFileStream(pathScript);
  if (!stream) {
    DNH_LOG_ERROR("CreateScriptInformation: {}", ErrorUtility::GetFileNotFoundErrorMessage(pathScript, true));
    return nullptr;
  }

  String source = ReadWholeStreamAsString(*stream);

  return CreateScriptInformation(pathScript, "", source, bNeedHeader);
}

Rc<ScriptInformation> ScriptInformation::CreateScriptInformation(
  const String &pathScript, const String &pathArchive, const String &source, bool bNeedHeader
) {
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
      if (tok.type() == Token::Type::TK_EOF)
        break;
      else if (tok.type() == Token::Type::TK_SHARP) {
        tok = scanner.Next();
        String element = tok.element();

        bool bValidDanmakufuHeader = false;
        if (element == "TouhouDanmakufu" || element == "東方弾幕風") {
          bValidDanmakufuHeader = true;
        } else {
          int start = tok.startPointer();
          int end = tok.endPointer();
          if (encoding == Encoding::Type::UTF8 || encoding == Encoding::Type::UTF8BOM) {
            // String is UTF-8 natively in this engine now, so the UTF-8 variant is just the literal
            // itself; the legacy ANSI variant is the Shift-JIS (CP932) encoding of the same word.
            static const String multiThDmfANSI = "\x93\x8c\x95\xfb\x92\x65\x96\x8b\x95\x97";
            static String multiThDmfUTF8 = "東方弾幕風";

            // Try ANSI, then UTF-8
            bValidDanmakufuHeader = scanner.CompareMemory(start, end, multiThDmfANSI.data()) ||
                                    scanner.CompareMemory(start, end, multiThDmfUTF8.data());
          }
        }

        if (bValidDanmakufuHeader) {
          bScript = true;
          if (scanner.Next().type() != Token::Type::TK_OPENB) continue;
          tok = scanner.Next();
          String strType = tok.element();
          if (scanner.Next().type() != Token::Type::TK_CLOSEB) throw Exception("Expected ')' after script type.");

          static const HashMap<String, int> mapTypes = {
            {"Single", TYPE_SINGLE},
            {"Plural", TYPE_PLURAL},
            {"Stage", TYPE_STAGE},
            {"Package", TYPE_PACKAGE},
            {"Player", TYPE_PLAYER},
          };
          auto itrFind = mapTypes.find(strType);
          if (itrFind != mapTypes.end())
            type = itrFind->second;
          else if (!bNeedHeader)
            throw Exception("Unrecognized script type.");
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

      if (info.replayName.size() == 0) info.replayName = info.idScript.substr(0, std::min<size_t>(8U, info.replayName.size()));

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
  if (tok.type() == Token::Type::TK_STRING) {
    res = tok.asString();
  }
  scanner.CheckType(scanner.Next(), Token::Type::TK_CLOSEB);
  return res;
}

Vec<String> ScriptInformation::_GetStringList(Scanner &scanner) {
  Vec<String> res;

  scanner.CheckType(scanner.Next(), Token::Type::TK_OPENB);
  while (true) {
    Token &tok = scanner.Next();
    Token::Type type = tok.type();
    if (type == Token::Type::TK_CLOSEB)
      break;
    else if (type == Token::Type::TK_STRING) {
      String wstr = tok.asString();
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

    Rc<Stream> stream = FileManager::instance().getFileStream(path);
    if (!stream) {
      DNH_LOG_ERROR("CreatePlayerScriptInformationList: {}", ErrorUtility::GetFileNotFoundErrorMessage(path, true));
      continue;
    }

    String source = ReadWholeStreamAsString(*stream);

    auto info = ScriptInformation::CreateScriptInformation(path, "", source);
    if (info != nullptr && info->type_ == ScriptInformation::TYPE_PLAYER) {
      res.push_back(info);
    }
  }

  return res;
}

Vec<Rc<ScriptInformation>> ScriptInformation::CreateScriptInformationList(const String &path, bool bNeedHeader) {
  Vec<Rc<ScriptInformation>> res;

  constexpr size_t MAGIC_LENGTH = ArchiveFileHeader::MAGIC_LENGTH;

  std::ifstream file(path, std::ios::binary);
  if (!file) return res;

  char header[MAGIC_LENGTH]{};
  file.read(header, MAGIC_LENGTH);
  const bool bIsArchive = file.gcount() == static_cast<std::streamsize>(MAGIC_LENGTH) &&
                          memcmp(header, ArchiveEncryption::HEADER_ARCHIVEFILE.data(), MAGIC_LENGTH) == 0;

  // Found a .dat, open it to read script files within
  if (bIsArchive) {
    file.close();

    auto archiveResult = ArchiveFile::open(path);
    if (!archiveResult) return res;
    auto &archive = *archiveResult;

    for (auto &[_, entry] : archive.getEntryMap()) {
      String ext = PathProperty::GetFileExtension(entry.path);
      if (ScriptInformation::IsExcludeExtension(ext)) continue;

      String tPath = PathProperty::GetModuleDirectory() + entry.fullPath;

      auto buffer = archive.entryBuffer(entry);
      String source = ReadWholeStreamAsString(*buffer);

      auto info = CreateScriptInformation(tPath, path, source, bNeedHeader);
      if (info) res.push_back(info);
    }
  } else {
    String ext = PathProperty::GetFileExtension(path);
    if (ScriptInformation::IsExcludeExtension(ext)) return res;

    file.clear();
    file.seekg(0);
    String source{std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};

    auto info = CreateScriptInformation(path, "", source, bNeedHeader);
    if (info) res.push_back(info);
  }

  return res;
}

Vec<Rc<ScriptInformation>> ScriptInformation::FindPlayerScriptInformationList(const String &dir) {
  Vec<Rc<ScriptInformation>> res;

  if (fs::exists(dir) && fs::is_directory(dir)) {
    for (auto &itr : fs::directory_iterator(dir)) {
      if (itr.is_directory()) {
        String tDir = PathProperty::ReplaceYenToSlash(itr.path().generic_string());
        tDir = PathProperty::AppendSlash(tDir);

        auto infoList = FindPlayerScriptInformationList(tDir);
        for (auto &info : infoList) {
          res.push_back(info);
        }
      } else {
        String tPath = PathProperty::ReplaceYenToSlash(itr.path().generic_string());

        auto infoList = CreateScriptInformationList(tPath, true);
        for (auto &info : infoList) {
          if (info != nullptr && info->type_ == ScriptInformation::TYPE_PLAYER) res.push_back(info);
        }
      }
    }
  }

  return res;
}

//*******************************************************************
// ErrorDialog
//*******************************************************************
void ErrorDialog::ShowErrorDialog(const String &msg) {
  SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Error", msg.c_str(), nullptr);
}
