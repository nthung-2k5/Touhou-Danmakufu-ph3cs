#pragma once

// Pointer utilities
template<typename T> static constexpr void ptr_delete(T*& ptr) {
	delete ptr;
	ptr = nullptr;
}
template<typename T> static constexpr void ptr_delete_scalar(T*& ptr) {
	delete[] ptr;
	ptr = nullptr;
}
template<typename T> static constexpr void ptr_release(T*& ptr) {
	if (ptr)
		ptr->Release();
	ptr = nullptr;
}

//------------------------------------------------------------------------------

using std::unique_ptr;
using std::shared_ptr;
using std::weak_ptr;
#define uptr std::unique_ptr
#define sptr std::shared_ptr
#define wptr std::weak_ptr

#define scast(_ty, _p) static_cast<_ty>(_p)
#define rcast(_ty, _p) reinterpret_cast<_ty>(_p)
#define dcast(_ty, _p) dynamic_cast<_ty>(_p)
#define dptr_cast(_ty, _p) std::dynamic_pointer_cast<_ty>(_p)

using std::make_unique;
using std::make_shared;

//------------------------------------------------------------------------------

using std::optional;

//------------------------------------------------------------------------------

template<class T>
using optional_ref = std::optional<std::reference_wrapper<T>>;

template<typename T>
using unique_ptr_fd = std::unique_ptr<T, std::function<void(T*)>>;

//------------------------------------------------------------------------------

#define API_DEFINE_GET(_type, _name, _var) _type Get##_name() { return _var; }
#define API_DEFINE_SET(_type, _name, _var) void Set##_name(_type v) { _var = v; }
#define API_DEFINE_GETSET(_type, _name, _target) \
			API_DEFINE_GET(_type, _name, _target) \
			API_DEFINE_SET(_type, _name, _target)

#define LOCK_WEAK(_v, _p) if (auto _v = (_p).lock())

#define MOVE(x) std::move(x)

//==============================================================================
// Rust-style type aliases
// Opt in per-file with: using namespace types;
// pch.h includes "using namespace types;" globally.
//==============================================================================
namespace types {

	//--------------------------------------------------------------------------
	// Primitive integer types
	//--------------------------------------------------------------------------
	using i8    = int8_t;
	using i16   = int16_t;
	using i32   = int32_t;
	using i64   = int64_t;
	using u8    = uint8_t;
	using u16   = uint16_t;
	using u32   = uint32_t;
	using u64   = uint64_t;
	using isize = std::ptrdiff_t;
	using usize = std::size_t;
	using f32   = float;
	using f64   = double;

	//--------------------------------------------------------------------------
	// Ownership / pointer types
	//   Box<T>  — unique ownership  (std::unique_ptr)
	//   Rc<T>   — shared ownership, signals single-threaded intent
	//   Arc<T>  — shared ownership, signals thread-safe intent
	//             (both map to std::shared_ptr; the ref-count IS atomic in std)
	//   Weak<T> — non-owning reference to an Arc/Rc
	//--------------------------------------------------------------------------
	template<typename T>              using Box  = std::unique_ptr<T>;
	template<typename T>              using Rc   = std::shared_ptr<T>;
	template<typename T>              using Arc  = std::shared_ptr<T>;
	template<typename T>              using Weak = std::weak_ptr<T>;

	//--------------------------------------------------------------------------
	// Option / Result
	//   Option<T>    — optional value        (std::optional)
	//   Result<T, E> — value or error        (std::expected, C++23)
	//--------------------------------------------------------------------------
	template<typename T>              using Option = std::optional<T>;
#if defined(__cpp_lib_expected)
	template<typename T, typename E>  using Result = std::expected<T, E>;
#endif

	//--------------------------------------------------------------------------
	// String types
	//   Str / WStr     — non-owning string views  (&str in Rust)
	//   String / WString — owned strings          (String in Rust)
	//--------------------------------------------------------------------------
	using Str     = std::string_view;
	using WStr    = std::wstring_view;
	using String  = std::string;
	using WString = std::wstring;

	//--------------------------------------------------------------------------
	// Container types
	//--------------------------------------------------------------------------
	template<typename T>                          using Vec        = std::vector<T>;
	template<typename K, typename V>              using HashMap    = std::unordered_map<K, V>;
	template<typename K, typename V>              using BTreeMap   = std::map<K, V>;
	template<typename T>                          using HashSet    = std::unordered_set<T>;
	template<typename T>                          using BTreeSet   = std::set<T>;
	template<typename T, std::size_t N>           using Arr        = std::array<T, N>;
	template<typename T>                          using Deque      = std::deque<T>;
	template<typename T>                          using LinkedList = std::list<T>;

	//--------------------------------------------------------------------------
	// Atomic types
	//--------------------------------------------------------------------------
	using AtomicBool  = std::atomic<bool>;
	using AtomicI32   = std::atomic<int32_t>;
	using AtomicU32   = std::atomic<uint32_t>;
	using AtomicI64   = std::atomic<int64_t>;
	using AtomicU64   = std::atomic<uint64_t>;
	using AtomicISize = std::atomic<std::ptrdiff_t>;
	using AtomicUSize = std::atomic<std::size_t>;

	//--------------------------------------------------------------------------
	// Synchronisation primitives
	//   Mutex — recursive mutex (matches Rust Mutex<T> interior-mutability
	//           semantics; recursive variant preserves existing Enter/Leave usage)
	//--------------------------------------------------------------------------
	using Mutex = std::recursive_mutex;

} // namespace types

