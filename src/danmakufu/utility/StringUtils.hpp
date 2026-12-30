#pragma once



namespace danmakufu {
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
} // namespace danmakufu
