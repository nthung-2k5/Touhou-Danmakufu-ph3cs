#pragma once

#include <bit>
#include <limits>
#include <stdexcept>

namespace danmakufu {
// The bytes are not what the format says they are: a truncated file, an impossible length, a value out of range.
struct FormatError : std::runtime_error {
  using std::runtime_error::runtime_error;
};

//****************************************************************************
// ByteWriter / ByteReader
//	The wire format of .NET's BinaryWriter / BinaryReader, which the engine's own save files (replays, common data) were
//	written with: little-endian integers and floats, and strings as a 7-bit encoded UTF-8 byte count followed by the bytes.
//	Files written by either side can be read by the other.
//****************************************************************************
class ByteWriter {
public:
  void putU8(const u8 value) { mBytes.push_back(value); }
  void putBool(const bool value) { putU8(value ? 1 : 0); }
  void putI32(const i32 value) { putInteger(static_cast<u32>(value), 4); }
  void putU32(const u32 value) { putInteger(value, 4); }
  void putI64(const i64 value) { putInteger(static_cast<u64>(value), 8); }
  void putF64(const double value) { putInteger(std::bit_cast<u64>(value), 8); }

  void putRaw(const ReadOnlySpan<byte> data) { mBytes.insert(mBytes.end(), data.begin(), data.end()); }

  void putString(const Str text) {
    // 7-bit encoded length: seven bits per byte, low bits first, the high bit set while more follow
    auto length = static_cast<u32>(text.size());
    while (length >= 0x80) {
      putU8(static_cast<u8>(length | 0x80U));
      length >>= 7;
    }
    putU8(static_cast<u8>(length));
    putRaw({reinterpret_cast<const byte *>(text.data()), text.size()});
  }

  [[nodiscard]] const Vec<byte> &bytes() const { return mBytes; }

private:
  void putInteger(u64 value, const int size) {
    for (int i = 0; i < size; ++i) {
      mBytes.push_back(static_cast<byte>(value & 0xFFU));
      value >>= 8;
    }
  }

  Vec<byte> mBytes;
};

// Reads from memory it does not own. Every read is bounds-checked and throws FormatError rather than run past the end.
class ByteReader {
public:
  explicit ByteReader(const ReadOnlySpan<byte> data) : mData{data} {}

  [[nodiscard]] usize position() const { return mPos; }
  [[nodiscard]] usize remaining() const { return mData.size() - mPos; }

  u8 getU8() { return take(1)[0]; }
  bool getBool() { return getU8() != 0; }
  i32 getI32() { return static_cast<i32>(getInteger(4)); }
  u32 getU32() { return static_cast<u32>(getInteger(4)); }
  i64 getI64() { return static_cast<i64>(getInteger(8)); }
  double getF64() { return std::bit_cast<double>(getInteger(8)); }

  ReadOnlySpan<byte> getRaw(const usize count) { return take(count); }

  String getString() {
    u32 length = 0;
    for (int shift = 0;; shift += 7) {
      if (shift >= 35) throw FormatError("string length is not a 32-bit number");
      const u8 b = getU8();
      length |= static_cast<u32>(b & 0x7FU) << shift;
      if ((b & 0x80U) == 0) break;
    }
    if (length > static_cast<u32>(std::numeric_limits<i32>::max())) throw FormatError("string length is negative");

    const ReadOnlySpan<byte> text = take(length);
    return {reinterpret_cast<const char *>(text.data()), text.size()};
  }

private:
  ReadOnlySpan<byte> take(const usize count) {
    if (count > remaining()) throw FormatError("unexpected end of data");
    const ReadOnlySpan<byte> bytes = mData.subspan(mPos, count);
    mPos += count;
    return bytes;
  }

  u64 getInteger(const int size) {
    const ReadOnlySpan<byte> bytes = take(static_cast<usize>(size));
    u64 value = 0;
    for (int i = size - 1; i >= 0; --i) value = (value << 8) | bytes[static_cast<usize>(i)];
    return value;
  }

  ReadOnlySpan<byte> mData;
  usize mPos{0};
};
} // namespace danmakufu
