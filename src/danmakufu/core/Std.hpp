#pragma once

// The engine's prelude: the vocabulary nearly every file uses. Engine files get it, core/Containers.hpp and
// core/Ranges.hpp from the precompiled header (tools/cmake/PrecompiledHeaders.cmake) without including them:
//   core/Containers.hpp  HashMap, BTreeMap, HashSet, BTreeSet, LinkedList, BitArray, findOptional
//   core/Ranges.hpp      <algorithm>, <ranges>, and the ranges:: / views:: aliases
// The rest lives in topic headers next to this one, each included by the files that use it:
//   core/Functional.hpp  Ref, ConstRef, Action, Func, overloaded
//   core/Sync.hpp        Mutex, Lock, Atomic*
//   core/Time.hpp        stdch::, Clock, chrono literals, monotonicNanoseconds
//   core/Singleton.hpp   Singleton
//   core/Macros.hpp      nameof, GETTER, SETTER, PROPERTY

#include <array>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <filesystem>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace danmakufu {
//==============================================================================
// Rust-style type aliases
//==============================================================================
//--------------------------------------------------------------------------
// Primitive integer types
//--------------------------------------------------------------------------
using i8 = int8_t;
using i16 = int16_t;
using i32 = int32_t;
using i64 = int64_t;
using u8 = uint8_t;
using u16 = uint16_t;
using u32 = uint32_t;
using u64 = uint64_t;
using isize = std::ptrdiff_t;
using usize = std::size_t;
using f32 = float;
using f64 = double;
using byte = uint8_t;
using cbyte = uint8_t; // C-style byte (for APIs that use it), not const byte

//--------------------------------------------------------------------------
// Ownership / pointer types
//   Box<T>  — unique ownership  (std::unique_ptr)
//   Rc<T>   — shared ownership  (std::shared_ptr; the ref-count is atomic)
//   Weak<T> — non-owning reference to an Rc
//--------------------------------------------------------------------------
template <class T, class D = std::default_delete<T>> using Box = std::unique_ptr<T, D>;
template <class T> using Rc = std::shared_ptr<T>;
template <class T> using Weak = std::weak_ptr<T>;

#define MOVE(x) std::move(x)

//--------------------------------------------------------------------------
// Option / Result
//   Option<T>    — optional value        (std::optional)
//   Result<T, E> — value or error        (std::expected, C++23)
//--------------------------------------------------------------------------
template <class T> using Option = std::optional<T>;
inline constexpr auto None = std::nullopt;

template <class T, class E> using Result = std::expected<T, E>;
template <typename E> using Err = std::unexpected<E>;

//--------------------------------------------------------------------------
// Strings, sequences and paths
//   Str    — non-owning string view  (&str in Rust)
//   String — owned string            (String in Rust)
//--------------------------------------------------------------------------
using Str = std::string_view;
using String = std::string;

template <class T> using Vec = std::vector<T>;
template <class T, size_t Size> using Array = std::array<T, Size>;
template <class T, size_t Size = std::dynamic_extent> using Span = std::span<T, Size>;
template <class T, size_t Size = std::dynamic_extent> using ReadOnlySpan = std::span<const T, Size>;
template <class First, class Second = First> using Pair = std::pair<First, Second>;

namespace fs = std::filesystem;
using path_t = fs::path;

//--------------------------------------------------------------------------
// Enums and integer comparisons
//--------------------------------------------------------------------------
namespace {
template <typename T>
concept IntegralOrEnum = std::is_integral_v<T> || std::is_enum_v<T>;

template <typename T> constexpr auto to_value(T val) {
  if constexpr (std::is_enum_v<T>) {
    return std::to_underlying(val);
  } else {
    return val;
  }
}
} // namespace
} // namespace danmakufu

namespace std {
template <bool ExclusiveUpper = false,
          danmakufu::IntegralOrEnum T, danmakufu::IntegralOrEnum U, danmakufu::IntegralOrEnum V>
constexpr bool is_between(T val, U low, V high) {
  if constexpr (ExclusiveUpper) {
    return std::cmp_greater_equal(danmakufu::to_value(val), danmakufu::to_value(low)) &&
           std::cmp_less(danmakufu::to_value(val), danmakufu::to_value(high));
  }
  return std::cmp_greater_equal(danmakufu::to_value(val), danmakufu::to_value(low)) &&
         std::cmp_less_equal(danmakufu::to_value(val), danmakufu::to_value(high));
}
} // namespace std

namespace danmakufu {
// +e is a scoped enum's underlying value
template <typename T>
  requires std::is_scoped_enum_v<T>
constexpr auto operator+(T e) noexcept {
  return std::to_underlying(e);
}
} // namespace danmakufu
