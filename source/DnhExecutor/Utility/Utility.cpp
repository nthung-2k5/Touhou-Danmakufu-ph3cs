#include "Utility.hpp"

#include "Core/Unicode.hpp"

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

bool equalsIgnoreCase(const Str a, const Str b) {
  return ranges::equal(a, b, [](const unsigned char x, const unsigned char y) {
    return std::tolower(x) == std::tolower(y);
  });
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

namespace {
bool StartsWithBom(const byte *data, const size_t dataSize, const VLArray<byte> &bom) {
  if (bom.empty() || dataSize < bom.size()) return false;
  return std::equal(bom.begin(), bom.end(), data);
}
} // namespace

Encoding::Type Encoding::Detect(const char *data, const size_t dataSize) {
  const auto *bytes = reinterpret_cast<const byte *>(data);

  if (StartsWithBom(bytes, dataSize, Encodings::utf8().getPreamble())) return Type::UTF8BOM;
  if (StartsWithBom(bytes, dataSize, Encodings::unicode().getPreamble())) return Type::UTF16LE;
  if (StartsWithBom(bytes, dataSize, Encodings::bigEndianUnicode().getPreamble())) return Type::UTF16BE;

  // No recognized BOM - assume UTF-8 (this engine's own native String encoding; plain ASCII is a
  // valid subset), matching the old detector's own fallback.
  return Type::UTF8;
}

size_t Encoding::GetBomSize(const Type encoding) {
  switch (encoding) {
  case Type::UTF8BOM:
    return Encodings::utf8().getPreamble().size();
  case Type::UTF16LE:
    return Encodings::unicode().getPreamble().size();
  case Type::UTF16BE:
    return Encodings::bigEndianUnicode().getPreamble().size();
  case Type::UTF8:
  case Type::UNKNOWN:
  default:
    return 0;
  }
}

size_t Encoding::GetBomSize(const char *data, const size_t dataSize) { return GetBomSize(Detect(data, dataSize)); }

size_t Encoding::GetCharSize(const Type encoding) {
  switch (encoding) {
  case Type::UTF16LE:
  case Type::UTF16BE:
    return 2;
  case Type::UTF8:
  case Type::UTF8BOM:
  case Type::UNKNOWN:
  default:
    return 1;
  }
}

wchar_t Encoding::BytesToWChar(const char *ptr, const Type encoding) {
  const auto *bytes = reinterpret_cast<const byte *>(ptr);
  switch (encoding) {
  case Type::UTF16LE:
    return static_cast<wchar_t>(bytes[0] | (bytes[1] << 8));
  case Type::UTF16BE:
    return static_cast<wchar_t>((bytes[0] << 8) | bytes[1]);
  case Type::UTF8:
  case Type::UTF8BOM:
  case Type::UNKNOWN:
  default:
    return static_cast<wchar_t>(static_cast<unsigned char>(bytes[0]));
  }
}

String Encoding::BytesToWString(const char *start, const char *end, const Type encoding) {
  const auto size = static_cast<size_t>(end - start);
  switch (encoding) {
  case Type::UTF16LE:
  case Type::UTF16BE: {
    Vec<wchar_t> wide(size / 2);
    for (size_t i = 0; i < wide.size(); ++i) {
      wide[i] = BytesToWChar(start + i * 2, encoding);
    }
    String result = Unicode::toUtf8(std::wstring_view(wide.data(), wide.size()));
    return result;
  }
  case Type::UTF8:
  case Type::UTF8BOM:
  case Type::UNKNOWN:
  default:
    return String(start, size);
  }
}

String Encoding::BytesToWString(const char *start, const size_t length, const Type encoding) {
  return BytesToWString(start, start + length, encoding);
}

String Encoding::WStringRepresentation(const Type encoding) {
  switch (encoding) {
  case Type::UTF8:
    return "UTF-8";
  case Type::UTF8BOM:
    return "UTF-8 (BOM)";
  case Type::UTF16LE:
    return "UTF-16 LE";
  case Type::UTF16BE:
    return "UTF-16 BE";
  case Type::UNKNOWN:
  default:
    return "Unknown";
  }
}

const byte *Encoding::GetBom(const Type encoding) {
  // Cached rather than returning Encodings::*().getPreamble().data() directly - getPreamble()
  // returns its VLArray<byte> by value, so a pointer into that temporary would dangle immediately.
  static const VLArray<byte> utf8Bom = Encodings::utf8().getPreamble();
  static const VLArray<byte> utf16LeBom = Encodings::unicode().getPreamble();
  static const VLArray<byte> utf16BeBom = Encodings::bigEndianUnicode().getPreamble();

  switch (encoding) {
  case Type::UTF8BOM:
    return utf8Bom.data();
  case Type::UTF16LE:
    return utf16LeBom.data();
  case Type::UTF16BE:
    return utf16BeBom.data();
  case Type::UTF8:
  case Type::UNKNOWN:
  default:
    return nullptr;
  }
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
// LocalDateTime
//*******************************************************************
LocalDateTime LocalDateTime::now() {
  SDL_Time ticks = 0;
  SDL_DateTime dt{};
  SDL_GetCurrentTime(&ticks);
  SDL_TimeToDateTime(ticks, &dt, true);
  return {
    static_cast<uint16_t>(dt.year),
    static_cast<uint16_t>(dt.month),
    static_cast<uint16_t>(dt.day_of_week),
    static_cast<uint16_t>(dt.day),
    static_cast<uint16_t>(dt.hour),
    static_cast<uint16_t>(dt.minute),
    static_cast<uint16_t>(dt.second),
    static_cast<uint16_t>(dt.nanosecond / 1'000'000),
  };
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

String PathProperty::GetDirectoryName(const String &path) {
  // Returns the name of the topmost directory.
  String dir = GetFileDirectory(path);
  dir = StringUtils::replace(dir, "\\", "/");
  Vec<String> strs = StringUtils::split(dir, '/');
  return strs[strs.size() - 1];
}

String PathProperty::GetFileName(const String &path) {
  const auto [drive, dir, name, ext] = splitPath(path);
  return String(name) + String(ext);
}

String PathProperty::GetDriveName(const String &path) { return String(splitPath(path).drive); }

String PathProperty::GetFileNameWithoutExtension(const String &path) { return String(splitPath(path).name); }

String PathProperty::GetFileExtension(const String &path) { return String(splitPath(path).ext); }

const String &PathProperty::GetModuleName() {
  static const String moduleName = toUtf8String(Path::getExecutablePath().stem());
  return moduleName;
}

// The executable's directory, with a trailing separator.
const String &PathProperty::GetModuleDirectory() {
  static const String moduleDir =
    toUtf8String(Path::getExecutableDirectory()) + static_cast<char>(path_t::preferred_separator);
  return moduleDir;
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

// Relative path from the directory `from` to `to`, reduced to its directory part. Empty if the two
// live under different roots (drives).
String PathProperty::GetRelativeDirectory(const String &from, const String &to) {
  const NormalizedPath f = normalizePath(from);
  const NormalizedPath t = normalizePath(to);
  if (!equalsIgnoreCase(f.root, t.root)) return {};

  size_t common = 0;
  while (common < f.segments.size() && common < t.segments.size() &&
         equalsIgnoreCase(f.segments[common], t.segments[common])) {
    ++common;
  }

  String rel;
  for (size_t i = common; i < f.segments.size(); ++i) rel += "../";
  for (size_t i = common; i < t.segments.size(); ++i) {
    rel += t.segments[i];
    if (i + 1 < t.segments.size()) rel += '/';
  }
  return GetFileDirectory(rel);
}

String PathProperty::ExtendRelativeToFull(const String &dir, String path) {
  path = ReplaceYenToSlash(path);
  if (path.size() >= 2) {
    if (memcmp(&path[0], "./", 2U) == 0) {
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

String PathProperty::ReplaceYenToSlash(const String &path) { return StringUtils::replace(path, '\\', '/'); }

String PathProperty::AppendSlash(const String &path) {
  if (path.size() == 0 || path.back() == '/') return path;
  return path + '/';
}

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

String PathProperty::MakePreferred(const String &srcPath) { return StringUtils::replace(srcPath, "/", "\\"); }

String PathProperty::GetUnique(const String &srcPath) {
  const String p = Canonicalize(srcPath);
  return ReplaceYenToSlash(p);
}

//*******************************************************************
// Scanner
//*******************************************************************
namespace {
// `this->Scanner::Scanner(buf)` (the old shape of these two constructors) doesn't actually
// delegate in C++ - it constructs and immediately discards an unnamed temporary, leaving `this`
// never actually initialized by the real constructor body below. Real delegation has to happen
// through the member-initializer list, which needs the buffer built as a single expression.
Vec<char> BuildScannerBuffer(const char *str, const size_t size) {
  Vec<char> buf;
  buf.resize(size);
  memcpy(&buf[0], str, size);
  buf.push_back('\0');
  return buf;
}

Vec<char> BuildScannerBuffer(const String &str) {
  Vec<char> buf;
  buf.resize(str.size() + 1);
  memcpy(&buf[0], str.c_str(), str.size() + 1);
  return buf;
}
} // namespace

Scanner::Scanner(char *str, size_t size) : Scanner(BuildScannerBuffer(str, size)) {}

Scanner::Scanner(const String &str) : Scanner(BuildScannerBuffer(str)) {}

Scanner::Scanner(const Vec<char> &buf) {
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
    // raiseError("Scanner::Next: End-of-file already reached.");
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
      const String log = std::format("Scanner::Next: Unterminated string. -> {}", error);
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
    if (type == Token::Type::TK_STRING) wstr = StringUtils::parseStringWithEscape(wstr);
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
    const String str = std::format("CheckType error[{}]:", tok.mElement);
    _RaiseError(str);
  }
}

void Scanner::CheckIdentifer(Token &tok, const String &id) {
  if (tok.mType != Token::Type::TK_ID || tok.GetIdentifier() != id) {
    const String str = std::format("CheckID error[{}]:", tok.mElement);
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
  res = StringUtils::parseStringWithEscape(res);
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
    tmp = StringUtils::trim(tmp);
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
  "TK_UNKNOWN", "TK_EOF",         "TK_NEWLINE", "TK_ID",       "TK_INT",   "TK_REA",     "TK_STRING",

  "TK_OPENP",   "TK_CLOSEP",      "TK_OPENB",   "TK_CLOSEB",   "TK_OPENC", "TK_CLOSEC",  "TK_SHARP",
  "TK_PIPE",    "TK_AMPERSAND",

  "TK_COMMA",   "TK_PERIOD",      "TK_EQUA",    "TK_ASTERISK", "TK_SLASH", "TK_COLON",   "TK_SEMICOLON",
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
// TextParser::TextParser() : scan_(Scanner("")) {}
//
// TextParser::TextParser(const String &src) : TextParser() { source(src); }
//
// TextParser::~TextParser() {}
//
// TextParser::Result TextParser::parseComparison(const int pos) {
//   Result res = parseSum(pos);
//   while (scan_.HasNext()) {
//     scan_.SetCurrentPointer(res.pos_);
//
//     Token &tok = scan_.Next();
//     Token::Type type = tok.type();
//     if (type == Token::Type::TK_EXCLAMATION || type == Token::Type::TK_EQUAL) {
//       // ==, !=
//       const bool bNot = type == Token::Type::TK_EXCLAMATION;
//       tok = scan_.Next();
//       type = tok.type();
//       if (type != Token::Type::TK_EQUAL) break;
//
//       const Result tRes = parseSum(scan_.GetCurrentPointer());
//       res.pos_ = tRes.pos_;
//       if (res.type_ == Type::BOOLEAN && tRes.type_ == Type::BOOLEAN) {
//         res.valueBoolean_ = bNot ? res.valueBoolean_ != tRes.valueBoolean_ : res.valueBoolean_ == tRes.valueBoolean_;
//       } else if (res.type_ == Type::REAL && tRes.type_ == Type::REAL) {
//         res.valueBoolean_ = bNot ? res.valueReal_ != tRes.valueReal_ : res.valueReal_ == tRes.valueReal_;
//       } else {
//         raiseError("比較できない型");
//       }
//       res.type_ = Type::BOOLEAN;
//     } else if (type == Token::Type::TK_PIPE) {
//       tok = scan_.Next();
//       type = tok.type();
//       if (type != Token::Type::TK_PIPE) break;
//       const Result tRes = parseSum(scan_.GetCurrentPointer());
//       res.pos_ = tRes.pos_;
//       if (res.type_ == Type::BOOLEAN && tRes.type_ == Type::BOOLEAN) {
//         res.valueBoolean_ = res.valueBoolean_ || tRes.valueBoolean_;
//       } else {
//         raiseError("真偽値以外での||");
//       }
//     } else if (type == Token::Type::TK_AMPERSAND) {
//       tok = scan_.Next();
//       type = tok.type();
//       if (type != Token::Type::TK_AMPERSAND) break;
//       const Result tRes = parseSum(scan_.GetCurrentPointer());
//       res.pos_ = tRes.pos_;
//       if (res.type_ == Type::BOOLEAN && tRes.type_ == Type::BOOLEAN) {
//         res.valueBoolean_ = res.valueBoolean_ && tRes.valueBoolean_;
//       } else {
//         raiseError("真偽値以外での&&");
//       }
//     } else
//       break;
//   }
//   return res;
// }
//
// TextParser::Result TextParser::parseSum(const int pos) {
//   Result res = parseProduct(pos);
//   while (scan_.HasNext()) {
//     scan_.SetCurrentPointer(res.pos_);
//
//     Token &tok = scan_.Next();
//     const Token::Type type = tok.type();
//     if (type != Token::Type::TK_PLUS && type != Token::Type::TK_MINUS) break;
//
//     Result tRes = parseProduct(scan_.GetCurrentPointer());
//     if (res.IsString() || tRes.IsString()) {
//       res.type_ = Type::STRING;
//       res.valueString_ = res.GetString() + tRes.GetString();
//     } else {
//       if (tRes.type_ == Type::BOOLEAN) raiseError("真偽値の加算減算");
//       res.pos_ = tRes.pos_;
//       if (type == Token::Type::TK_PLUS)
//         res.valueReal_ += tRes.valueReal_;
//       else if (type == Token::Type::TK_MINUS)
//         res.valueReal_ -= tRes.valueReal_;
//     }
//   }
//
//   return res;
// }
//
// TextParser::Result TextParser::parseProduct(const int pos) {
//   Result res = parseTerm(pos);
//   while (scan_.HasNext()) {
//     scan_.SetCurrentPointer(res.pos_);
//     Token &tok = scan_.Next();
//     const Token::Type type = tok.type();
//     if (type != Token::Type::TK_ASTERISK && type != Token::Type::TK_SLASH) break;
//
//     const Result tRes = parseTerm(scan_.GetCurrentPointer());
//     if (tRes.type_ == Type::BOOLEAN) raiseError("真偽値の乗算除算");
//
//     res.type_ = tRes.type_;
//     res.pos_ = tRes.pos_;
//     if (type == Token::Type::TK_ASTERISK)
//       res.valueReal_ *= tRes.valueReal_;
//     else if (type == Token::Type::TK_SLASH)
//       res.valueReal_ /= tRes.valueReal_;
//   }
//
//   return res;
// }
//
// TextParser::Result TextParser::parseTerm(const int pos) {
//   scan_.SetCurrentPointer(pos);
//   Result res;
//   Token &tok = scan_.Next();
//
//   bool bMinus = false;
//   bool bNot = false;
//   const Token::Type type = tok.type();
//   if (type == Token::Type::TK_PLUS || type == Token::Type::TK_MINUS || type == Token::Type::TK_EXCLAMATION) {
//     if (type == Token::Type::TK_MINUS) bMinus = true;
//     if (type == Token::Type::TK_EXCLAMATION) bNot = true;
//     tok = scan_.Next();
//   }
//
//   if (tok.type() == Token::Type::TK_OPENP) {
//     res = parseComparison(scan_.GetCurrentPointer());
//     scan_.SetCurrentPointer(res.pos_);
//     tok = scan_.Next();
//     if (tok.type() != Token::Type::TK_CLOSEP) raiseError(")がありません");
//   } else {
//     const Token::Type type = tok.type();
//     if (type == Token::Type::TK_INT || type == Token::Type::TK_REAL) {
//       res.valueReal_ = tok.asReal();
//       res.type_ = Type::REAL;
//     } else if (type == Token::Type::TK_ID) {
//       const Result tRes = parseIdentifier(scan_.GetCurrentPointer());
//       res = tRes;
//     } else if (type == Token::Type::TK_STRING) {
//       res.valueString_ = tok.asString();
//       res.type_ = Type::STRING;
//     } else
//       raiseError(StringUtils::Format("不正なトークン:%s", tok.element().c_str()));
//   }
//
//   if (bMinus) {
//     if (res.type_ != Type::REAL) raiseError("実数以外での負記号");
//     res.valueReal_ = -res.valueReal_;
//   }
//   if (bNot) {
//     if (res.type_ != Type::BOOLEAN) raiseError("真偽値以外での否定");
//     res.valueBoolean_ = !res.valueBoolean_;
//   }
//
//   res.pos_ = scan_.GetCurrentPointer();
//
//   return res;
// }
//
// TextParser::Result TextParser::parseIdentifier(int pos) {
//   Result res;
//   res.pos_ = scan_.GetCurrentPointer();
//
//   Token &tok = scan_.GetToken();
//   const String id = tok.element();
//   if (id == "true") {
//     res.type_ = Type::BOOLEAN;
//     res.valueBoolean_ = true;
//   } else if (id == "false") {
//     res.type_ = Type::BOOLEAN;
//     res.valueBoolean_ = false;
//   } else {
//     raiseError(StringUtils::Format("不正な識別子:%s", id.c_str()));
//   }
//
//   return res;
// }
//
// void TextParser::source(const String &source) {
//   Vec<char> buf;
//   buf.resize(source.size() + 1);
//   memcpy(&buf[0], source.c_str(), source.size() + 1);
//
//   scan_ = Scanner(buf);
//   scan_.SetPermitSignNumber(false);
// }
//
// TextParser::Result TextParser::result() {
//   scan_.SetPointerBegin();
//   Result res = parseComparison(scan_.GetCurrentPointer());
//   if (scan_.HasNext()) raiseError(StringUtils::Format("不正なトークン:%s", scan_.GetToken().element().c_str()));
//   return res;
// }
//
// double TextParser::GetReal() {
//   scan_.SetPointerBegin();
//   Result res = parseSum(scan_.GetCurrentPointer());
//   if (scan_.HasNext()) raiseError(StringUtils::Format("不正なトークン:%s", scan_.GetToken().element().c_str()));
//   return res.GetReal();
// }

#pragma warning(disable : 4129) // Unrecognized escape character
