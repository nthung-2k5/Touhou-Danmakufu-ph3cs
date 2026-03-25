#pragma once
#include "Memory.hpp"
#include "Stream.hpp"
#include "VLArray.hpp"

template <std::unsigned_integral T>
constexpr auto leb128_size(T value) noexcept {
  return value == 0 ? 1 : (std::bit_width(value) + 6) / 7;
}

// --- Writer ---
class BinaryWriter {
  Stream &mStream;

public:
  explicit BinaryWriter(Stream &os) : mStream(os) { static_assert(std::endian::native == std::endian::little); }

  Stream &baseStream() const { return mStream; }

  void writeLEB128(uint64_t value) const {
    do {
      byte byte = value & 0x7F;
      value >>= 7;
      if (value != 0) byte |= 0x80; // Set continuation bit
      mStream.writeByte(byte);
    } while (value != 0);
  }

  // 1. Primitives & Enums
  template <memory::unmanaged T> BinaryWriter &operator<<(const T &value) {
    mStream.write(memory::asBytes<T>(value));
    return *this;
  }

  template <memory::unmanaged T> void writeRawBytes(const ReadOnlySpan<T> sp) {
    mStream.write(memory::asBytes<T>(sp));
  }

  // 2. std::string_view (This also automatically handles std::string via implicit conversion!)
  BinaryWriter &operator<<(const Str str) {
    writeLEB128(str.size());
    if (!str.empty()) {
      mStream.write(memory::asBytes(str));
    }
    return *this;
  }

  // 3. std::span (The master array writer)
  template <memory::unmanaged T, usize N> BinaryWriter &operator<<(const ReadOnlySpan<T, N> sp) {
    // For fixed-size spans, we don't write the size (as it's implicit in the type)
    if constexpr (N == std::dynamic_extent) {
      writeLEB128(sp.size());
    }
    if (!sp.empty()) {
      mStream.write(memory::asBytes<T>(sp));
    }
    return *this;
  }

  // template <memory::unmanaged T> BinaryWriter &operator<<(const Vec<T> &vec) { return *this << ReadOnlySpan<T>(vec); }
  //
  // template <memory::unmanaged T> BinaryWriter &operator<<(const VLArray<T> &vec) {
  //   return *this << vec.asReadOnlySpan();
  // }
};

// --- Reader ---
class BinaryReader {
  Stream &mStream;

public:
  explicit BinaryReader(Stream &inputStream) : mStream(inputStream) {
    static_assert(std::endian::native == std::endian::little);
  }

  Stream &baseStream() const { return mStream; }

  uint64_t readLEB128() const {
    uint64_t result = 0;
    byte byte = 0;
    int shift = 0;

    do {
      if (shift >= 64) [[unlikely]] {
        throw std::runtime_error("LEB128 decoding error: value too large");
      }

      byte = mStream.readByte();
      result |= static_cast<uint64_t>(byte & 0x7F) << shift;
      shift += 7;
    } while ((byte & 0x80) != 0);
    return result;
  }

  // 1. Primitives & Enums
  template <memory::unmanaged T> BinaryReader &operator>>(T &value) {
    mStream.read(memory::asWritableBytes(value));
    return *this;
  }

  // 1.1. Primitive, but we want to return by value instead of reference (for convenience)
  template <memory::unmanaged T> T read() {
    T value{};
    *this >> value;
    return value;
  }

  // 1.2. Read directly into a span (for convenience)
  template <memory::unmanaged T> void readRawBytes(Span<T> sp) {
    mStream.read(memory::asWritableBytes(sp));
  }

  // 2. std::string (Cannot use string_view here as we need memory allocation)
  BinaryReader &operator>>(String &str) {
    const auto size = readLEB128();

    str.resize(size);
    if (size > 0) {
      mStream.read(memory::asWritableBytes(str));
    }
    return *this;
  }

  // 3. std::span (the master array reader)
  template <memory::unmanaged T, usize N> BinaryReader &operator>>(Span<T, N> sp) {
    if constexpr (N == std::dynamic_extent) {
      if (sp.size() != readLEB128()) {
        throw std::runtime_error("BinaryReader: Span size mismatch during read.");
      }
    }
    // For fixed-size spans, we expect the size in the stream to match N
    mStream.read(memory::asWritableBytes(sp));
    return *this;
  }

  // template <memory::unmanaged T, usize N> BinaryReader &operator>>(Array<T, N> &arr) {
  //   return *this >> arr;
  // }

  // 4. std::vector
  template <memory::unmanaged T> BinaryReader &operator>>(Vec<T> &vec) {
    // Create a span over the resized vector and delegate the reading logic
    if (auto size = readLEB128(); size > 0) {
      vec.resize(size);
      // Trick: we bypass the size check by not calling operator>> on the span directly
      // since we just read the size. Instead, we read directly into the vector's memory.
      mStream.read(memory::asWritableBytes(vec));
    }
    return *this;
  }

  // template <memory::unmanaged T> BinaryReader &operator>>(VLArray<T> &arr) { return *this >> arr.asSpan(); }
};