#pragma once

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

template <class T, class E> using Result = std::expected<T, E>;
template <typename E> using Err = std::unexpected<E>;

//--------------------------------------------------------------------------
// String types
//   Str / WStr     — non-owning string views  (&str in Rust)
//   String / WString — owned strings          (String in Rust)
//--------------------------------------------------------------------------
using Str = std::string_view;
using String = std::string;

using WStr = std::wstring_view;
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
template <class First, class Second> using Pair = std::pair<First, Second>;
template <class T> using Ref = std::reference_wrapper<T>;
template <class T> using ConstRef = std::reference_wrapper<const T>;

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
using AtomicF32 = std::atomic<float>;
using AtomicF64 = std::atomic<double>;

//--------------------------------------------------------------------------
// Synchronisation primitives
//   Mutex — recursive mutex (matches Rust Mutex<T> interior-mutability
//           semantics; recursive variant preserves existing Enter/Leave usage)
//--------------------------------------------------------------------------
using Mutex = std::mutex;
using Lock = std::scoped_lock<Mutex>;
using Condvar = std::condition_variable;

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
using Regex = std::regex;
using Match = std::smatch;
using byte = uint8_t;
using cbyte = uint8_t; // C-style byte (for APIs that use it), not const byte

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

#define FIND_OPTIONAL(mapType, valueType, returnType, transform, default)                                              \
  template <typename K, typename V> returnType findOptional(mapType<K, valueType> &map, const K &key) {                \
    if (auto it = map.find(key); it != map.end()) {                                                                    \
      return transform;                                                                                                \
    }                                                                                                                  \
                                                                                                                       \
    return default;                                                                                                       \
  }

FIND_OPTIONAL(BTreeMap, V, Option<Ref<V>>, Option(std::ref(it->second)), None)
FIND_OPTIONAL(BTreeMap, Rc<V>, Rc<V>, it->second, nullptr)
FIND_OPTIONAL(const BTreeMap, Rc<V>, Rc<V>, it->second, nullptr)
FIND_OPTIONAL(const BTreeMap, V, Option<ConstRef<V>>, Option(std::ref(it->second)), None)

FIND_OPTIONAL(HashMap, V, Option<Ref<V>>, Option(std::ref(it->second)), None)
FIND_OPTIONAL(HashMap, Rc<V>, Rc<V>, it->second, nullptr)
FIND_OPTIONAL(const HashMap, Rc<V>, Rc<V>, it->second, nullptr)
FIND_OPTIONAL(const HashMap, V, Option<ConstRef<V>>, Option(std::ref(it->second)), None)

#undef FIND_OPTIONAL

template <ranges::forward_range R, typename Predicate>
Option<Ref<ranges::range_value_t<R>>> findOptionalIf(R &range, Predicate pred) {
  auto it = ranges::find_if(range, pred);

  if (it != ranges::end(range)) {
    return std::ref(*it);
  }

  return None;
}

using StringStream = std::stringstream;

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
    static_assert(
        std::is_final_v<T>,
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

#define nameof(x) #x
