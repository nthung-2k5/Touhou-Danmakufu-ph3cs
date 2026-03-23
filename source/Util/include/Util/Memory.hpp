#pragma once
#include "Std.hpp"
#include "Stream.hpp"

namespace std::__detail {

// --- Endianness Helper ---
template <typename T>
  requires std::is_arithmetic_v<T> || std::is_enum_v<T>
constexpr T to_little_endian(T value) {
  if constexpr (std::endian::native == std::endian::little || sizeof(T) == 1) {
    return value;
  } else {
    if constexpr (std::is_integral_v<T> || std::is_enum_v<T>) {
      return std::byteswap(value);
    } else {
      // Handle float/double by bit-casting to an unsigned int of the same size,
      // swapping, and casting back.
      using UintType = std::conditional_t<sizeof(T) == 4, uint32_t, uint64_t>;
      return std::bit_cast<T>(std::byteswap(std::bit_cast<UintType>(value)));
    }
  }
}

template <typename T> constexpr T from_little_endian(T value) {
  return to_little_endian(value); // Swapping is symmetric
}

} // namespace detail

// --- Writer ---
class BinaryWriter {
  Stream &stream;

public:
  explicit BinaryWriter(Stream &os) : stream(os) {}

  Stream &baseStream() const { return stream; }

  // 1. Primitives & Enums
  template <typename T>
    requires std::is_arithmetic_v<T> || std::is_enum_v<T>
  BinaryWriter &operator<<(const T &value) {
    T le_value = std::__detail::to_little_endian(value);
    stream.write({reinterpret_cast<const byte *>(&le_value), sizeof(T)});
    return *this;
  }

  // 2. std::string_view (This also automatically handles std::string via implicit conversion!)
  BinaryWriter &operator<<(const Str str) {
    const size_t size = str.size();
    *this << size; // Writes size in Little-Endian
    if (size > 0) {
      stream.write({reinterpret_cast<const byte *>(str.data()), size});
    }
    return *this;
  }

  // 3. std::span (The master array writer)
  template <typename T>
    requires std::is_arithmetic_v<T> || std::is_enum_v<T>
  BinaryWriter &operator<<(ReadOnlySpan<T> sp) {
    const size_t size = sp.size();
    *this << size;

    if (size > 0) {
      if constexpr (std::endian::native == std::endian::little || sizeof(T) == 1) {
        // Fast path: Bulk copy if memory layout exactly matches Little-Endian
        stream.write({reinterpret_cast<const byte *>(sp.data()), size * sizeof(T)});
      } else {
        // Slow path: Swap each element on Big-Endian machines
        for (const auto &elem : sp) {
          *this << elem;
        }
      }
    }
    return *this;
  }

  template <typename T> BinaryWriter &operator<<(Span<T> sp) { return *this << ReadOnlySpan<T>(sp); }

  template <typename T> BinaryWriter &operator<<(const Vec<T> &vec) { return *this << ReadOnlySpan<T>(vec); }
};

// --- Reader ---
class BinaryReader {
  Stream &stream;

public:
  explicit BinaryReader(Stream &is) : stream(is) {}

  Stream &baseStream() const { return stream; }

  // 1. Primitives & Enums
  template <typename T>
    requires std::is_arithmetic_v<T> || std::is_enum_v<T>
  BinaryReader &operator>>(T &value) {
    stream.read({reinterpret_cast<byte *>(&value), sizeof(T)});
    value = std::__detail::from_little_endian(value);
    return *this;
  }

  // 2. std::string (Cannot use string_view here as we need memory allocation)
  BinaryReader &operator>>(String &str) {
    size_t size = 0;
    *this >> size;

    str.resize(size);
    if (size > 0) {
      stream.read({reinterpret_cast<byte *>(str.data()), size});
    }
    return *this;
  }

  // 3. std::span (Reads into an existing, pre-allocated buffer)
  template <typename T>
    requires std::is_arithmetic_v<T> || std::is_enum_v<T>
  BinaryReader &operator>>(Span<T> sp) {
    size_t size = 0;
    *this >> size;

    if (size != sp.size()) {
      throw std::runtime_error("BinaryReader: Span size mismatch during read.");
    }

    if (size > 0) {
      if constexpr (std::endian::native == std::endian::little || sizeof(T) == 1) {
        // Fast path: Bulk read
        stream.read({reinterpret_cast<byte *>(sp.data()), size * sizeof(T)});
      } else {
        // Slow path: Read and swap each element
        for (auto &elem : sp) {
          *this >> elem;
        }
      }
    }
    return *this;
  }

  // 4. std::vector
  template <typename T>
    requires std::is_arithmetic_v<T> || std::is_enum_v<T>
  BinaryReader &operator>>(Vec<T> &vec) {
    size_t size = 0;
    *this >> size;

    vec.resize(size);
    // Create a span over the resized vector and delegate the reading logic
    if (size > 0) {
      // Trick: we bypass the size check by not calling operator>> on the span directly
      // since we just read the size. We call a private/inline loop.
      if constexpr (std::endian::native == std::endian::little || sizeof(T) == 1) {
        stream.read({reinterpret_cast<byte *>(vec.data()), size * sizeof(T)});
      } else {
        for (auto &elem : vec) {
          *this >> elem;
        }
      }
    }
    return *this;
  }
};