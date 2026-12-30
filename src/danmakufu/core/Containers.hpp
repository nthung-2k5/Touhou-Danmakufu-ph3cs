#pragma once

#include "danmakufu/core/Functional.hpp"
#include "danmakufu/core/Ranges.hpp"
#include "danmakufu/core/Std.hpp"

#include <bitset>
#include <list>
#include <map>
#include <set>
#include <unordered_map>
#include <unordered_set>

namespace danmakufu {
// Hashes a String key so that a Str or a string literal finds an entry without building a String first
struct string_hash {
  using is_transparent = void;

  size_t operator()(const char *txt) const { return std::hash<Str>{}(txt); }
  size_t operator()(const Str txt) const { return std::hash<Str>{}(txt); }
  size_t operator()(const String &txt) const { return std::hash<String>{}(txt); }
};

namespace detail {
template <class K> struct HashOf {
  using type = std::hash<K>;
};
template <> struct HashOf<String> {
  using type = string_hash;
};
} // namespace detail

// Every map and set compares keys transparently (std::equal_to<>, std::less<>), and a String key hashes through
// string_hash: a map keyed by String is looked up with a Str without a copy
template <class K, class V> using HashMap = std::unordered_map<K, V, typename detail::HashOf<K>::type, std::equal_to<>>;
template <class K, class V> using BTreeMap = std::map<K, V, std::less<>>;
template <class T> using HashSet = std::unordered_set<T, typename detail::HashOf<T>::type, std::equal_to<>>;
template <class T> using BTreeSet = std::set<T, std::less<>>;
template <class T> using LinkedList = std::list<T>;
template <size_t Size> using BitArray = std::bitset<Size>;
} // namespace danmakufu

namespace std {
template <typename T> struct is_rc : std::false_type {};
template <typename V> struct is_rc<std::shared_ptr<V>> : std::true_type {};
template <typename T> inline constexpr bool is_rc_v = is_rc<T>::value;
} // namespace std

namespace danmakufu {
// The value under key: the Rc itself (null when absent) for a map of Rc, otherwise an Option of a reference to it
template <typename M, typename K> auto findOptional(M &map, const K &key) {
  auto it = map.find(key);
  bool found = it != map.end();

  using V = M::mapped_type;

  if constexpr (std::is_rc_v<V>) {
    return found ? it->second : nullptr;
  } else {
    using ReturnType = Option<std::conditional_t<std::is_const_v<M>, ConstRef<V>, Ref<V>>>;
    return found ? ReturnType(std::ref(it->second)) : None;
  }
}

// The first element matching pred, the same way as findOptional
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
} // namespace danmakufu
