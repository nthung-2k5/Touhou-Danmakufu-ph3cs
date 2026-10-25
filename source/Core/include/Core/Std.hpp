#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <bitset>
#include <chrono>
#include <concepts>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <expected>
#include <filesystem>
#include <functional>
#include <list>
#include <map>
#include <memory>
#include <mutex>
#include <numbers>
#include <optional>
#include <ranges>
#include <regex>
#include <set>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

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
template <class First, class Second = First> using Pair = std::pair<First, Second>;
template <class T> using Ref = std::reference_wrapper<T>;
template <class T> using ConstRef = std::reference_wrapper<const T>;

//--------------------------------------------------------------------------
// Specialized string container types (with heterogeneous lookup)
//--------------------------------------------------------------------------
template <class V> using SortedDictionary = std::map<String, V, std::less<>>;
using SortedStringSet = std::set<String, std::less<>>;

struct string_hash {
  using is_transparent = void; // Enables heterogeneous lookup

  size_t operator()(const char *txt) const { return std::hash<Str>{}(txt); }

  size_t operator()(const Str txt) const { return std::hash<Str>{}(txt); }

  size_t operator()(const String &txt) const { return std::hash<String>{}(txt); }
};

template <class V> using Dictionary = std::unordered_map<String, V, string_hash, std::equal_to<>>;
template <class V> using StringSet = std::unordered_set<String, string_hash, std::equal_to<>>;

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
//   Mutex — NON-recursive (std::mutex). Matches Rust Mutex<T> interior-
//           mutability semantics. Re-locking it on the same thread (e.g. a
//           helper that re-enters a public method that also locks) is a
//           self-deadlock, not a no-op - do not assume recursive acquire
//           is safe anywhere in this codebase.
//--------------------------------------------------------------------------
using Mutex = std::mutex;
using Lock = std::scoped_lock<Mutex>;
using Condvar = std::condition_variable;

// -----------------------------------------------------------------------
// Exports
// -----------------------------------------------------------------------
// Chrono alias
namespace stdch = std::chrono;
using Clock = stdch::steady_clock;

using namespace std::literals::chrono_literals;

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

template <class... Ts> struct overloaded : Ts... {
  using Ts::operator()...;
};

namespace std {

template <bool ExclusiveUpper = false, IntegralOrEnum T, IntegralOrEnum U, IntegralOrEnum V>
constexpr bool is_between(T val, U low, V high) {
  if constexpr (ExclusiveUpper) {
    return std::cmp_greater_equal(::to_value(val), ::to_value(low)) && std::cmp_less(::to_value(val), ::to_value(high));
  }
  return std::cmp_greater_equal(::to_value(val), ::to_value(low)) &&
         std::cmp_less_equal(::to_value(val), ::to_value(high));
}

template <typename T> struct is_rc : std::false_type {};

template <typename V> struct is_rc<Rc<V>> : std::true_type {};

template <typename T> inline constexpr bool is_rc_v = is_rc<T>::value;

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

template <typename M, typename K> auto findOptional(M &map, const K &key) {
  auto it = map.find(key);
  bool found = it != map.end();

  // Get the value type (the 'mapped_type' in std containers)
  using V = M::mapped_type;

  if constexpr (std::is_rc_v<V>) {
    return found ? it->second : nullptr;
  } else {
    using ReturnType = Option<std::conditional_t<std::is_const_v<M>, ConstRef<V>, Ref<V>>>;
    return found ? ReturnType(std::ref(it->second)) : None;
  }
}

template <ranges::forward_range R, typename Predicate> auto findOptionalIf(R &range, Predicate pred) {
  auto it = ranges::find_if(range, pred);
  bool found = it != ranges::end(range);

  using T = ranges::range_value_t<R>;

  if constexpr (std::is_rc_v<T>) {
    return found ? *it : nullptr;
  } else {
    return found ? Option<Ref<T>>{std::ref(*it)} : None;
  }
}

using StringStream = std::stringstream;

//================================================================
// Singleton
template <typename T>
concept HasInitialize = requires { &T::initialize; } || requires(T t) { t.initialize; };

// Monotonic high-resolution clock in nanoseconds.
inline uint64_t monotonicNanoseconds() {
  return static_cast<uint64_t>(
    std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count()
  );
}

template <class T> class Singleton {
protected:
  Singleton() = default;
  virtual ~Singleton() = default;

public:
  static T &instance()
    requires std::is_final_v<T>
  {
    static_assert(
      std::is_final_v<T>, "Singleton<T> can only be instantiated with final classes to preserve the singleton property."
    );
    static T instance;
    return instance;
  }

  // Optional: Eager initialization method to ensure the singleton is created at a specific time.
  // static void initialize()
  //   requires(!HasInitialize<T>)
  // {
  //   instance();
  // }

  Singleton(const Singleton &) = delete;
  Singleton &operator=(const Singleton &) = delete;
  Singleton(Singleton &&) = delete;
  Singleton &operator=(Singleton &&) = delete;
};

#define nameof(x) #x

#define GETTER(methodName, propertyName)                                                                               \
  auto methodName() const { return propertyName; }
#define SETTER(methodName, propertyName)                                                                               \
  void methodName(auto value) { propertyName = value; }

#define PROPERTY(methodName, propertyName)                                                                             \
  GETTER(methodName, propertyName)                                                                                     \
  SETTER(methodName, propertyName)
