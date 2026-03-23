#pragma once
// C++23 module interface for the engine prelude.
//
// New code should use:   import prelude;
// Legacy code still uses: #include "pch.h"
//
// Migration strategy:
//   - Platform/DirectX/third-party headers that are not yet modularized live in
//     the global module fragment (before `export module prelude`).  They are
//     included the old-fashioned way and their names are not automatically
//     exported, but they are available to any translation unit that also
//     includes the same headers or reaches them via pch.h.
//   - The C++ Standard Library is consumed via `import std;` (C++23 §15.8).
//   - `export { using namespace types; }` makes the Rust-style aliases available
//     to every importer of this module without an extra `using` statement.
//
// Third-party headers that contain macros or implementation details are left in
// pch.h until each migration phase replaces them:
//   Phase 2  — miniaudio replaces dsound.h / vorbis headers
//   Phase 3  — SDL3 replaces windows.h windowing surface + dinput.h
//   Phase 4  — glbinding replaces d3d9.h / d3dx9.h
//   Phase 1  — zstd replaces zlib.h
#include <bits/stdc++.h>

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

//--------------------------------------------------------------------------
// Ownership / pointer types
//   Box<T>  — unique ownership  (std::unique_ptr)
//   Rc<T>   — shared ownership, signals single-threaded intent
//   Arc<T>  — shared ownership, signals thread-safe intent
//             (both map to std::shared_ptr; the ref-count IS atomic in std)
//   Weak<T> — non-owning reference to an Arc/Rc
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

#ifdef __cpp_lib_expected
template <class T, class E> using Result = std::expected<T, E>;
#endif

//--------------------------------------------------------------------------
// String types
//   Str / WStr     — non-owning string views  (&str in Rust)
//   String / WString — owned strings          (String in Rust)
//--------------------------------------------------------------------------
using Str = std::string_view;
using WStr = std::wstring_view;
using String = std::string;
using WString = std::wstring;

//--------------------------------------------------------------------------
// Container types
//--------------------------------------------------------------------------
template <class T> using Vec = std::vector<T>;
template <class K, class V> using HashMap = std::unordered_map<K, V>;
template <class K, class V> using BTreeMap = std::map<K, V>;
template <class T> using HashSet = std::unordered_set<T>;
template <class T> using BTreeSet = std::set<T>;
template <class T, std::size_t N> using Arr = std::array<T, N>;
template <class T> using Deque = std::deque<T>;
template <class T> using LinkedList = std::list<T>;

//--------------------------------------------------------------------------
// Atomic types
//--------------------------------------------------------------------------
using AtomicBool = std::atomic<bool>;
using AtomicI32 = std::atomic<int32_t>;
using AtomicU32 = std::atomic<uint32_t>;
using AtomicI64 = std::atomic<int64_t>;
using AtomicU64 = std::atomic<uint64_t>;
using AtomicISize = std::atomic<std::ptrdiff_t>;
using AtomicUSize = std::atomic<std::size_t>;

//--------------------------------------------------------------------------
// Synchronisation primitives
//   Mutex — recursive mutex (matches Rust Mutex<T> interior-mutability
//           semantics; recursive variant preserves existing Enter/Leave usage)
//--------------------------------------------------------------------------
using Mutex = std::mutex;

// -----------------------------------------------------------------------
// Exports
// -----------------------------------------------------------------------
// Chrono alias
namespace stdch = std::chrono;

namespace ranges = std::ranges;
namespace views = std::views;
// std::filesystem convenience alias used across the engine
namespace fs = std::filesystem;
using path_t = fs::path;

// C#-style type aliases
template <class T, size_t Size = std::dynamic_extent> using Span = std::span<T, Size>;
template <class T, size_t Size> using Array = std::array<T, Size>;
template <size_t Size> using BitArray = std::bitset<Size>;
template <class T, size_t Size = std::dynamic_extent> using ReadOnlySpan = std::span<const T, Size>;
template <typename... Args> using Action = std::function<void(Args...)>;
template <typename R, typename... Args> using Func = std::function<R(Args...)>;
using Exception = std::runtime_error;
using Regex = std::regex;
using Match = std::smatch;
using byte = uint8_t;
using sbyte = int8_t;

// Either it's gonna whoop my ass, or it won't, who knows? :)))
// using namespace Magnum;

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

namespace std {
template <bool ExclusiveUpper = false, IntegralOrEnum T, IntegralOrEnum U, IntegralOrEnum V>
constexpr bool is_between(T val, U low, V high) {
  if constexpr (ExclusiveUpper) {
    return std::cmp_greater_equal(::to_value(val), ::to_value(low)) && std::cmp_less(::to_value(val), ::to_value(high));
  }
  return std::cmp_greater_equal(::to_value(val), ::to_value(low)) &&
         std::cmp_less_equal(::to_value(val), ::to_value(high));
}

namespace numbers {
inline constexpr double tau = pi * 2;

template <typename _Tp> inline constexpr _Tp tau_v = pi_v<_Tp> * 2;
} // namespace numbers
} // namespace std

// What kind of sorcery is this???
template <typename T>
  requires std::is_scoped_enum_v<T>
constexpr auto operator+(T e) noexcept {
  return std::to_underlying(e);
}

using StringStream = std::stringstream;

// Java-style type aliases

//================================================================
// Singleton
template <class T>
// C++23: We can use std::is_final_v to enforce that T is not
// further inherited from, which preserves the Singleton property.
class Singleton {
protected:
  Singleton() = default;
  virtual ~Singleton() = default;

public:
  static T &instance()
    requires std::is_final_v<T>
  {
    static_assert(std::is_final_v<T>,
                  "Singleton<T> can only be instantiated with final classes to preserve the singleton property.");
    static T instance;
    return instance;
  }

  // Optional: Eager initialization method to ensure the singleton is created at a specific time.
  static void initialize() { instance(); }

  Singleton(const Singleton &) = delete;
  Singleton &operator=(const Singleton &) = delete;
  Singleton(Singleton &&) = delete;
  Singleton &operator=(Singleton &&) = delete;
};

// Concept to ensure T is derived from Singleton<T>
template <typename T>
concept IsSingleton = std::is_base_of_v<Singleton<T>, T>;

#define SDL_PTR(type, name)                                                                                            \
  Box<type, decltype(&SDL_free)> name{nullptr, SDL_free};                                                              \
  name.reset

#define DECL_PIMPL                                                                                                     \
  struct Impl;                                                                                                         \
  std::unique_ptr<Impl> impl;

#define MAKE_ARRAY(name, type) auto name = std::to_array<type>
#define MEYERS_SINGLETON(classname)                                                                                    \
                                                                                                                       \
public:                                                                                                                \
  static classname &instance() {                                                                                       \
    static_assert(std::is_final_v<classname>,                                                                          \
                  "Singleton can only be instantiated with final classes to preserve the singleton property.");        \
    static classname instance;                                                                                         \
    return instance;                                                                                                   \
  }                                                                                                                    \
                                                                                                                       \
  classname(const classname &) = delete;                                                                               \
  classname(classname &&) = delete;                                                                                    \
                                                                                                                       \
  classname &operator=(const classname &) = delete;                                                                    \
  classname &operator=(classname &&) = delete;                                                                         \
                                                                                                                       \
private:                                                                                                               \
  classname()

#define nameof(x) #x
