#pragma once

#include "Assets/AssetManager.hpp"
#include "Core/Exception.hpp"
#include "Core/Log.hpp"
#include "Core/Math.hpp"
#include "Core/Path.hpp"
#include "Core/Types.hpp"
#include "Core/VLArray.hpp"

#include <any>
#include <numbers>
#include <utility>

namespace danmakufu {
//================================================================
// ThreadUtility
static void parallelFor(const size_t loopCount, auto &&func) {
  const size_t coreCount = std::max(static_cast<size_t>(std::thread::hardware_concurrency()), 1ULL);

  // Threshold check: avoids overhead for small tasks
  if (coreCount <= 1 || loopCount < coreCount * 64) {
    for (size_t i = 0; i < loopCount; ++i)
      func(i);
    return;
  }

  // Determine chunk size (rounding up)
  const size_t chunkSize = (loopCount + coreCount - 1) / coreCount;
  VLArray<std::future<void>> workers(coreCount);

  for (size_t core = 0; core < coreCount; ++core) {
    size_t start = core * chunkSize;
    size_t end = std::min(start + chunkSize, loopCount);

    if (start >= loopCount) break;

    workers.at(core) = std::async(std::launch::async, [start, end, &func] {
      for (size_t i = start; i < end; ++i) {
        func(i);
      }
    });
  }

  // Futures will block on destruction, but calling get() is still
  // best practice to rethrow exceptions caught in the thread.
  for (auto &f : workers) {
    f.get();
  }
}

//================================================================
// VersionUtility
class VersionUtility {
public:
  VersionUtility() = delete; // Static-only class

  static uint64_t extractMajor(const uint64_t target) { return target >> 40 & 0xfff; }

  static uint64_t extractSubmajor(const uint64_t target) { return target >> 24 & 0xffff; }

  static uint64_t extractMinor(const uint64_t target) { return target >> 8 & 0xffff; }

  static uint64_t extractRevision(const uint64_t target) { return target & 0xff; }
};

//================================================================
// AnyMap
class AnyMap {
  HashMap<String, std::any> mMap;

public:
  template <typename T> void value(const String &key, const T &value) { mMap[key] = std::any(value); }

  template <typename T> Option<T> value(const String &key) const {
    try {
      if (const auto itr = mMap.find(key); itr != mMap.end()) {
        return std::any_cast<T>(itr->second);
      }
    } catch (const std::bad_any_cast &) {
    }
    return None;
  }

  template <typename T> T *valuePointer(const String &key) const {
    try {
      if (const auto itr = mMap.find(key); itr != mMap.end()) {
        return &std::any_cast<T>(itr->second);
      }
    } catch (const std::bad_any_cast &) {
    }
    return nullptr;
  }

  size_t count() const { return mMap.size(); }
};

//================================================================
// Encoding
class Encoding {
public:
  virtual ~Encoding() = default;

  [[nodiscard]] virtual VLArray<byte> getPreamble() const = 0;

  [[nodiscard]] virtual size_t getByteCount(Str text) const = 0;
  [[nodiscard]] virtual Vec<byte> getBytes(Str text) const = 0;

  [[nodiscard]] virtual size_t getCharCount(ReadOnlySpan<byte> bytes) const = 0;
  [[nodiscard]] virtual String getString(ReadOnlySpan<byte> bytes) const = 0;

  [[nodiscard]] static Vec<byte>
  convert(const Encoding &srcEncoding, const Encoding &dstEncoding, ReadOnlySpan<byte> bytes);

  // BOM-sniffing detection, restored for Scanner/ScriptEngineData (Objects/gstd) - this doesn't
  // exist on the C#-style Encoding/Encodings abstraction above (which assumes the encoding is
  // already known), but Scanner needs to guess a raw script file's encoding from its leading
  // bytes before it can read it at all. Built directly on Encodings::*()'s own getPreamble() data
  // rather than hardcoding BOM byte sequences a second time.
  enum class Type : u8 {
    UNKNOWN,
    UTF8,
    UTF8BOM,
    UTF16LE,
    UTF16BE,
  };

  [[nodiscard]] static Type Detect(const char *data, size_t dataSize);
  [[nodiscard]] static size_t GetBomSize(Type encoding);
  [[nodiscard]] static size_t GetBomSize(const char *data, size_t dataSize);

  // Scanner reads the raw script buffer byte-by-byte (or 2-bytes-at-a-time for UTF-16), never
  // actually decoding multi-byte UTF-8 sequences - valid because UTF-8 continuation bytes never
  // collide with the ASCII delimiter/punctuation values the lexer actually branches on, so
  // multi-byte identifiers/strings pass through untouched as opaque byte ranges either way.
  [[nodiscard]] static size_t GetCharSize(Type encoding);
  [[nodiscard]] static wchar_t BytesToWChar(const char *ptr, Type encoding);
  [[nodiscard]] static String BytesToWString(const char *start, const char *end, Type encoding);
  [[nodiscard]] static String BytesToWString(const char *start, size_t length, Type encoding);

  [[nodiscard]] static String WStringRepresentation(Type encoding);
  [[nodiscard]] static const byte *GetBom(Type encoding);
};

class ASCIIEncoding final : public Encoding {
public:
  [[nodiscard]] VLArray<byte> getPreamble() const override { return {}; }

  [[nodiscard]] size_t getByteCount(Str text) const override;

  [[nodiscard]] Vec<byte> getBytes(Str text) const override;

  [[nodiscard]] size_t getCharCount(ReadOnlySpan<byte> bytes) const override;

  [[nodiscard]] String getString(ReadOnlySpan<byte> bytes) const override;
};

class UTF8Encoding final : public Encoding {
  bool mEmitIdentifier;

public:
  explicit UTF8Encoding(const bool encoderShouldEmitUTF8Identifier = false)
      : mEmitIdentifier(encoderShouldEmitUTF8Identifier) {}

  [[nodiscard]] VLArray<byte> getPreamble() const override {
    if (mEmitIdentifier) return {0xEF, 0xBB, 0xBF};
    return {};
  }

  [[nodiscard]] size_t getByteCount(Str text) const override;

  [[nodiscard]] Vec<byte> getBytes(Str text) const override;

  [[nodiscard]] size_t getCharCount(ReadOnlySpan<byte> bytes) const override;

  [[nodiscard]] String getString(ReadOnlySpan<byte> bytes) const override;
};

class UnicodeEncoding final : public Encoding {
  bool mIsBigEndian;
  bool mEmitBOM;

public:
  explicit UnicodeEncoding(const bool bigEndian = false, const bool byteOrderMark = true)
      : mIsBigEndian(bigEndian), mEmitBOM(byteOrderMark) {}

  [[nodiscard]] VLArray<byte> getPreamble() const override {
    if (!mEmitBOM) return {};
    return mIsBigEndian ? VLArray<byte>{0xFE, 0xFF} : VLArray<byte>{0xFF, 0xFE};
  }

  [[nodiscard]] size_t getByteCount(Str text) const override;

  [[nodiscard]] Vec<byte> getBytes(Str text) const override;

  [[nodiscard]] size_t getCharCount(ReadOnlySpan<byte> bytes) const override;

  [[nodiscard]] String getString(ReadOnlySpan<byte> bytes) const override;
};

class UTF32Encoding final : public Encoding {
  bool mIsBigEndian;
  bool mEmitBOM;

public:
  explicit UTF32Encoding(const bool bigEndian = false, const bool byteOrderMark = true)
      : mIsBigEndian(bigEndian), mEmitBOM(byteOrderMark) {}

  [[nodiscard]] VLArray<byte> getPreamble() const override {
    if (!mEmitBOM) return {};
    return mIsBigEndian ? VLArray<byte>{0x00, 0x00, 0xFE, 0xFF} : VLArray<byte>{0xFF, 0xFE, 0x00, 0x00};
  }

  [[nodiscard]] size_t getByteCount(Str text) const override;

  [[nodiscard]] Vec<byte> getBytes(Str text) const override;

  [[nodiscard]] size_t getCharCount(ReadOnlySpan<byte> bytes) const override;

  [[nodiscard]] String getString(ReadOnlySpan<byte> bytes) const override;
};

class Encodings {
public:
  Encodings() = delete; // Static-only class

  [[nodiscard]] static const Encoding &ascii() {
    static const ASCIIEncoding instance;
    return instance;
  }

  [[nodiscard]] static const Encoding &unicode() {
    // C# Encoding.Unicode defaults to Little-Endian, emits BOM
    static const UnicodeEncoding instance(false, true);
    return instance;
  }

  [[nodiscard]] static const Encoding &bigEndianUnicode() {
    // C# Encoding.BigEndianUnicode defaults to Big-Endian, emits BOM
    static const UnicodeEncoding instance(true, true);
    return instance;
  }

  [[nodiscard]] static const Encoding &utf8() {
    // C# Encoding.UTF8 defaults to emitting a BOM
    static const UTF8Encoding instance(true);
    return instance;
  }

  [[nodiscard]] static const Encoding &utf32() {
    // C# Encoding.UTF32 defaults to Little-Endian, emits BOM
    static const UTF32Encoding instance(false, true);
    return instance;
  }
};

#define BASIC_STR_TEMPL template <class E, class T = std::char_traits<E>, class A = std::allocator<E>>

enum class StringSplitOptions : u8 { None = 0, RemoveEmptyEntries = 1 };

//================================================================

struct ParseResult {
  char value;
  Str remaining;
};

// StringUtils
class StringUtils {
public:
  StringUtils() = delete;

  //----------------------------------------------------------------
  static ParseResult parseEscapeSequence(Str sv);
  static String parseStringWithEscape(Str str);

  //----------------------------------------------------------------
  static String join(Str separator, ReadOnlySpan<Str> values);
  static String join(char separator, ReadOnlySpan<Str> values);

  //----------------------------------------------------------------
  static String replace(Str input, Str oldValue, Str newValue);
  static String replace(Str input, char oldChar, char newChar);

  //----------------------------------------------------------------
  static Vec<String> split(Str input, char separator, StringSplitOptions options = StringSplitOptions::None);
  static Vec<String> split(Str input, Str separator, StringSplitOptions options = StringSplitOptions::None);

  //----------------------------------------------------------------
  static String trim(const Str input) { return trimEnd(trimStart(input)); }

  static String trim(const Str input, const char trimChar) { return trimEnd(trimStart(input, trimChar), trimChar); }

  static String trimStart(Str input);
  static String trimStart(Str input, char trimChar);

  static String trimEnd(Str input);
  static String trimEnd(Str input, char trimChar);

  //----------------------------------------------------------------
  static String toUpper(Str input);
  static String toLower(Str input);
};

//================================================================
// LocalDateTime
// Same 16-byte layout and field names as Win32's SYSTEMTIME: replay files store it verbatim
// (ReplayInformation's "date" record), so it must stay binary-compatible.
struct LocalDateTime {
  uint16_t wYear{};
  uint16_t wMonth{};
  uint16_t wDayOfWeek{};
  uint16_t wDay{};
  uint16_t wHour{};
  uint16_t wMinute{};
  uint16_t wSecond{};
  uint16_t wMilliseconds{};

  static LocalDateTime now();
};
static_assert(sizeof(LocalDateTime) == 16);

//================================================================
// ErrorUtility
class ErrorUtility {
public:
  enum {
    ERROR_FILE_NOTFOUND,
    ERROR_PARSE,
    ERROR_END_OF_FILE,
    ERROR_OUTOFRANGE_INDEX,
  };

  // Message text for an errno value; the no-argument form uses the current errno.
  static String GetLastErrorMessage(uint32_t error);

  static String GetLastErrorMessage();

  static String GetErrorMessage(int type);
  static String GetFileNotFoundErrorMessage(const String &path, bool bErrorExtended = false);

  static String GetParseErrorMessage(const int line, const String &what) {
    return GetParseErrorMessage("", line, what);
  }

  static String GetParseErrorMessage(const String &path, int line, const String &what);
};

//================================================================
// Math
constexpr double GM_PI = std::numbers::pi;
constexpr double GM_PI_X2 = GM_PI * 2.0;
constexpr double GM_PI_X4 = GM_PI * 4.0;
constexpr double GM_PI_2 = GM_PI / 2.0;
constexpr double GM_PI_4 = GM_PI / 4.0;
constexpr double GM_1_PI = 1.0 / GM_PI;
constexpr double GM_2_PI = 2.0 / GM_PI;
constexpr double GM_SQRTP = 1.772453850905516027298;
constexpr double GM_1_SQRTP = 1.0 / GM_SQRTP;
constexpr double GM_2_SQRTP = 2.0 / GM_SQRTP;
constexpr double GM_SQRT2 = std::numbers::sqrt2;
constexpr double GM_SQRT2_2 = GM_SQRT2 / 2.0;
constexpr double GM_SQRT2_X2 = GM_SQRT2 * 2.0;
constexpr double GM_E = std::numbers::e;
constexpr double GM_LOG2E = std::numbers::log2e;   // log2(e)
constexpr double GM_LOG10E = std::numbers::log10e; // log10(e)
constexpr double GM_LN2 = std::numbers::ln2;       // ln(2)
constexpr double GM_LN10 = std::numbers::ln10;     // ln(10)
constexpr double GM_PHI = std::numbers::phi;       // Golden ratio
constexpr double GM_1_PHI = 1.0 / GM_PHI;          // The other golden ratio

//================================================================
// PathProperty
class PathProperty {
public:
  static String GetFileDirectory(const String &path);
  static String GetDirectoryName(const String &path);
  static String GetFileName(const String &path);
  static String GetDriveName(const String &path);
  static String GetFileNameWithoutExtension(const String &path);
  static String GetFileExtension(const String &path);

  // Returns the path of the executable.
  static const String &GetModuleName();

  // Returns the directory of the executable.
  static const String &GetModuleDirectory();

  // Returns the directory of the path relative to the executable's directory.
  static String GetDirectoryWithoutModuleDirectory(const String &path);

  // Returns the the path relative to the executable's directory.
  static String GetPathWithoutModuleDirectory(const String &path);

  // Replaces the executable's directory with the specified string
  static String ReduceModuleDirectory(const String &path, String rep = "../");

  static String GetRelativeDirectory(const String &from, const String &to);
  static String ExtendRelativeToFull(const String &dir, String path);

  // Replaces all the '\\' characters with '/'.
  static String ReplaceYenToSlash(const String &path);

  // Appends a '/' at the back if one doesn't already exist.
  static String AppendSlash(const String &path);

  static String Canonicalize(const String &srcPath);

  // Replaces all the '/' characters with '\\' (at the very least).
  static String MakePreferred(const String &srcPath);

  static String GetUnique(const String &srcPath);
};

//================================================================
// IStringInfo
class IStringInfo {
public:
  virtual ~IStringInfo() = default;

  virtual String infoAsString() {
    const char *mangledName = typeid(*this).name();
    auto address = reinterpret_cast<uintptr_t>(this);
    return std::format("{}[{:08x}]", mangledName, address);
  }
};

//================================================================
// Scanner
class Scanner;

class Token {
  friend Scanner;

public:
  enum class Type : byte {
    TK_UNKNOWN,
    TK_EOF,
    TK_NEWLINE,
    TK_ID,
    TK_INT,
    TK_REAL,
    TK_STRING,

    TK_OPENP,
    TK_CLOSEP,
    TK_OPENB,
    TK_CLOSEB,
    TK_OPENC,
    TK_CLOSEC,
    TK_SHARP,
    TK_PIPE,
    TK_AMPERSAND,

    TK_COMMA,
    TK_PERIOD,
    TK_EQUAL,
    TK_ASTERISK,
    TK_SLASH,
    TK_COLON,
    TK_SEMICOLON,
    TK_TILDE,
    TK_EXCLAMATION,
    TK_PLUS,
    TK_MINUS,
    TK_LESS,
    TK_GREATER,
  };

  static const char *Type_Str[];

protected:
  Type mType{Type::TK_UNKNOWN};
  String mElement;
  int mStart{0};
  int mEnd{0};

public:
  Token() = default;

  Token(const Type type, String element, const int start, const int end)
      : mType{type}, mElement(MOVE(element)), mStart(start), mEnd(end) {}

  virtual ~Token() = default;

  Type type() const { return mType; }

  String &element() { return mElement; }

  int startPointer() const { return mStart; }

  int endPointer() const { return mEnd; }

  int asInteger() const;
  float asReal() const;
  bool asBoolean() const;
  String asString() const;
  String &GetIdentifier();
};

class Scanner {
protected:
  Encoding::Type typeEncoding_;
  int textStartPointer_;
  Vec<char> buffer_;
  int pointer_; // 今の位置
  Token token_; // 現在のトークン
  bool bPermitSignNumber_;
  std::list<Token> listDebugToken_;

  const char *bufStr_;

  wchar_t _CurrentChar();
  wchar_t _NextChar(); // ポインタを進めて次の文字を調べる

  virtual void _SkipComment(); // コメントをとばす
  virtual void _SkipSpace();   // 空白をとばす

  virtual void _RaiseError(const String &str) {
    // 例外を投げます
    throw Exception(str);
  }

public:
  Scanner(char *str, size_t size);
  explicit Scanner(const String &str);
  explicit Scanner(const Vec<char> &buf);
  virtual ~Scanner();

  void SetPermitSignNumber(const bool bEnable) { bPermitSignNumber_ = bEnable; }

  Encoding::Type GetEncoding() { return typeEncoding_; }

  Token &GetToken() {
    // 現在のトークンを取得
    return token_;
  }

  Token &Next();
  bool HasNext();
  void CheckType(Token &tok, Token::Type type);
  void CheckIdentifer(Token &tok, const String &id);
  int GetCurrentLine();

  int GetCurrentPointer() { return pointer_; }

  void SetCurrentPointer(const int pos) { pointer_ = pos; }

  void SetPointerBegin() { pointer_ = textStartPointer_; }

  String GetString(int start, int end);

  bool CompareMemory(int start, int end, const char *data);

  Vec<String> GetArgumentList(bool bRequireEqual = true);
};

//================================================================
// TextParser
// class TextParser {
// public:
//   enum class Type : byte {
//     REAL,
//     BOOLEAN,
//     STRING,
//   };
//
//   class Result {
//     friend TextParser;
//
//   protected:
//     Type type_;
//     int pos_;
//     String valueString_;
//
//     union {
//       double valueReal_;
//       bool valueBoolean_;
//     };
//
//   public:
//     virtual ~Result() {};
//
//     Type GetType() { return type_; }
//
//     double GetReal() {
//       double res = valueReal_;
//       if (IsBoolean()) res = valueBoolean_ ? 1.0 : 0.0;
//       if (IsString()) res = StringUtils::ToDouble(valueString_);
//       return res;
//     }
//
//     void SetReal(const double value) {
//       type_ = Type::REAL;
//       valueReal_ = value;
//     }
//
//     bool GetBoolean() {
//       bool res = valueBoolean_;
//       if (IsReal()) res = valueReal_ != 0.0 ? true : false;
//       if (IsString()) res = valueString_ == "true" ? true : false;
//       return res;
//     }
//
//     void SetBoolean(const bool value) {
//       type_ = Type::BOOLEAN;
//       valueBoolean_ = value;
//     }
//
//     String GetString() {
//       String res = valueString_;
//       if (IsReal()) res = std::to_string(valueReal_);
//       if (IsBoolean()) res = valueBoolean_ ? "true" : "false";
//       return res;
//     }
//
//     void SetString(const String &value) {
//       type_ = Type::STRING;
//       valueString_ = value;
//     }
//
//     bool IsReal() { return type_ == Type::REAL; }
//
//     bool IsBoolean() { return type_ == Type::BOOLEAN; }
//
//     bool IsString() { return type_ == Type::STRING; }
//   };
//
// protected:
//   Scanner scan_;
//
//   static void raiseError(const String &message) { throw Exception(message); }
//
//   Result parseComparison(int pos);
//   Result parseSum(int pos);
//   Result parseProduct(int pos);
//   Result parseTerm(int pos);
//   virtual Result parseIdentifier(int pos);
//
// public:
//   TextParser();
//   explicit TextParser(const String &src);
//   virtual ~TextParser();
//
//   void source(const String &source);
//   Result result();
//   double GetReal();
// };

//================================================================
// Font
//
// A previous Asset-based Font/Font::Loader lived here, but had zero constructors
// anywhere in the tree (not wired into any manager, no std::make_shared<Font> call site) and
// its ctor silently discarded the size/style parameters it declared - entirely dead code,
// removed rather than fixed in place. The real text path (Graphics/DxText.cpp) doesn't
// use it: TextRenderer caches glyph *textures*, and font objects separately via
// TextRenderer::mFontCacheMap (HashMap<String, Rc<SDL::Font>>, DxText.cpp), keyed on the
// sanitized path alone.
//
// If a Font asset type returns, its identity is (path, size, style), not just the path -
// AssetManager<T>::getOrCreateFromFile(String key, const String &path, Args&&...) exists
// specifically for this case:
//   static String key(Str path, float size, SDL::FontStyleFlags style)
//     { return std::format("{}|{}|{}", path, size, +style); }
//   getOrCreateFromFile<Font::Loader>(Font::key(path, size, style), path, size, style);
//
// SystemFont::GOTHIC/MINCHO below are what survives of the removed class - Text::Text()
// (Graphics/DxText.cpp) genuinely uses GOTHIC as its default font. These are absolute OS
// paths (e.g. C:\Windows\Fonts\meiryo.ttc), which Path::sanitize() rejects and FileManager
// cannot resolve - system fonts are loaded directly (SDL::Font{path, size}), bypassing
// FileManager entirely, same as TextRenderer::initializeSystemFonts presumably already does.
namespace SystemFont {
#ifdef SDL_PLATFORM_WINDOWS
static constexpr auto GOTHIC = R"(C:\Windows\Fonts\meiryo.ttc)";
static constexpr auto MINCHO = R"(C:\Windows\Fonts\yumin.ttf)";
#elif SDL_PLATFORM_MACOS
static constexpr auto GOTHIC = "/System/Library/Fonts/Supplemental/Hiragino Sans W3.ttc";
static constexpr auto MINCHO = "/System/Library/Fonts/Supplemental/Hiragino Mincho ProN.ttc";
#elif SDL_PLATFORM_LINUX // this is for Ubuntu/Debian/Mint only, sorry other distros :((
static constexpr auto GOTHIC = "/usr/share/fonts/truetype/noto/NotoSansCJK-Regular.ttc";
static constexpr auto MINCHO = "/usr/share/fonts/truetype/noto/NotoSerifCJK-Regular.ttc";
#endif
} // namespace SystemFont
} // namespace danmakufu

// The legacy gameplay/script code (Objects/, Common/) reaches everything in danmakufu:: unqualified.
using namespace danmakufu;
