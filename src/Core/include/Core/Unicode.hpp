#pragma once

namespace danmakufu {
// UTF-8 <-> wchar_t conversion without the platform APIs (MultiByteToWideChar & co).
// `wchar_t` strings are UTF-16 code units where wchar_t is 16 bits (Windows) and UTF-32 code points
// elsewhere. Malformed input becomes U+FFFD, like the Win32 conversions did.
namespace Unicode {
inline constexpr char32_t REPLACEMENT_CHAR = 0xFFFD;

namespace detail {
inline void appendUtf8(String &out, const char32_t cp) {
  if (cp < 0x80) {
    out += static_cast<char>(cp);
  } else if (cp < 0x800) {
    out += static_cast<char>(0xC0 | (cp >> 6));
    out += static_cast<char>(0x80 | (cp & 0x3F));
  } else if (cp < 0x10000) {
    out += static_cast<char>(0xE0 | (cp >> 12));
    out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
    out += static_cast<char>(0x80 | (cp & 0x3F));
  } else {
    out += static_cast<char>(0xF0 | (cp >> 18));
    out += static_cast<char>(0x80 | ((cp >> 12) & 0x3F));
    out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
    out += static_cast<char>(0x80 | (cp & 0x3F));
  }
}

constexpr bool isSurrogate(const char32_t cp) { return cp >= 0xD800 && cp <= 0xDFFF; }

// Decodes the code point starting at s[i] and advances i past it.
inline char32_t decodeUtf8(const Str s, size_t &i) {
  const auto b0 = static_cast<uint8_t>(s[i]);
  if (b0 < 0x80) {
    ++i;
    return b0;
  }

  size_t extra;
  char32_t cp;
  char32_t minValue;
  if ((b0 & 0xE0) == 0xC0) {
    extra = 1;
    cp = b0 & 0x1F;
    minValue = 0x80;
  } else if ((b0 & 0xF0) == 0xE0) {
    extra = 2;
    cp = b0 & 0x0F;
    minValue = 0x800;
  } else if ((b0 & 0xF8) == 0xF0) {
    extra = 3;
    cp = b0 & 0x07;
    minValue = 0x10000;
  } else {
    ++i;
    return REPLACEMENT_CHAR;
  }

  if (i + extra >= s.size()) {
    ++i;
    return REPLACEMENT_CHAR;
  }
  for (size_t k = 1; k <= extra; ++k) {
    const auto b = static_cast<uint8_t>(s[i + k]);
    if ((b & 0xC0) != 0x80) {
      ++i;
      return REPLACEMENT_CHAR;
    }
    cp = cp << 6 | (b & 0x3F);
  }
  i += extra + 1;
  return cp < minValue || cp > 0x10FFFF || isSurrogate(cp) ? REPLACEMENT_CHAR : cp;
}
} // namespace detail

inline String toUtf8(const std::wstring_view wide) {
  String out;
  out.reserve(wide.size());
  for (size_t i = 0; i < wide.size(); ++i) {
    auto cp = static_cast<char32_t>(wide[i]);
    if constexpr (sizeof(wchar_t) == 2) {
      if (cp >= 0xD800 && cp <= 0xDBFF && i + 1 < wide.size() && wide[i + 1] >= 0xDC00 && wide[i + 1] <= 0xDFFF) {
        cp = 0x10000 + ((cp - 0xD800) << 10) + (static_cast<char32_t>(wide[i + 1]) - 0xDC00);
        ++i;
      } else if (detail::isSurrogate(cp)) {
        cp = REPLACEMENT_CHAR;
      }
    } else if (detail::isSurrogate(cp) || cp > 0x10FFFF) {
      cp = REPLACEMENT_CHAR;
    }
    detail::appendUtf8(out, cp);
  }
  return out;
}

// UTF-16 (any platform) -> UTF-8, for data that is UTF-16 by definition, e.g. font name tables.
inline String toUtf8(const std::u16string_view utf16) {
  String out;
  out.reserve(utf16.size());
  for (size_t i = 0; i < utf16.size(); ++i) {
    auto cp = static_cast<char32_t>(utf16[i]);
    if (cp >= 0xD800 && cp <= 0xDBFF && i + 1 < utf16.size() && utf16[i + 1] >= 0xDC00 && utf16[i + 1] <= 0xDFFF) {
      cp = 0x10000 + ((cp - 0xD800) << 10) + (static_cast<char32_t>(utf16[i + 1]) - 0xDC00);
      ++i;
    } else if (detail::isSurrogate(cp)) {
      cp = REPLACEMENT_CHAR;
    }
    detail::appendUtf8(out, cp);
  }
  return out;
}

inline std::wstring toWide(const Str utf8) {
  std::wstring out;
  out.reserve(utf8.size());
  for (size_t i = 0; i < utf8.size();) {
    const char32_t cp = detail::decodeUtf8(utf8, i);
    if constexpr (sizeof(wchar_t) == 2) {
      if (cp > 0xFFFF) {
        out += static_cast<wchar_t>(0xD800 + ((cp - 0x10000) >> 10));
        out += static_cast<wchar_t>(0xDC00 + ((cp - 0x10000) & 0x3FF));
        continue;
      }
    }
    out += static_cast<wchar_t>(cp);
  }
  return out;
}
} // namespace Unicode
} // namespace danmakufu
