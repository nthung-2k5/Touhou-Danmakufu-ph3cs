#pragma once
#define CORRADE_STRUCTURED_BINDINGS
#include "external/MagnumMath.hpp"

// NOLINTBEGIN(readability-identifier-naming)
namespace Magnum::Math {
constexpr Magnum::Deg NormalizeAngle(const Magnum::Deg degrees) {
  const float angle = std::fmod(static_cast<float>(degrees), 360.f);
  return Deg(angle < 0.f ? angle + 360.f : angle);
}

constexpr Magnum::Rad NormalizeAngle(const Magnum::Rad radians) {
  const float angle = std::fmod(static_cast<float>(radians), Magnum::Constants::tau());
  return Magnum::Rad(angle < 0.f ? angle + Magnum::Constants::tau() : angle);
}

constexpr Magnum::Deg AngleDifference(const Magnum::Deg a, const Magnum::Deg b) {
  const float dist = static_cast<float>(NormalizeAngle(Deg(b - a)));
  return Deg(dist > 180.f ? dist - 360.f : dist);
}

constexpr Magnum::Rad AngleDifference(const Magnum::Rad a, const Magnum::Rad b) {
  const float dist = static_cast<float>(NormalizeAngle(Rad(b - a)));
  return Rad(dist > Magnum::Constants::tau() ? dist - Magnum::Constants::tau() : dist);
}

template <typename T>
  requires std::is_arithmetic_v<T>
constexpr T HypotSq(T x, T y) noexcept {
  return x * x + y * y;
}

constexpr void Rotate2D(Span<float, 2> pos, const float s, const float c) {
  const float x = pos[0] * c - pos[1] * s;
  const float y = pos[0] * s + pos[1] * c;
  pos[0] = x;
  pos[1] = y;
}

constexpr void Rotate2D(Magnum::Vector2 &pos, const float s, const float c) {
  const float x = pos.x() * c - pos.y() * s;
  const float y = pos.x() * s + pos.y() * c;
  pos.x() = x;
  pos.y() = y;
}

constexpr void Rotate2D(Magnum::Vector2 &pos, const Magnum::Rad ang, const Magnum::Vector2 &origin) {
  auto [sin, cos] = sincos(ang);
  pos -= origin;
  Rotate2D(pos, sin, cos);
  pos += origin;
}

constexpr void Rotate2D(Magnum::Vector2 &pos, const Magnum::Deg ang, const Magnum::Vector2 &origin) {
  auto [sin, cos] = sincos(ang);
  pos -= origin;
  Rotate2D(pos, sin, cos);
  pos += origin;
}

constexpr void Rotate2D(const Span<float, 2> pos, const Magnum::Deg ang, const Magnum::Vector2 &origin) {
  Vector2 posVec{pos[0], pos[1]};
  Rotate2D(posVec, ang, origin);
}

constexpr void Rotate2D(const Span<float, 2> pos, const Magnum::Rad ang, const Magnum::Vector2 &origin) {
  Vector2 posVec{pos[0], pos[1]};
  Rotate2D(posVec, ang, origin);
}

constexpr void Rotate2D(Magnum::Vector2 &pos, Magnum::Vector2 &sc) { Rotate2D(pos, sc[0], sc[1]); }

constexpr void Rotate2D(const Span<float, 2> pos, Magnum::Vector2 &sc) { Rotate2D(pos, sc[0], sc[1]); }

template <std::unsigned_integral T> constexpr T CeilBase(T val, T base) noexcept {
  if (val == 0 || base == 0) return 0;
  return (val + base - 1) / base * base;
}

namespace Lerp {
enum class Type : uint8_t {
  Linear,
  Smooth,
  Smoother,
  Accelerate, // Quad In
  Decelerate, // Quad Out
  CubicIn,
  CubicOut,
  SineIn,
  SineOut
};

template <typename T, std::floating_point L = float> using FuncLerp = T (*)(const T &, const T &, L);

// Differentials calculate the rate of change of the scalar 'x', so they only need 'L'
template <std::floating_point L = float> using FuncLerpDiff = L (*)(L);

// Concept to ensure T can be mathematically interpolated
template <typename T, typename L>
concept Interpolatable = requires(T a, T b, L t) {
  { a + (b - a) * t } -> std::convertible_to<T>;
};

// Base precision lerp: Uses C++20 exact std::lerp for floats, fallback for vectors/structs
template <typename T, std::floating_point L = float>
  requires Interpolatable<T, L>
constexpr T BaseLerp(const T &a, const T &b, L t) {
  if constexpr (std::is_floating_point_v<T> && std::is_same_v<T, L>) {
    return std::lerp(a, b, t);
  } else {
    return a + (b - a) * t;
  }
}

// --- Easing Interpolations ---

template <typename T, std::floating_point L = float>
  requires Interpolatable<T, L>
constexpr T Linear(const T &a, const T &b, L x) {
  return BaseLerp(a, b, x);
}

template <typename T, std::floating_point L = float>
  requires Interpolatable<T, L>
constexpr T Smooth(const T &a, const T &b, L x) {
  return BaseLerp(a, b, x * x * (L(3) - L(2) * x));
}

template <typename T, std::floating_point L = float>
  requires Interpolatable<T, L>
constexpr T Smoother(const T &a, const T &b, L x) {
  return BaseLerp(a, b, x * x * x * (x * (x * L(6) - L(15)) + L(10)));
}

template <typename T, std::floating_point L = float>
  requires Interpolatable<T, L>
constexpr T Accelerate(const T &a, const T &b, L x) {
  return BaseLerp(a, b, x * x);
}

template <typename T, std::floating_point L = float>
  requires Interpolatable<T, L>
constexpr T Decelerate(const T &a, const T &b, L x) {
  return BaseLerp(a, b, L(1) - (L(1) - x) * (L(1) - x));
}

template <typename T, std::floating_point L = float>
  requires Interpolatable<T, L>
constexpr T CubicIn(const T &a, const T &b, L x) {
  return BaseLerp(a, b, x * x * x);
}

template <typename T, std::floating_point L = float>
  requires Interpolatable<T, L>
constexpr T CubicOut(const T &a, const T &b, L x) {
  L inv = L(1) - x;
  return BaseLerp(a, b, L(1) - inv * inv * inv);
}

template <typename T, std::floating_point L = float>
  requires Interpolatable<T, L>
constexpr T SineIn(const T &a, const T &b, L x) {
  L t = L(1) - std::cos(x * std::numbers::pi_v<L> / L(2));
  return BaseLerp(a, b, t);
}

template <typename T, std::floating_point L = float>
  requires Interpolatable<T, L>
constexpr T SineOut(const T &a, const T &b, L x) {
  L t = std::sin(x * std::numbers::pi_v<L> / L(2));
  return BaseLerp(a, b, t);
}

// --- Differentials (Derivatives) ---

template <std::floating_point L = float> constexpr L DifferentialLinear(L /*unused*/) { return L(1); }

template <std::floating_point L = float> constexpr L DifferentialSmooth(L x) { return L(6) * x * (L(1) - x); }

template <std::floating_point L = float> constexpr L DifferentialSmoother(L x) {
  return L(30) * x * x * (x * x - L(2) * x + L(1));
}

template <std::floating_point L = float> constexpr L DifferentialAccelerate(L x) { return L(2) * x; }

template <std::floating_point L = float> constexpr L DifferentialDecelerate(L x) { return L(2) * (L(1) - x); }

template <std::floating_point L = float> constexpr L DifferentialCubicIn(L x) { return L(3) * x * x; }

template <std::floating_point L = float> constexpr L DifferentialCubicOut(L x) {
  L inv = L(1) - x;
  return L(3) * inv * inv;
}

template <std::floating_point L = float> constexpr L DifferentialSineIn(L x) {
  return std::numbers::pi_v<L> / L(2) * std::sin(x * std::numbers::pi_v<L> / L(2));
}

template <std::floating_point L = float> constexpr L DifferentialSineOut(L x) {
  return std::numbers::pi_v<L> / L(2) * std::cos(x * std::numbers::pi_v<L> / L(2));
}

// --- Dispatchers ---

template <typename T, std::floating_point L = float> constexpr FuncLerp<T, L> GetFunc(const Type type) {
  switch (type) {
  case Type::Linear:
    return Linear<T, L>;
  case Type::Smooth:
    return Smooth<T, L>;
  case Type::Smoother:
    return Smoother<T, L>;
  case Type::Accelerate:
    return Accelerate<T, L>;
  case Type::Decelerate:
    return Decelerate<T, L>;
  case Type::CubicIn:
    return CubicIn<T, L>;
  case Type::CubicOut:
    return CubicOut<T, L>;
  case Type::SineIn:
    return SineIn<T, L>;
  case Type::SineOut:
    return SineOut<T, L>;
  }
  std::unreachable();
}

template <std::floating_point L = float> constexpr FuncLerpDiff<L> GetFuncDifferential(const Type type) {
  switch (type) {
  case Type::Linear:
    return DifferentialLinear<L>;
  case Type::Smooth:
    return DifferentialSmooth<L>;
  case Type::Smoother:
    return DifferentialSmoother<L>;
  case Type::Accelerate:
    return DifferentialAccelerate<L>;
  case Type::Decelerate:
    return DifferentialDecelerate<L>;
  case Type::CubicIn:
    return DifferentialCubicIn<L>;
  case Type::CubicOut:
    return DifferentialCubicOut<L>;
  case Type::SineIn:
    return DifferentialSineIn<L>;
  case Type::SineOut:
    return DifferentialSineOut<L>;
  }
  std::unreachable();
}
}; // namespace Lerp
} // namespace Magnum::Math

using namespace Magnum;

// NOLINTEND(readability-identifier-naming)