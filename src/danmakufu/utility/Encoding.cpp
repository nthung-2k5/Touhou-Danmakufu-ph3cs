#include "danmakufu/utility/Encoding.hpp"

#include "danmakufu/core/Unicode.hpp"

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
