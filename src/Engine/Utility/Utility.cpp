#include "Utility/Utility.hpp"

#include "Core/Unicode.hpp"

#include <charconv>

using namespace danmakufu;

namespace {
struct SplitPath {
  Str drive;
  Str dir;
  Str name;
  Str ext;
};

// Same decomposition as the CRT's _splitpath: an optional "X:" drive, the directory up to and
// including the last separator, then the file name and the extension (from the last '.' of the
// file name). The pieces view into `path`.
SplitPath splitPath(const Str path) {
  SplitPath res;
  size_t dirStart = 0;
  if (path.size() >= 2 && path[1] == ':') {
    res.drive = path.substr(0, 2);
    dirStart = 2;
  }

  size_t nameStart = dirStart;
  if (const size_t sep = path.find_last_of("/\\"); sep != Str::npos && sep >= dirStart) nameStart = sep + 1;
  res.dir = path.substr(dirStart, nameStart - dirStart);

  const Str file = path.substr(nameStart);
  if (const size_t dot = file.rfind('.'); dot != Str::npos) {
    res.name = file.substr(0, dot);
    res.ext = file.substr(dot);
  } else {
    res.name = file;
  }
  return res;
}

struct NormalizedPath {
  String root; // "", "C:", "C:/", "/" or "//" (UNC)
  Vec<String> segments;
  bool trailingSlash{false};
};

// Lexical normalization: separators become '/', "." segments and empty segments are dropped, ".."
// folds into the previous segment (and is dropped at a root). Never touches the file system.
NormalizedPath normalizePath(const String &srcPath) {
  const String p = StringUtils::replace(srcPath, '\\', '/');

  NormalizedPath res;
  size_t pos = 0;
  if (p.size() >= 2 && p[1] == ':') {
    res.root = p.substr(0, 2);
    pos = 2;
  }
  if (pos < p.size() && p[pos] == '/') {
    if (res.root.empty() && pos + 1 < p.size() && p[pos + 1] == '/' && (pos + 2 >= p.size() || p[pos + 2] != '/')) {
      res.root = "//";
      pos += 2;
    } else {
      res.root += '/';
      ++pos;
    }
  }
  const bool rooted = !res.root.empty() && res.root.back() == '/';

  const Str rest = Str(p).substr(pos);
  for (size_t start = 0; start <= rest.size();) {
    size_t end = rest.find('/', start);
    if (end == Str::npos) end = rest.size();
    const Str seg = rest.substr(start, end - start);
    start = end + 1;

    if (seg.empty() || seg == ".") continue;
    if (seg == "..") {
      if (!res.segments.empty() && res.segments.back() != "..") {
        res.segments.pop_back();
      } else if (!rooted) {
        res.segments.emplace_back(seg);
      }
      continue;
    }
    res.segments.emplace_back(seg);
  }
  res.trailingSlash = !p.empty() && p.back() == '/' && !res.segments.empty();
  return res;
}

String toUtf8String(const path_t &path) {
  const auto u8 = path.u8string();
  return String(reinterpret_cast<const char *>(u8.data()), u8.size());
}
} // namespace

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
  if (sv.empty()) return {.value = '\0', .remaining = sv};

  // If not an escape sequence, return the char and move forward 1
  if (const char first = sv.at(0); first != '\\' || sv.size() < 2) {
    return {.value = first, .remaining = sv.substr(1)};
  }

  // We have an escape sequence
  const char lead = sv.at(1);
  const Str rest = sv.substr(2);

  switch (lead) {
  case '\"':
    return {.value = '\"', .remaining = rest};
  case '\'':
    return {.value = '\'', .remaining = rest};
  case '\\':
    return {.value = '\\', .remaining = rest};
  case 'f':
    return {.value = '\f', .remaining = rest};
  case 'n':
    return {.value = '\n', .remaining = rest};
  case 'r':
    return {.value = '\r', .remaining = rest};
  case 't':
    return {.value = '\t', .remaining = rest};
  case 'v':
    return {.value = '\v', .remaining = rest};
  case '0':
    return {.value = '\0', .remaining = rest};
  case 'x': {
    // Use std::from_chars for fast, non-allocating conversion
    unsigned int hex_val = 0;
    if (auto [ptr, ec] = std::from_chars(rest.data(), rest.data() + rest.size(), hex_val, 16); ec == std::errc{}) {
      // Update remaining view based on how many characters from_chars consumed
      const size_t consumed = ptr - rest.data();
      return {.value = static_cast<char>(hex_val), .remaining = rest.substr(consumed)};
    }
    return {.value = 'x', .remaining = rest}; // Fallback if \x is followed by non-hex
  }
  default:
    return {.value = lead, .remaining = rest};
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
  const size_t last = input.find_last_not_of(" \t\n\v\f\r"); // the characters std::isspace() accepts in the C locale
  return String(input.substr(0, last == Str::npos ? 0 : last + 1));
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
String ErrorUtility::GetLastErrorMessage() { return GetLastErrorMessage(static_cast<uint32_t>(errno)); }

String ErrorUtility::GetLastErrorMessage(const uint32_t error) {
  return std::generic_category().message(static_cast<int>(error));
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
  res += std::format(" \"{}\"", path);
  if (bErrorExtended) {
    // auto sysErr = std::system_error(errno, std::system_category());
    // res += std::format("\r\n  System: {} (code={})", sysErr.code().message(), sysErr.code().value());
    res += std::format("\r\n    System: {}", GetLastErrorMessage());
  }
  return res;
}

String ErrorUtility::GetParseErrorMessage(const String &path, int line, const String &what) {
  String res = GetErrorMessage(ERROR_PARSE);
  res += std::format(" path[{}] line[{}] msg[{}]", path, line, what);
  return res;
}

//*******************************************************************
// PathProperty
//*******************************************************************
String PathProperty::GetFileDirectory(const String &path) {
  const auto [drive, dir, name, ext] = splitPath(path);
  return String(drive) + String(dir);
}

String PathProperty::GetFileName(const String &path) {
  const auto [drive, dir, name, ext] = splitPath(path);
  return String(name) + String(ext);
}

String PathProperty::GetFileExtension(const String &path) { return String(splitPath(path).ext); }

// The executable's directory, with a trailing separator.
const String &PathProperty::GetModuleDirectory() {
  static const String moduleDir =
    toUtf8String(Path::getExecutableDirectory()) + static_cast<char>(path_t::preferred_separator);
  return moduleDir;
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

String PathProperty::ReplaceYenToSlash(const String &path) { return StringUtils::replace(path, '\\', '/'); }

// Lexically normalized, with backslash separators (what shlwapi's PathCanonicalize produced).
String PathProperty::Canonicalize(const String &srcPath) {
  const NormalizedPath n = normalizePath(srcPath);

  String res = n.root;
  for (size_t i = 0; i < n.segments.size(); ++i) {
    if (i > 0) res += '/';
    res += n.segments[i];
  }
  if (n.trailingSlash) res += '/';
  return StringUtils::replace(res, '/', '\\');
}

String PathProperty::GetUnique(const String &srcPath) {
  const String p = Canonicalize(srcPath);
  return ReplaceYenToSlash(p);
}

String PathProperty::ResolveFrom(const String &file, const String &path) {
  // Only the start counts: "./" is also inside every "../" further on, which GetUnique takes care of
  const bool relativeToFile = path.starts_with("./") || path.starts_with("../");
  return GetUnique(relativeToFile ? GetFileDirectory(file) + path : path);
}

#pragma warning(disable : 4129) // Unrecognized escape character
