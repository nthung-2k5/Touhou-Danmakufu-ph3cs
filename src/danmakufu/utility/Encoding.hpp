#pragma once

#include "danmakufu/core/Log.hpp"
#include "danmakufu/core/VLArray.hpp"

namespace danmakufu {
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
} // namespace danmakufu
