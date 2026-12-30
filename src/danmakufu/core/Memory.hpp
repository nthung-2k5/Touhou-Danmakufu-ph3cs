#pragma once

namespace danmakufu {
namespace memory {

template <typename T>
concept unmanaged = std::is_standard_layout_v<T> && std::is_trivially_copyable_v<T>;

template <unmanaged T> constexpr auto asBytes(const T &value) noexcept {
  return ReadOnlySpan<byte, sizeof(T)>(reinterpret_cast<const byte *>(std::addressof(value)), sizeof(T));
}

template <unmanaged T> constexpr auto asBytes(const ReadOnlySpan<T> &span) noexcept {
  return ReadOnlySpan<byte>(reinterpret_cast<const byte *>(span.data()), span.size_bytes());
}

template <unmanaged T, size_t N> constexpr auto asBytes(const ReadOnlySpan<T, N> &span) noexcept {
  return ReadOnlySpan<byte, N * sizeof(T)>(reinterpret_cast<const byte *>(span.data()), span.size_bytes());
}

template <unmanaged T, size_t N> constexpr auto asBytes(const Array<T, N> &array) noexcept {
  return ReadOnlySpan<byte, N * sizeof(T)>(reinterpret_cast<const byte *>(array.data()), array.size() * sizeof(T));
}

template <unmanaged T> constexpr auto asBytes(const Vec<T> &vec) noexcept {
  return ReadOnlySpan<byte>(reinterpret_cast<const byte *>(vec.data()), vec.size() * sizeof(T));
}

constexpr ReadOnlySpan<byte> asBytes(const Str str) noexcept {
  return {reinterpret_cast<const byte *>(str.data()), str.size()};
}

template <unmanaged T> constexpr auto asWritableBytes(T &value) noexcept {
  return Span<byte, sizeof(T)>{reinterpret_cast<byte *>(std::addressof(value)), sizeof(T)};
}

template <unmanaged T> constexpr auto asWritableBytes(const Span<T> &span) noexcept {
  return Span<byte>{reinterpret_cast<byte *>(span.data()), span.size_bytes()};
}

template <unmanaged T, size_t N> constexpr auto asWritableBytes(const Span<T, N> &span) noexcept {
  return Span<byte, N * sizeof(T)>{reinterpret_cast<byte *>(span.data()), span.size_bytes()};
}

template <unmanaged T, size_t N> constexpr auto asWritableBytes(Array<T, N> &array) noexcept {
  return Span<byte, N * sizeof(T)>{reinterpret_cast<byte *>(array.data()), array.size() * sizeof(T)};
}

template <unmanaged T> constexpr auto asWritableBytes(Vec<T> &vec) noexcept {
  return Span<byte>{reinterpret_cast<byte *>(vec.data()), vec.size() * sizeof(T)};
}

constexpr Span<byte> asWritableBytes(String &str) noexcept {
  return {reinterpret_cast<byte *>(str.data()), str.size()};
}
} // namespace memory
} // namespace danmakufu
