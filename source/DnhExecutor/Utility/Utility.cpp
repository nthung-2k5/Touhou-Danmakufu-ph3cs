#include "Utility.hpp"

using namespace danmakufu;

//*******************************************************************
// Encoding
//*******************************************************************

// Calculates how many UTF-8 bytes are needed for a given codepoint
static size_t utf8BytesNeeded(const uint32_t cp) {
  if (cp <= 0x7F) return 1;
  if (cp <= 0x7FF) return 2;
  if (cp <= 0xFFFF) return 3;
  return 4;
}

// Appends a Unicode codepoint to a UTF-8 String
static void appendUtf8(String &str, const uint32_t cp) {
  if (cp <= 0x7F) {
    str.push_back(static_cast<char>(cp));
  } else if (cp <= 0x7FF) {
    str.push_back(static_cast<char>(0xC0 | cp >> 6));
    str.push_back(static_cast<char>(0x80 | cp & 0x3F));
  } else if (cp <= 0xFFFF) {
    str.push_back(static_cast<char>(0xE0 | cp >> 12));
    str.push_back(static_cast<char>(0x80 | cp >> 6 & 0x3F));
    str.push_back(static_cast<char>(0x80 | cp & 0x3F));
  } else {
    str.push_back(static_cast<char>(0xF0 | cp >> 18));
    str.push_back(static_cast<char>(0x80 | cp >> 12 & 0x3F));
    str.push_back(static_cast<char>(0x80 | cp >> 6 & 0x3F));
    str.push_back(static_cast<char>(0x80 | cp & 0x3F));
  }
}

// Decodes one codepoint from a UTF-8 string_view, advancing the index
static uint32_t nextUtf8(const Str text, size_t &i) {
  if (i >= text.size()) return 0xFFFD;
  const byte b0 = text[i++];
  uint32_t cp = 0xFFFD;
  if (b0 < 0x80) {
    cp = b0;
  } else if ((b0 & 0xE0) == 0xC0 && i < text.size()) {
    const byte b1 = text[i++];
    if ((b1 & 0xC0) == 0x80)
      cp = (b0 & 0x1F) << 6 | b1 & 0x3F;
    else
      --i;
  } else if ((b0 & 0xF0) == 0xE0 && i + 1 < text.size()) {
    const byte b1 = text[i++];
    const byte b2 = text[i++];
    if ((b1 & 0xC0) == 0x80 && (b2 & 0xC0) == 0x80)
      cp = (b0 & 0x0F) << 12 | (b1 & 0x3F) << 6 | b2 & 0x3F;
    else
      i -= 2;
  } else if ((b0 & 0xF8) == 0xF0 && i + 2 < text.size()) {
    const byte b1 = text[i++];
    const byte b2 = text[i++];
    const byte b3 = text[i++];
    if ((b1 & 0xC0) == 0x80 && (b2 & 0xC0) == 0x80 && (b3 & 0xC0) == 0x80)
      cp = (b0 & 0x07) << 18 | (b1 & 0x3F) << 12 | (b2 & 0x3F) << 6 | b3 & 0x3F;
    else
      i -= 3;
  }
  if (cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF)) cp = 0xFFFD;
  return cp;
}

//*******************************************************************
// StringUtils
//*******************************************************************
#define CRET(x)                                                                                                        \
  res = x;                                                                                                             \
  break;

Vec<byte> Encoding::convert(const Encoding &srcEncoding, const Encoding &dstEncoding, const ReadOnlySpan<byte> bytes) {
  const String decoded = srcEncoding.getString(bytes);
  return dstEncoding.getBytes(decoded);
}

size_t ASCIIEncoding::getByteCount(const Str text) const {
  size_t count = 0;
  size_t i = 0;
  while (i < text.size()) {
    nextUtf8(text, i);
    count++; // 1 codepoint = 1 ASCII byte
  }
  return count;
}

Vec<byte> ASCIIEncoding::getBytes(const Str text) const {
  Vec<byte> result;
  result.reserve(getByteCount(text));
  size_t i = 0;
  while (i < text.size()) {
    const uint32_t cp = nextUtf8(text, i);
    result.push_back(cp < 128 ? static_cast<byte>(cp) : '?');
  }
  return result;
}

size_t ASCIIEncoding::getCharCount(const ReadOnlySpan<byte> bytes) const {
  return bytes.size(); // 1 ASCII byte maps to exactly 1 UTF-8 byte
}

String ASCIIEncoding::getString(const ReadOnlySpan<byte> bytes) const {
  String result;
  result.reserve(bytes.size());
  for (const byte b : bytes) {
    result.push_back(b < 128 ? static_cast<char>(b) : '?');
  }
  return result;
}

size_t UTF8Encoding::getByteCount(const Str text) const {
  size_t count = 0;
  size_t i = 0;
  while (i < text.size()) {
    const uint32_t cp = nextUtf8(text, i);
    count += utf8BytesNeeded(cp);
  }
  return count;
}

Vec<byte> UTF8Encoding::getBytes(const Str text) const {
  Vec<byte> result;
  result.reserve(getByteCount(text));
  size_t i = 0;
  while (i < text.size()) {
    if (const uint32_t cp = nextUtf8(text, i); cp <= 0x7F) {
      result.push_back(static_cast<byte>(cp));
    } else if (cp <= 0x7FF) {
      result.push_back(static_cast<byte>(0xC0 | cp >> 6));
      result.push_back(static_cast<byte>(0x80 | cp & 0x3F));
    } else if (cp <= 0xFFFF) {
      result.push_back(static_cast<byte>(0xE0 | cp >> 12));
      result.push_back(static_cast<byte>(0x80 | cp >> 6 & 0x3F));
      result.push_back(static_cast<byte>(0x80 | cp & 0x3F));
    } else {
      result.push_back(static_cast<byte>(0xF0 | cp >> 18));
      result.push_back(static_cast<byte>(0x80 | cp >> 12 & 0x3F));
      result.push_back(static_cast<byte>(0x80 | cp >> 6 & 0x3F));
      result.push_back(static_cast<byte>(0x80 | cp & 0x3F));
    }
  }
  return result;
}

size_t UTF8Encoding::getCharCount(const ReadOnlySpan<byte> bytes) const {
  // How many UTF-8 bytes will the final String need?
  // We do a dry run to replace malformed byte sequences.
  size_t charCount = 0;
  const Str view(reinterpret_cast<const char *>(bytes.data()), bytes.size());
  size_t i = 0;
  while (i < view.size()) {
    const uint32_t cp = nextUtf8(view, i);
    charCount += utf8BytesNeeded(cp);
  }
  return charCount;
}

String UTF8Encoding::getString(const ReadOnlySpan<byte> bytes) const {
  String result;
  result.reserve(getCharCount(bytes));
  const Str view(reinterpret_cast<const char *>(bytes.data()), bytes.size());
  size_t i = 0;
  while (i < view.size()) {
    const uint32_t cp = nextUtf8(view, i);
    appendUtf8(result, cp);
  }
  return result;
}

size_t UnicodeEncoding::getByteCount(const Str text) const {
  size_t count = 0;
  size_t i = 0;
  while (i < text.size()) {
    const uint32_t cp = nextUtf8(text, i);
    count += cp >= 0x10000 ? 4 : 2; // Surrogate pair = 4 bytes, BMP = 2 bytes
  }
  return count;
}

Vec<byte> UnicodeEncoding::getBytes(const Str text) const {
  Vec<byte> result;
  result.reserve(getByteCount(text));
  size_t i = 0;
  while (i < text.size()) {
    uint32_t cp = nextUtf8(text, i);
    uint16_t c1;
    uint16_t c2 = 0;
    bool hasSurrogate = false;

    if (cp >= 0x10000) {
      cp -= 0x10000;
      c1 = static_cast<uint16_t>(0xD800 + (cp >> 10));
      c2 = static_cast<uint16_t>(0xDC00 + (cp & 0x3FF));
      hasSurrogate = true;
    } else {
      c1 = static_cast<uint16_t>(cp);
    }

    auto appendU16 = [&](const uint16_t val) {
      if (mIsBigEndian) {
        result.push_back(static_cast<byte>(val >> 8));
        result.push_back(static_cast<byte>(val & 0xFF));
      } else {
        result.push_back(static_cast<byte>(val & 0xFF));
        result.push_back(static_cast<byte>(val >> 8));
      }
    };

    appendU16(c1);
    if (hasSurrogate) appendU16(c2);
  }
  return result;
}

size_t UnicodeEncoding::getCharCount(const ReadOnlySpan<byte> bytes) const {
  size_t charCount = 0;
  size_t i = 0;
  while (i + 1 < bytes.size()) {
    uint32_t cp = mIsBigEndian ? bytes[i] << 8 | bytes[i + 1] : bytes[i + 1] << 8 | bytes[i];
    i += 2;
    if (cp >= 0xD800 && cp <= 0xDBFF && i + 1 < bytes.size()) {
      if (const uint32_t c2 = mIsBigEndian ? bytes[i] << 8 | bytes[i + 1] : bytes[i + 1] << 8 | bytes[i];
          c2 >= 0xDC00 && c2 <= 0xDFFF) {
        cp = 0x10000 + ((cp - 0xD800) << 10 | c2 - 0xDC00);
        i += 2;
      } else {
        cp = 0xFFFD;
      }
    } else if (cp >= 0xDC00 && cp <= 0xDFFF) {
      cp = 0xFFFD;
    }

    charCount += utf8BytesNeeded(cp);
  }
  return charCount;
}

String UnicodeEncoding::getString(const ReadOnlySpan<byte> bytes) const {
  String result;
  result.reserve(getCharCount(bytes));
  size_t i = 0;
  while (i + 1 < bytes.size()) {
    uint32_t cp = mIsBigEndian ? bytes[i] << 8 | bytes[i + 1] : bytes[i + 1] << 8 | bytes[i];
    i += 2;
    if (cp >= 0xD800 && cp <= 0xDBFF && i + 1 < bytes.size()) {
      const uint32_t c2 = mIsBigEndian ? bytes[i] << 8 | bytes[i + 1] : bytes[i + 1] << 8 | bytes[i];
      if (c2 >= 0xDC00 && c2 <= 0xDFFF) {
        cp = 0x10000 + ((cp - 0xD800) << 10 | c2 - 0xDC00);
        i += 2;
      } else {
        cp = 0xFFFD;
      }
    } else if (cp >= 0xDC00 && cp <= 0xDFFF) {
      cp = 0xFFFD;
    }

    appendUtf8(result, cp);
  }
  return result;
}

size_t UTF32Encoding::getByteCount(const Str text) const {
  size_t count = 0;
  size_t i = 0;
  while (i < text.size()) {
    nextUtf8(text, i);
    count += 4;
  }
  return count;
}

Vec<byte> UTF32Encoding::getBytes(const Str text) const {
  Vec<byte> result;
  result.reserve(getByteCount(text));
  size_t i = 0;
  while (i < text.size()) {
    const uint32_t cp = nextUtf8(text, i);

    if (mIsBigEndian) {
      result.push_back(static_cast<byte>(cp >> 24 & 0xFF));
      result.push_back(static_cast<byte>(cp >> 16 & 0xFF));
      result.push_back(static_cast<byte>(cp >> 8 & 0xFF));
      result.push_back(static_cast<byte>(cp & 0xFF));
    } else {
      result.push_back(static_cast<byte>(cp & 0xFF));
      result.push_back(static_cast<byte>(cp >> 8 & 0xFF));
      result.push_back(static_cast<byte>(cp >> 16 & 0xFF));
      result.push_back(static_cast<byte>(cp >> 24 & 0xFF));
    }
  }
  return result;
}

size_t UTF32Encoding::getCharCount(const ReadOnlySpan<byte> bytes) const {
  size_t charCount = 0;
  for (size_t i = 0; i + 3 < bytes.size(); i += 4) {
    uint32_t cp = mIsBigEndian ? static_cast<uint32_t>(bytes[i]) << 24 | static_cast<uint32_t>(bytes[i + 1]) << 16 |
                                   static_cast<uint32_t>(bytes[i + 2]) << 8 | bytes[i + 3]
                               : static_cast<uint32_t>(bytes[i + 3]) << 24 | static_cast<uint32_t>(bytes[i + 2]) << 16 |
                                   static_cast<uint32_t>(bytes[i + 1]) << 8 | bytes[i];

    if (cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF)) cp = 0xFFFD;
    charCount += utf8BytesNeeded(cp);
  }
  return charCount;
}

String UTF32Encoding::getString(const ReadOnlySpan<byte> bytes) const {
  String result;
  result.reserve(getCharCount(bytes));
  for (size_t i = 0; i + 3 < bytes.size(); i += 4) {
    uint32_t cp = mIsBigEndian ? static_cast<uint32_t>(bytes[i]) << 24 | static_cast<uint32_t>(bytes[i + 1]) << 16 |
                                   static_cast<uint32_t>(bytes[i + 2]) << 8 | bytes[i + 3]
                               : static_cast<uint32_t>(bytes[i + 3]) << 24 | static_cast<uint32_t>(bytes[i + 2]) << 16 |
                                   static_cast<uint32_t>(bytes[i + 1]) << 8 | bytes[i];

    if (cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF)) cp = 0xFFFD;
    appendUtf8(result, cp);
  }
  return result;
}

ParseResult StringUtils::parseEscapeSequence(const Str sv) {
  if (sv.empty()) return { .value='\0', .remaining=sv };

  // If not an escape sequence, return the char and move forward 1
  if (const char first = sv.at(0); first != '\\' || sv.size() < 2) {
    return { .value=first, .remaining=sv.substr(1) };
  }

  // We have an escape sequence
  const char lead = sv.at(1);
  const Str rest = sv.substr(2);

  switch (lead) {
  case '\"': return { .value='\"', .remaining=rest };
  case '\'': return { .value='\'', .remaining=rest };
  case '\\': return { .value='\\', .remaining=rest };
  case 'f':  return { .value='\f', .remaining=rest };
  case 'n':  return { .value='\n', .remaining=rest };
  case 'r':  return { .value='\r', .remaining=rest };
  case 't':  return { .value='\t', .remaining=rest };
  case 'v':  return { .value='\v', .remaining=rest };
  case '0':  return { .value='\0', .remaining=rest };
  case 'x': {
    // Use std::from_chars for fast, non-allocating conversion
    unsigned int hex_val = 0;
    if (auto [ptr, ec] = std::from_chars(rest.data(), rest.data() + rest.size(), hex_val, 16); ec == std::errc{}) {
      // Update remaining view based on how many characters from_chars consumed
      const size_t consumed = ptr - rest.data();
      return { .value=static_cast<char>(hex_val), .remaining=rest.substr(consumed) };
    }
    return { .value='x', .remaining=rest }; // Fallback if \x is followed by non-hex
  }
  default: return { .value=lead, .remaining=rest };
  }
}

#undef CRET

String StringUtils::parseStringWithEscape(Str str) {
  String res;
  res.reserve(str.size()); // Avoid multiple reallocations

  while (!str.empty()) {
    auto [ch, remaining] = parseEscapeSequence(str);
    res += ch;
    str = remaining;
  }
  return res;
}

String StringUtils::join(Str separator, const ReadOnlySpan<Str> values) {
  return values | views::join_with(separator) | ranges::to<String>();
}

String StringUtils::join(char separator, const ReadOnlySpan<Str> values) {
  return values | views::join_with(separator) | ranges::to<String>();
}

String StringUtils::replace(Str input, const Str oldValue, const Str newValue) {
  if (oldValue.empty()) return String(input);
  String result;
  size_t lastPos = 0;
  size_t findPos = 0;
  while ((findPos = input.find(oldValue, lastPos)) != Str::npos) {
    result.append(input.substr(lastPos, findPos - lastPos)).append(newValue);
    lastPos = findPos + oldValue.size();
  }
  return result.append(input.substr(lastPos));
}

String StringUtils::replace(const Str input, const char oldChar, const char newChar) {
  String result(input);
  ranges::replace(result, oldChar, newChar);
  return result;
}

Vec<String> StringUtils::split(Str input, char separator, const StringSplitOptions options) {
  auto parts = input | views::split(separator) | views::transform([](auto &&r) { return String(Str(r)); });

  if (options == StringSplitOptions::RemoveEmptyEntries) {
    return parts | views::filter([](const String &s) { return !s.empty(); }) | ranges::to<Vec<String>>();
  }
  return parts | ranges::to<Vec<String>>();
}

Vec<String> StringUtils::split(Str input, Str separator, const StringSplitOptions options) {
  auto parts = input | views::split(separator) | views::transform([](auto &&r) { return String(Str(r)); });

  if (options == StringSplitOptions::RemoveEmptyEntries) {
    return parts | views::filter([](const String &s) { return !s.empty(); }) | ranges::to<Vec<String>>();
  }
  return parts | ranges::to<Vec<String>>();
}

String StringUtils::trimStart(Str input) {
  const auto start = ranges::find_if_not(input, [](const unsigned char c) { return std::isspace(c); });
  return String(input.substr(std::distance(input.begin(), start)));
}

String StringUtils::trimStart(const Str input, const char trimChar) {
  const size_t start = input.find_first_not_of(trimChar);
  return start == Str::npos ? "" : String(input.substr(start));
}

String StringUtils::trimEnd(Str input) {
  const char *end = ranges::find_if_not(input | views::reverse, [](const unsigned char c) {
                      return std::isspace(c);
                    }).base();
  return {input.begin(), end};
}

String StringUtils::trimEnd(const Str input, const char trimChar) {
  const size_t end = input.find_last_not_of(trimChar);
  return end == Str::npos ? "" : String(input.substr(0, end + 1));
}

String StringUtils::toUpper(Str input) {
  return input | views::transform([](const unsigned char c) { return static_cast<char>(std::toupper(c)); }) |
         ranges::to<String>();
}

String StringUtils::toLower(Str input) {
  return input | views::transform([](const unsigned char c) { return static_cast<char>(std::tolower(c)); }) |
         ranges::to<String>();
}

//*******************************************************************
// ErrorUtility
//*******************************************************************
String ErrorUtility::GetLastErrorMessage(DWORD error) {
  LPVOID lpMsgBuf;
  ::FormatMessage(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
                  NULL,
                  error,
                  MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT), // 既定の言語
                  (LPTSTR)&lpMsgBuf,
                  0,
                  NULL);
  String res = static_cast<wchar_t *>(lpMsgBuf);
  ::LocalFree(lpMsgBuf);
  return res;
}

String ErrorUtility::GetErrorMessage(const int type) {
  String res = "Unknown error";
  if (type == ERROR_FILE_NOTFOUND)
    res = "Cannot open file";
  else if (type == ERROR_PARSE)
    res = "Parse failed";
  else if (type == ERROR_END_OF_FILE)
    res = "End of file error";
  else if (type == ERROR_OUTOFRANGE_INDEX)
    res = "Invalid index";
  return res;
}

String ErrorUtility::GetFileNotFoundErrorMessage(const String &path, const bool bErrorExtended) {
  String res = GetErrorMessage(ERROR_FILE_NOTFOUND);
  res += StringUtils::Format(" \"%s\"", path.c_str());
  if (bErrorExtended) {
    // auto sysErr = std::system_error(errno, std::system_category());
    // res += StringUtils::FormatToWide("\r\n  System: %s (code=%d)", sysErr.code().message(), sysErr.code().value());
    res += StringUtils::Format("\r\n    System: %s", File::GetLastError().c_str());
  }
  return res;
}

String ErrorUtility::GetParseErrorMessage(const String &path, int line, const String &what) {
  String res = GetErrorMessage(ERROR_PARSE);
  res += StringUtils::Format(" path[%s] line[%d] msg[%s]", path.c_str(), line, what.c_str());
  return res;
}

//*******************************************************************
// PathProperty
//*******************************************************************
String PathProperty::GetFileDirectory(const String &path) {
#ifdef __L_STD_FILESYSTEM
  path_t p(path);
  p = p.parent_path();
  return p.wstring() + L'/';
#else
  wchar_t pDrive[_MAX_PATH];
  wchar_t pDir[_MAX_PATH];
  _wsplitpath_s(path.c_str(), pDrive, _MAX_PATH, pDir, _MAX_PATH, nullptr, 0, nullptr, 0);
  return String(pDrive) + String(pDir);
#endif
}

String PathProperty::GetDirectoryName(const String &path) {
  // Returns the name of the topmost directory.
#ifdef __L_STD_FILESYSTEM
  String dirChain = ReplaceYenToSlash(path_t(path).parent_path());
  Vec<String> listDir = StringUtils::Split(dirChain, "/");
  return listDir.back();
#else
  String dir = GetFileDirectory(path);
  dir = StringUtils::ReplaceAll(dir, "\\", "/");
  Vec<String> strs = StringUtils::Split(dir, "/");
  return strs[strs.size() - 1];
#endif
}

String PathProperty::GetFileName(const String &path) {
#ifdef __L_STD_FILESYSTEM
  path_t p(path);
  return p.filename();
#else
  wchar_t pFileName[_MAX_PATH];
  wchar_t pExt[_MAX_PATH];
  _wsplitpath_s(path.c_str(), nullptr, 0, nullptr, 0, pFileName, _MAX_PATH, pExt, _MAX_PATH);
  return String(pFileName) + String(pExt);
#endif
}

String PathProperty::GetDriveName(const String &path) {
#ifdef __L_STD_FILESYSTEM
  path_t p(path);
  return (p.root_name() / p.root_directory());
#else
  wchar_t pDrive[_MAX_PATH];
  _wsplitpath_s(path.c_str(), pDrive, _MAX_PATH, nullptr, 0, nullptr, 0, nullptr, 0);
  return String(pDrive);
#endif
}

String PathProperty::GetFileNameWithoutExtension(const String &path) {
#ifdef __L_STD_FILESYSTEM
  path_t p(path);
  return p.stem();
#else
  wchar_t pFileName[_MAX_PATH];
  _wsplitpath_s(path.c_str(), nullptr, 0, nullptr, 0, pFileName, _MAX_PATH, nullptr, 0);
  return String(pFileName);
#endif
}

String PathProperty::GetFileExtension(const String &path) {
#ifdef __L_STD_FILESYSTEM
  path_t p(path);
  return p.extension();
#else
  wchar_t pExt[_MAX_PATH];
  _wsplitpath_s(path.c_str(), nullptr, 0, nullptr, 0, nullptr, 0, pExt, _MAX_PATH);
  return String(pExt);
#endif
}

const String &PathProperty::GetModuleName() {
  static String moduleName;
  if (moduleName.size() == 0) {
    wchar_t modulePath[_MAX_PATH];
    ZeroMemory(modulePath, sizeof(modulePath));
    GetModuleFileName(NULL, modulePath, _MAX_PATH - 1);
    moduleName = GetFileNameWithoutExtension(String(modulePath));
  }
  return moduleName;
}

const String &PathProperty::GetModuleDirectory() {
#ifdef __L_STD_FILESYSTEM
  static String moduleDir;
  if (moduleDir.size() == 0) {
    wchar_t modulePath[_MAX_PATH];
    ZeroMemory(modulePath, sizeof(modulePath));
    GetModuleFileName(NULL, modulePath, _MAX_PATH - 1);
    moduleDir = ReplaceYenToSlash(stdfs::path(modulePath).parent_path());
    moduleDir = GetUnique(moduleDir) + "/";
  }
  return moduleDir;
#else
  wchar_t modulePath[_MAX_PATH];
  ZeroMemory(modulePath, sizeof(modulePath));
  GetModuleFileName(NULL, modulePath, _MAX_PATH - 1);
  return GetFileDirectory(String(modulePath));
#endif
}

String PathProperty::GetDirectoryWithoutModuleDirectory(const String &path) {
  String res = GetFileDirectory(path);
  const String &dirModule = GetModuleDirectory();
  if (res.find(dirModule) != String::npos) {
    res = res.substr(dirModule.size());
  }
  return res;
}

String PathProperty::GetPathWithoutModuleDirectory(const String &path) {
  const String &dirModule = GetModuleDirectory();
  String res = GetUnique(path);
  if (res.find(dirModule) != String::npos) {
    res = res.substr(dirModule.size());
  }
  return res;
}

String PathProperty::ReduceModuleDirectory(const String &path, String rep) {
  const String &dirModule = GetModuleDirectory();
  String res = GetUnique(path);
  if (res.find(dirModule) != String::npos) {
    res = res.substr(dirModule.size());
    res = rep + res;
  }
  return res;
}

String PathProperty::GetRelativeDirectory(const String &from, const String &to) {
#ifdef __L_STD_FILESYSTEM
  std::error_code err;
  path_t p = stdfs::relative(from, to, err);

  String res;
  if (err.value() != 0) res = GetFileDirectory(p);
#else
  wchar_t path[_MAX_PATH];
  BOOL b = PathRelativePathTo(path, from.c_str(), FILE_ATTRIBUTE_DIRECTORY, to.c_str(), FILE_ATTRIBUTE_DIRECTORY);

  String res;
  if (b) {
    res = GetFileDirectory(path);
  }
#endif
  return res;
}

String PathProperty::ExtendRelativeToFull(const String &dir, String path) {
  path = ReplaceYenToSlash(path);
  if (path.size() >= 2) {
    if (memcmp(&path[0], "./", sizeof(wchar_t) * 2U) == 0) {
      path = path.substr(2);
      path = dir + path;
    }
  }

  const String drive = GetDriveName(path);
  if (drive.size() == 0) {
    path = GetModuleDirectory() + path;
  }

  return path;
}

String PathProperty::ReplaceYenToSlash(const String &path) {
  return StringUtils::ReplaceAll(path, L'\\', L'/');
}

String PathProperty::AppendSlash(const String &path) {
  if (path.size() == 0 || path.back() == L'/') return path;
  return path + L'/';
}

String PathProperty::Canonicalize(const String &srcPath) {
#ifdef __L_STD_FILESYSTEM
  path_t p(srcPath);
  String res = stdfs::weakly_canonical(p);
#else
  wchar_t destPath[_MAX_PATH];
  PathCanonicalize(destPath, srcPath.c_str());
  String res(destPath);
#endif
  return res;
}

String PathProperty::MakePreferred(const String &srcPath) {
#ifdef __L_STD_FILESYSTEM
  path_t p(srcPath);
  String res = p.make_preferred();
#else
  String res = StringUtils::ReplaceAll(path, "/", "\\");
#endif
  return res;
}

String PathProperty::GetUnique(const String &srcPath) {
  const String p = Canonicalize(srcPath);
  return ReplaceYenToSlash(p);
}

//*******************************************************************
// Scanner
//*******************************************************************
Scanner::Scanner(char *str, size_t size) {
  Vec<char> buf;
  buf.resize(size);
  memcpy(&buf[0], str, size);
  buf.push_back('\0');
  this->Scanner::Scanner(buf);
}

Scanner::Scanner(const String &str) {
  Vec<char> buf;
  buf.resize(str.size() + 1);
  memcpy(&buf[0], str.c_str(), str.size() + 1);
  this->Scanner::Scanner(buf);
}

Scanner::Scanner(Vec<char> &buf) {
  bPermitSignNumber_ = true;
  buffer_ = buf;
  pointer_ = 0;
  textStartPointer_ = 0;

  bufStr_ = nullptr;

  typeEncoding_ = Encoding::Detect(buf.data(), buf.size());
  textStartPointer_ = Encoding::GetBomSize(typeEncoding_);

  buffer_.push_back(0);
  if (typeEncoding_ == Encoding::Type::UTF16LE || typeEncoding_ == Encoding::Type::UTF16BE) {
    buffer_.push_back(0);
  }

  bufStr_ = &buffer_[0];

  SetPointerBegin();
}

Scanner::~Scanner() {}

wchar_t Scanner::_CurrentChar() {
  const wchar_t wch = Encoding::BytesToWChar(&buffer_[pointer_], typeEncoding_);
  return wch;
}

wchar_t Scanner::_NextChar() {
  if (!HasNext()) {
    /*
    Logger::WriteTop("終端異常発生->");

    int size = buffer_.size() - textStartPointer_;
    String source = asString(textStartPointer_, size);
    String target = StringUtils::Format("字句解析対象 -> \r\n%s...", source.c_str());
    Logger::WriteTop(target);

    int index = 1;
    std::list<Token>::iterator itr;
    for (itr = listDebugToken_.begin(); itr != listDebugToken_.end(); itr++) {
            Token token = *itr;
            String log = StringUtils::Format("  %2d token -> type=%2d, element=%s, start=%d, end=%d",
                    index, token.type(), token.element().c_str(), token.startPointer(), token.endPointer());
            Logger::WriteTop(log);
            index++;
    }
    */

    _RaiseError("Scanner: End-of-file already reached.");
    // bufStr_ = nullptr;
    // return L'\0';
  }

  pointer_ += Encoding::GetCharSize(typeEncoding_);
  bufStr_ = &buffer_[pointer_];

  return _CurrentChar();
}

void Scanner::_SkipComment() {
  while (true) {
    const int posStart = pointer_;
    _SkipSpace();

    wchar_t ch = _CurrentChar();

    if (ch == L'/') { // Comment initial
      const int tPos = pointer_;
      ch = _NextChar();
      if (ch == L'/') { // Line comment
        while (ch != L'\r' && ch != L'\n' && HasNext())
          ch = _NextChar();
      } else if (ch == L'*') { // Block comment
        while (true) {
          ch = _NextChar();
          if (ch == L'*') {
            ch = _NextChar();
            if (ch == L'/') break;
          }
        }
        ch = _NextChar();
      } else {
        pointer_ = tPos;
        ch = L'/';
      }
    }

    // スキップも空白飛ばしも無い場合、終了
    if (posStart == pointer_) break;
  }
}

void Scanner::_SkipSpace() {
  wchar_t ch = _CurrentChar();
  while (true) {
    if (ch != L' ' && ch != L'\t') break;
    ch = _NextChar();
  }
}

Token &Scanner::Next() {
  if (!HasNext()) {
    //raiseError("Scanner::Next: End-of-file already reached.");
    token_ = Token(Token::Type::TK_EOF, "", -1, -1);
    return token_;
  }

  _SkipComment();

  wchar_t ch = _CurrentChar();

  Token::Type type = Token::Type::TK_UNKNOWN;
  const int posStart = pointer_; // Save the pointer at token begin

  switch (ch) {
  case L'\0':
    type = Token::Type::TK_EOF;
    break;
  case L',':
    _NextChar();
    type = Token::Type::TK_COMMA;
    break;
  case L'.':
    _NextChar();
    type = Token::Type::TK_PERIOD;
    break;
  case L'=':
    _NextChar();
    type = Token::Type::TK_EQUAL;
    break;
  case L'(':
    _NextChar();
    type = Token::Type::TK_OPENP;
    break;
  case L')':
    _NextChar();
    type = Token::Type::TK_CLOSEP;
    break;
  case L'[':
    _NextChar();
    type = Token::Type::TK_OPENB;
    break;
  case L']':
    _NextChar();
    type = Token::Type::TK_CLOSEB;
    break;
  case L'{':
    _NextChar();
    type = Token::Type::TK_OPENC;
    break;
  case L'}':
    _NextChar();
    type = Token::Type::TK_CLOSEC;
    break;
  case L'*':
    _NextChar();
    type = Token::Type::TK_ASTERISK;
    break;
  case L'/':
    _NextChar();
    type = Token::Type::TK_SLASH;
    break;
  case L':':
    _NextChar();
    type = Token::Type::TK_COLON;
    break;
  case L';':
    _NextChar();
    type = Token::Type::TK_SEMICOLON;
    break;
  case L'~':
    _NextChar();
    type = Token::Type::TK_TILDE;
    break;
  case L'!':
    _NextChar();
    type = Token::Type::TK_EXCLAMATION;
    break;
  case L'#':
    _NextChar();
    type = Token::Type::TK_SHARP;
    break;
  case L'|':
    _NextChar();
    type = Token::Type::TK_PIPE;
    break;
  case L'&':
    _NextChar();
    type = Token::Type::TK_AMPERSAND;
    break;
  case L'<':
    _NextChar();
    type = Token::Type::TK_LESS;
    break;
  case L'>':
    _NextChar();
    type = Token::Type::TK_GREATER;
    break;
  case L'\"':
  case L'\'': {
    const wchar_t enclosing = ch;

    ch = _NextChar();
    while (true) {
      if (ch == L'\\')
        ch = _NextChar(); // Skip escaped characters
      else if (ch == enclosing)
        break;
      ch = _NextChar();
    }
    if (ch == enclosing)
      _NextChar(); // Advance once after string end
    else {
      const String error = GetString(posStart, pointer_);
      const String log = StringUtils::Format("Scanner::Next: Unterminated string. -> %s", error.c_str());
      _RaiseError(log);
    }
    type = Token::Type::TK_STRING;
    break;
  }

  // Newlines
  case L'\r':
  case L'\n':
    // Skip other successive newlines
    while (ch == L'\r' || ch == L'\n')
      ch = _NextChar();
    type = Token::Type::TK_NEWLINE;
    break;

  case L'+':
  case L'-': {
    if (ch == L'+') {
      ch = _NextChar();
      type = Token::Type::TK_PLUS;
    } else if (ch == L'-') {
      ch = _NextChar();
      type = Token::Type::TK_MINUS;
    }
    if (!bPermitSignNumber_ || !iswdigit(ch)) break;
  }
  default: {
    if (iswdigit(ch)) {
      while (iswdigit(ch))
        ch = _NextChar();
      type = Token::Type::TK_INT;

      if (ch == L'.') {
        // Int -> Real
        ch = _NextChar();
        while (iswdigit(ch))
          ch = _NextChar();
        type = Token::Type::TK_REAL;
      }

      if (ch == L'E' || ch == L'e') {
        // Exponent format
        ch = _NextChar();
        while (iswdigit(ch) || ch == L'-')
          ch = _NextChar();
        type = Token::Type::TK_REAL;
      }
    } else if (iswalpha(ch) || ch == L'_') {
      while (iswalpha(ch) || iswdigit(ch) || ch == L'_')
        ch = _NextChar();
      type = Token::Type::TK_ID;
    } else {
      // ch = _NextChar();
      type = Token::Type::TK_UNKNOWN;
      if (Encoding::GetCharSize(typeEncoding_) == 1) {
        size_t mb_count = 0;

        // It's a multi-byte sequence
        while ((ch & 0xc0u) == 0xc0u) {
          // It's a continuation byte (fuck, is that even a word?)
          do {
            ch = _NextChar();
          } while ((ch & 0x80u) == 0x80u);
          ++mb_count;
        }

        if (mb_count > 0)
          type = Token::Type::TK_ID;
        else
          ch = _NextChar();
      } else
        ch = _NextChar();
    }

    break;
  }
  }

  {
    String wstr = Encoding::BytesToWString(&buffer_[posStart], &buffer_[pointer_], typeEncoding_);
    if (type == Token::Type::TK_STRING) wstr = StringUtils::ParseStringWithEscape(wstr);
    token_ = Token(type, wstr, posStart, pointer_);
  }

  listDebugToken_.push_back(token_);
  return token_;
}

bool Scanner::HasNext() {
  return pointer_ < buffer_.size() && _CurrentChar() != L'\0' && token_.type() != Token::Type::TK_EOF;
}

void Scanner::CheckType(Token &tok, Token::Type type) {
  if (tok.mType != type) {
    const String str = StringUtils::Format("CheckType error[%s]:", tok.mElement.c_str());
    _RaiseError(str);
  }
}

void Scanner::CheckIdentifer(Token &tok, const String &id) {
  if (tok.mType != Token::Type::TK_ID || tok.GetIdentifier() != id) {
    const String str = StringUtils::Format("CheckID error[%s]:", tok.mElement.c_str());
    _RaiseError(str);
  }
}

int Scanner::GetCurrentLine() {
  if (buffer_.size() == 0) return 0;

  int line = 1;

  char *pStr = &buffer_[0];
  const char *pEnd = &buffer_[pointer_];
  while (pStr <= pEnd) {
    if (Encoding::BytesToWChar(pStr, typeEncoding_) == L'\n') ++line;
    pStr += Encoding::GetCharSize(typeEncoding_);
  }

  return line;
}

String Scanner::GetString(int start, int end) {
  String res = Encoding::BytesToWString(&buffer_[start], &buffer_[end], typeEncoding_);
  res = StringUtils::ParseStringWithEscape(res);
  return res;
}

bool Scanner::CompareMemory(int start, int end, const char *data) {
  if (end >= buffer_.size()) return false;

  const int bufSize = end - start;
  const bool res = memcmp(&buffer_[start], data, bufSize) == 0;
  return res;
}

Vec<String> Scanner::GetArgumentList(bool bRequireEqual) {
  Vec<String> res;

  if (bRequireEqual) CheckType(Next(), Token::Type::TK_EQUAL);

  Token &tok = Next();
  String tmp = "";

  auto _AddStr = [&]() {
    tmp = StringUtils::Trim(tmp);
    if (tmp.size() > 0) res.push_back(tmp);
    tmp = "";
  };

  if (tok.type() == Token::Type::TK_OPENP) {
    while (true) {
      tok = Next();

      const Token::Type type = tok.type();
      if (type == Token::Type::TK_CLOSEP || type == Token::Type::TK_COMMA) {
        _AddStr();
        if (type == Token::Type::TK_CLOSEP) break;
      } else
        tmp += tok.element();
    }
  } else {
    tmp = tok.element();
    _AddStr();
  }

  return res;
}

// Token
const char *Token::Type_Str[] = {
  "TK_UNKNOWN", "TK_EOF",         "TK_NEWLINE", "TK_ID",       "TK_INT",   "TK_REA",    "TK_STRING",

  "TK_OPENP",   "TK_CLOSEP",      "TK_OPENB",   "TK_CLOSEB",   "TK_OPENC", "TK_CLOSEC",  "TK_SHARP",
  "TK_PIPE",    "TK_AMPERSAND",

  "TK_COMMA",   "TK_PERIOD",      "TK_EQUA",   "TK_ASTERISK", "TK_SLASH", "TK_COLON",   "TK_SEMICOLON",
  "TK_TILDE",   "TK_EXCLAMATION", "TK_PLUS",    "TK_MINUS",    "TK_LESS",  "TK_GREATER",
};

String &Token::GetIdentifier() {
  if (mType != Type::TK_ID) {
    throw Exception("Token::GetIdentifier: Incorrect token type");
  }
  return mElement;
}

String Token::asString() const {
  if (mType != Type::TK_STRING) {
    throw Exception("Token::asString: Incorrect token type");
  }
  return mElement.substr(1, mElement.size() - 2);
}

int Token::asInteger() const {
  if (mType != Type::TK_INT) {
    throw Exception("Token::GetInterger: Incorrect token type");
  }

  int value = 0;
  std::from_chars(mElement.data(), mElement.data() + mElement.size(), value);

  return value;
}

float Token::asReal() const {
  if (mType != Type::TK_REAL && mType != Type::TK_INT) {
    throw Exception("Token::asReal: Incorrect token type");
  }

  float value = 0;
  std::from_chars(mElement.data(), mElement.data() + mElement.size(), value);

  return value;
}

bool Token::asBoolean() const {
  if (mType == Type::TK_REAL || mType == Type::TK_INT) {
    return asReal() != 0;
  }

  return mElement == "true";
}

//*******************************************************************
// TextParser
//*******************************************************************
TextParser::TextParser() : scan_(Scanner("")) {}

TextParser::TextParser(const String &src) : TextParser() { source(src); }

TextParser::~TextParser() {}

TextParser::Result TextParser::parseComparison(const int pos) {
  Result res = parseSum(pos);
  while (scan_.HasNext()) {
    scan_.SetCurrentPointer(res.pos_);

    Token &tok = scan_.Next();
    Token::Type type = tok.type();
    if (type == Token::Type::TK_EXCLAMATION || type == Token::Type::TK_EQUAL) {
      // ==, !=
      const bool bNot = type == Token::Type::TK_EXCLAMATION;
      tok = scan_.Next();
      type = tok.type();
      if (type != Token::Type::TK_EQUAL) break;

      const Result tRes = parseSum(scan_.GetCurrentPointer());
      res.pos_ = tRes.pos_;
      if (res.type_ == Type::BOOLEAN && tRes.type_ == Type::BOOLEAN) {
        res.valueBoolean_ = bNot ? res.valueBoolean_ != tRes.valueBoolean_ : res.valueBoolean_ == tRes.valueBoolean_;
      } else if (res.type_ == Type::REAL && tRes.type_ == Type::REAL) {
        res.valueBoolean_ = bNot ? res.valueReal_ != tRes.valueReal_ : res.valueReal_ == tRes.valueReal_;
      } else {
        raiseError("比較できない型");
      }
      res.type_ = Type::BOOLEAN;
    } else if (type == Token::Type::TK_PIPE) {
      tok = scan_.Next();
      type = tok.type();
      if (type != Token::Type::TK_PIPE) break;
      const Result tRes = parseSum(scan_.GetCurrentPointer());
      res.pos_ = tRes.pos_;
      if (res.type_ == Type::BOOLEAN && tRes.type_ == Type::BOOLEAN) {
        res.valueBoolean_ = res.valueBoolean_ || tRes.valueBoolean_;
      } else {
        raiseError("真偽値以外での||");
      }
    } else if (type == Token::Type::TK_AMPERSAND) {
      tok = scan_.Next();
      type = tok.type();
      if (type != Token::Type::TK_AMPERSAND) break;
      const Result tRes = parseSum(scan_.GetCurrentPointer());
      res.pos_ = tRes.pos_;
      if (res.type_ == Type::BOOLEAN && tRes.type_ == Type::BOOLEAN) {
        res.valueBoolean_ = res.valueBoolean_ && tRes.valueBoolean_;
      } else {
        raiseError("真偽値以外での&&");
      }
    } else
      break;
  }
  return res;
}

TextParser::Result TextParser::parseSum(const int pos) {
  Result res = parseProduct(pos);
  while (scan_.HasNext()) {
    scan_.SetCurrentPointer(res.pos_);

    Token &tok = scan_.Next();
    const Token::Type type = tok.type();
    if (type != Token::Type::TK_PLUS && type != Token::Type::TK_MINUS) break;

    Result tRes = parseProduct(scan_.GetCurrentPointer());
    if (res.IsString() || tRes.IsString()) {
      res.type_ = Type::STRING;
      res.valueString_ = res.GetString() + tRes.GetString();
    } else {
      if (tRes.type_ == Type::BOOLEAN) raiseError("真偽値の加算減算");
      res.pos_ = tRes.pos_;
      if (type == Token::Type::TK_PLUS)
        res.valueReal_ += tRes.valueReal_;
      else if (type == Token::Type::TK_MINUS)
        res.valueReal_ -= tRes.valueReal_;
    }
  }

  return res;
}

TextParser::Result TextParser::parseProduct(const int pos) {
  Result res = parseTerm(pos);
  while (scan_.HasNext()) {
    scan_.SetCurrentPointer(res.pos_);
    Token &tok = scan_.Next();
    const Token::Type type = tok.type();
    if (type != Token::Type::TK_ASTERISK && type != Token::Type::TK_SLASH) break;

    const Result tRes = parseTerm(scan_.GetCurrentPointer());
    if (tRes.type_ == Type::BOOLEAN) raiseError("真偽値の乗算除算");

    res.type_ = tRes.type_;
    res.pos_ = tRes.pos_;
    if (type == Token::Type::TK_ASTERISK)
      res.valueReal_ *= tRes.valueReal_;
    else if (type == Token::Type::TK_SLASH)
      res.valueReal_ /= tRes.valueReal_;
  }

  return res;
}

TextParser::Result TextParser::parseTerm(const int pos) {
  scan_.SetCurrentPointer(pos);
  Result res;
  Token &tok = scan_.Next();

  bool bMinus = false;
  bool bNot = false;
  const Token::Type type = tok.type();
  if (type == Token::Type::TK_PLUS || type == Token::Type::TK_MINUS || type == Token::Type::TK_EXCLAMATION) {
    if (type == Token::Type::TK_MINUS) bMinus = true;
    if (type == Token::Type::TK_EXCLAMATION) bNot = true;
    tok = scan_.Next();
  }

  if (tok.type() == Token::Type::TK_OPENP) {
    res = parseComparison(scan_.GetCurrentPointer());
    scan_.SetCurrentPointer(res.pos_);
    tok = scan_.Next();
    if (tok.type() != Token::Type::TK_CLOSEP) raiseError(")がありません");
  } else {
    const Token::Type type = tok.type();
    if (type == Token::Type::TK_INT || type == Token::Type::TK_REAL) {
      res.valueReal_ = tok.asReal();
      res.type_ = Type::REAL;
    } else if (type == Token::Type::TK_ID) {
      const Result tRes = parseIdentifier(scan_.GetCurrentPointer());
      res = tRes;
    } else if (type == Token::Type::TK_STRING) {
      res.valueString_ = tok.asString();
      res.type_ = Type::STRING;
    } else
      raiseError(StringUtils::Format("不正なトークン:%s", tok.element().c_str()));
  }

  if (bMinus) {
    if (res.type_ != Type::REAL) raiseError("実数以外での負記号");
    res.valueReal_ = -res.valueReal_;
  }
  if (bNot) {
    if (res.type_ != Type::BOOLEAN) raiseError("真偽値以外での否定");
    res.valueBoolean_ = !res.valueBoolean_;
  }

  res.pos_ = scan_.GetCurrentPointer();

  return res;
}

TextParser::Result TextParser::parseIdentifier(int pos) {
  Result res;
  res.pos_ = scan_.GetCurrentPointer();

  Token &tok = scan_.GetToken();
  const String id = tok.element();
  if (id == "true") {
    res.type_ = Type::BOOLEAN;
    res.valueBoolean_ = true;
  } else if (id == "false") {
    res.type_ = Type::BOOLEAN;
    res.valueBoolean_ = false;
  } else {
    raiseError(StringUtils::Format("不正な識別子:%s", id.c_str()));
  }

  return res;
}

void TextParser::source(const String &source) {
  Vec<char> buf;
  buf.resize(source.size() + 1);
  memcpy(&buf[0], source.c_str(), source.size() + 1);

  scan_ = Scanner(buf);
  scan_.SetPermitSignNumber(false);
}

TextParser::Result TextParser::result() {
  scan_.SetPointerBegin();
  Result res = parseComparison(scan_.GetCurrentPointer());
  if (scan_.HasNext()) raiseError(StringUtils::Format("不正なトークン:%s", scan_.GetToken().element().c_str()));
  return res;
}

double TextParser::GetReal() {
  scan_.SetPointerBegin();
  Result res = parseSum(scan_.GetCurrentPointer());
  if (scan_.HasNext()) raiseError(StringUtils::Format("不正なトークン:%s", scan_.GetToken().element().c_str()));
  return res.GetReal();
}

//*******************************************************************
// Font
//*******************************************************************

Font::Font() { hFont_ = nullptr; }

Font::~Font() { this->Clear(); }

void Font::Clear() {
  if (hFont_) {
    ::DeleteObject(hFont_);
    hFont_ = nullptr;
    ZeroMemory(&info_, sizeof(LOGFONT));
  }
}

void Font::FCreateFont(const wchar_t *type, int size, bool bBold, bool bItalic, bool bLine) {
  ZeroMemory(&info_, sizeof(info_));

  info_.lfHeight = size;
  info_.lfWeight = bBold ? FW_BOLD : FW_NORMAL;
  info_.lfItalic = bItalic;
  info_.lfUnderline = bLine;
  // info_.lfStrikeOut = 1;
  info_.lfCharSet = DetectCharset(type);
  lstrcpy(info_.lfFaceName, type);

  this->FCreateFontIndirect(info_);
}

void Font::FCreateFontIndirect(LOGFONT &fontInfo) {
  if (hFont_) this->Clear();

  hFont_ = ::CreateFontIndirect(&fontInfo);
  info_ = fontInfo;

  HDC hDC = ::GetDC(nullptr);
  HFONT oldFont = static_cast<HFONT>(SelectObject(hDC, hFont_));

  ::GetTextMetrics(hDC, &metrics_);

  ::SelectObject(hDC, oldFont);
  ::ReleaseDC(nullptr, hDC);
}

#pragma warning(disable : 4129) // Unrecognized escape character
