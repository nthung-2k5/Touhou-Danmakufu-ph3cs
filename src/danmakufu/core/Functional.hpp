#pragma once

#include "danmakufu/core/Std.hpp"

#include <functional>

namespace danmakufu {
template <class T> using Ref = std::reference_wrapper<T>;
template <class T> using ConstRef = std::reference_wrapper<const T>;

// C#-style callable types
template <typename... Args> using Action = std::function<void(Args...)>;
template <typename R, typename... Args> using Func = std::function<R(Args...)>;

// A visitor from lambdas: std::visit(overloaded{[](int) {...}, [](float) {...}}, v)
template <class... Ts> struct overloaded : Ts... {
  using Ts::operator()...;
};
} // namespace danmakufu
