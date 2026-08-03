#pragma once
#define CORRADE_STRUCTURED_BINDINGS
#include <Magnum/MagnumMath.hpp>

// NOLINTBEGIN(readability-identifier-naming)
namespace Math {
using namespace Magnum;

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
} // namespace Math

// using namespace Magnum;

inline float operator*(const Magnum::Rad &rad) { return static_cast<float>(rad); }

inline float operator*(const Magnum::Deg &rad) { return static_cast<float>(rad); }

#define GLM_FORCE_DEPTH_ZERO_TO_ONE
#define GLM_FORCE_LEFT_HANDED
#include <glm/glm.hpp>

namespace glm {

// Constrain the template to valid numeric types using C++ concepts
template <typename T, qualifier Q = defaultp>
  requires(std::integral<T> || std::floating_point<T>)
struct trect {
  using value_type = T;
  using vec_type = vec<2, T, Q>;

  // Core data members
  vec_type position{0};
  vec_type size{0};

  // --- 1. Constructors ---
  constexpr trect() noexcept = default;

  constexpr trect(T x, T y, T width, T height) noexcept : position(x, y), size(width, height) {}

  constexpr trect(vec_type const &pos, vec_type const &sz) noexcept : position(pos), size(sz) {}

  // Type conversion constructor (e.g., converting double rect to int rect)
  template <typename U, qualifier P>
  constexpr explicit trect(trect<U, P> const &rhs) noexcept : position(rhs.position), size(rhs.size) {}

  // --- 2. Extents & Boundaries ---
  [[nodiscard]] constexpr T x() const noexcept { return position.x; }

  [[nodiscard]] constexpr T y() const noexcept { return position.y; }

  [[nodiscard]] constexpr T width() const noexcept { return size.x; }

  [[nodiscard]] constexpr T height() const noexcept { return size.y; }

  [[nodiscard]] constexpr vec_type min() const noexcept { return position; }

  [[nodiscard]] constexpr vec_type max() const noexcept { return position + size; }

  [[nodiscard]] constexpr vec_type center() const noexcept { return position + size / static_cast<T>(2); }

  [[nodiscard]] constexpr vec_type bottom_left() const noexcept { return position; }

  [[nodiscard]] constexpr vec_type bottom_right() const noexcept { return {position.x + size.x, position.y}; }

  [[nodiscard]] constexpr vec_type top_left() const noexcept { return {position.x, position.y + size.y}; }

  [[nodiscard]] constexpr vec_type top_right() const noexcept { return position + size; }

  // --- 3. Properties ---
  [[nodiscard]] constexpr T area() const noexcept { return size.x * size.y; }

  [[nodiscard]] constexpr T perimeter() const noexcept { return (size.x + size.y) * static_cast<T>(2); }

  [[nodiscard]] constexpr bool empty() const noexcept { return size.x <= 0 || size.y <= 0; }

  // --- 4. Spatial Queries ---
  [[nodiscard]] constexpr bool contains(vec_type const &point) const noexcept {
    return point.x >= min().x && point.x <= max().x && point.y >= min().y && point.y <= max().y;
  }

  [[nodiscard]] constexpr bool contains(trect const &other) const noexcept {
    return other.min().x >= min().x && other.max().x <= max().x && other.min().y >= min().y && other.max().y <= max().y;
  }

  [[nodiscard]] constexpr bool intersects(trect const &other) const noexcept {
    return !(other.max().x <= min().x || other.min().x >= max().x || other.max().y <= min().y ||
             other.min().y >= max().y);
  }

  // --- 5. Constructive Geometry ---
  [[nodiscard]] constexpr trect intersection(trect const &other) const noexcept {
    vec_type const new_min = glm::max(min(), other.min());
    vec_type const new_max = glm::min(max(), other.max());
    vec_type const new_size = new_max - new_min;

    if (new_size.x <= 0 || new_size.y <= 0) {
      return trect{vec_type{0}, vec_type{0}};
    }
    return trect{new_min, new_size};
  }

  [[nodiscard]] constexpr trect merge(trect const &other) const noexcept {
    if (empty()) return other;
    if (other.empty()) return *this;

    vec_type const new_min = glm::min(min(), other.min());
    vec_type const new_max = glm::max(max(), other.max());
    return trect{new_min, new_max - new_min};
  }

  // --- 6. Modifiers ---
  constexpr trect &translate(vec_type const &offset) noexcept {
    position += offset;
    return *this;
  }

  constexpr trect &scale(vec_type const &factor) noexcept {
    vec_type const c = center();
    size *= factor;
    position = c - size / static_cast<T>(2);
    return *this;
  }

  constexpr trect &expand(vec_type const &padding) noexcept {
    position -= padding;
    size += padding * static_cast<T>(2);
    return *this;
  }

  constexpr trect &expand(T padding) noexcept { return expand(vec_type{padding}); }

  // --- 7. Operators ---
  // C++20/23 defaulted equality operator automatically implements `==` and `!=`
  [[nodiscard]] constexpr bool operator==(trect const &rhs) const noexcept = default;
};

// --- 8. Standard GLM Typedefs ---
using rect = trect<float>;
using drect = trect<double>;
using irect = trect<int>;
using urect = trect<unsigned int>;

using i8rect = trect<i8>;
using u8rect = trect<u8>;
using i16rect = trect<i16>;
using u16rect = trect<u16>;
using i32rect = trect<i32>;
using u32rect = trect<u32>;
using i64rect = trect<i64>;
using u64rect = trect<u64>;

// --- 1. Concepts & Traits ---
// Restrict to the requested floating point and unsigned integer types
template <typename T>
concept ColorComponent = std::same_as<T, float> || std::same_as<T, double> || std::same_as<T, u8> ||
                         std::same_as<T, u16>;

template <ColorComponent T> [[nodiscard]] consteval T color_max_value() noexcept {
  if constexpr (std::floating_point<T>)
    return static_cast<T>(1.0);
  else
    return std::numeric_limits<T>::max();
}

template <ColorComponent Dst, ColorComponent Src> [[nodiscard]] constexpr Dst convert_color_component(Src c) noexcept {
  if constexpr (std::is_same_v<Dst, Src>) {
    return c;
  } else if constexpr (std::floating_point<Dst> && std::floating_point<Src>) {
    return static_cast<Dst>(c);
  } else if constexpr (std::integral<Dst> && std::integral<Src>) {
    // Precise scaling between u8 and u16
    if constexpr (sizeof(Dst) > sizeof(Src))
      return static_cast<Dst>(c) * 257;
    else
      return static_cast<Dst>(c / 257);
  } else if constexpr (std::floating_point<Dst> && std::integral<Src>) {
    // Int to Float: map [0, max] to [0.0, 1.0]
    return static_cast<Dst>(c) / static_cast<Dst>(color_max_value<Src>());
  } else if constexpr (std::integral<Dst> && std::floating_point<Src>) {
    // Float to Int: clamp [0.0, 1.0] and map to [0, max]
    Dst const max_val = color_max_value<Dst>();
    Src const clamped = glm::clamp(c, static_cast<Src>(0.0), static_cast<Src>(1.0));
    return static_cast<Dst>(clamped * static_cast<Src>(max_val));
  }

  std::unreachable();
}

// --- 2. Color Struct ---
template <length_t L, ColorComponent T, qualifier Q = defaultp>
  requires(L == 3 || L == 4)
struct tcolor {
  using value_type = T;
  using vec_type = vec<L, T, Q>;

  vec_type value;

  // --- 3. Constructors ---
  constexpr tcolor() noexcept : value(0) {}

  // Uniform fill (sets RGB to scalar. If RGBA, sets Alpha to solid/max)
  constexpr explicit tcolor(T scalar) noexcept {
    if constexpr (L == 3) {
      value = vec_type(scalar);
    } else {
      value = vec_type(scalar, scalar, scalar, color_max_value<T>());
    }
  }

  // 3-Component RGB Constructor
  constexpr tcolor(T r, T g, T b) noexcept
    requires(L == 3)
      : value(r, g, b) {}

  // 3-Component mapped to 4-Component (Auto-fills solid alpha)
  constexpr tcolor(T r, T g, T b) noexcept
    requires(L == 4)
      : value(r, g, b, color_max_value<T>()) {}

  // 4-Component RGBA Constructor
  constexpr tcolor(T r, T g, T b, T a) noexcept
    requires(L == 4)
      : value(r, g, b, a) {}

  // Constructor from GLM vector
  constexpr explicit tcolor(vec_type const &v) noexcept : value(v) {}

  // Cross-Type and Cross-Length Conversion Constructor
  template <length_t OL, ColorComponent OT, qualifier OQ>
  constexpr explicit tcolor(tcolor<OL, OT, OQ> const &rhs) noexcept {
    value.r = convert_color_component<T>(rhs.r());
    value.g = convert_color_component<T>(rhs.g());
    value.b = convert_color_component<T>(rhs.b());

    if constexpr (L == 4) {
      if constexpr (OL == 4)
        value.a = convert_color_component<T>(rhs.a());
      else
        value.a = color_max_value<T>(); // Solid alpha if upgrading vec3 to vec4
    }
  }

  // --- 4. Accessors & Swizzling ---
  [[nodiscard]] constexpr T &r() noexcept { return value.x; }

  [[nodiscard]] constexpr T const &r() const noexcept { return value.x; }

  [[nodiscard]] constexpr T &g() noexcept { return value.y; }

  [[nodiscard]] constexpr T const &g() const noexcept { return value.y; }

  [[nodiscard]] constexpr T &b() noexcept { return value.z; }

  [[nodiscard]] constexpr T const &b() const noexcept { return value.z; }

  [[nodiscard]] constexpr T &a() noexcept
    requires(L == 4)
  {
    return value.w;
  }

  [[nodiscard]] constexpr T const &a() const noexcept
    requires(L == 4)
  {
    return value.w;
  }

  [[nodiscard]] constexpr tcolor<3, T, Q> rgb() const noexcept { return tcolor<3, T, Q>{value.x, value.y, value.z}; }

  // --- 5. Color Utilities ---
  [[nodiscard]] constexpr T luminance() const noexcept {
    // Standard Rec. 709 (sRGB) luminance coefficients
    if constexpr (std::floating_point<T>) {
      return static_cast<T>(0.2126) * r() + static_cast<T>(0.7152) * g() + static_cast<T>(0.0722) * b();
    } else {
      // Compute in float to prevent integer overflow/truncation errors, then convert back
      float const luma = 0.2126f * static_cast<float>(r()) + 0.7152f * static_cast<float>(g()) +
                         0.0722f * static_cast<float>(b());
      return static_cast<T>(round(luma));
    }
  }

  [[nodiscard]] constexpr tcolor invert() const noexcept {
    tcolor res;
    T const max_val = color_max_value<T>();
    res.r() = max_val - r();
    res.g() = max_val - g();
    res.b() = max_val - b();
    if constexpr (L == 4) res.a() = a(); // Preserve alpha during inversion
    return res;
  }

  // --- 6. Operators ---
  [[nodiscard]] constexpr bool operator==(tcolor const &) const noexcept = default;

  constexpr tcolor &operator+=(tcolor const &rhs) noexcept {
    value += rhs.value;
    return *this;
  }

  constexpr tcolor &operator-=(tcolor const &rhs) noexcept {
    value -= rhs.value;
    return *this;
  }

  constexpr tcolor &operator*=(tcolor const &rhs) noexcept {
    value *= rhs.value;
    return *this;
  } // Color modulation

  constexpr tcolor &operator*=(T scalar) noexcept {
    value *= scalar;
    return *this;
  }

  constexpr tcolor &operator/=(T scalar) noexcept {
    value /= scalar;
    return *this;
  }

  // Implicit cast to GLM vector to ensure seamless compatibility with GLM functions
  [[nodiscard]] explicit(false) constexpr operator vec_type() const noexcept { return value; }
};

// Non-member operators
template <length_t L, ColorComponent T, qualifier Q>
[[nodiscard]] constexpr tcolor<L, T, Q> operator+(tcolor<L, T, Q> lhs, tcolor<L, T, Q> const &rhs) noexcept {
  return lhs += rhs;
}

template <length_t L, ColorComponent T, qualifier Q>
[[nodiscard]] constexpr tcolor<L, T, Q> operator*(tcolor<L, T, Q> lhs, tcolor<L, T, Q> const &rhs) noexcept {
  return lhs *= rhs;
}

template <length_t L, ColorComponent T, qualifier Q>
[[nodiscard]] constexpr tcolor<L, T, Q> operator*(tcolor<L, T, Q> lhs, T scalar) noexcept {
  return lhs *= scalar;
}

template <length_t L, ColorComponent T, qualifier Q>
[[nodiscard]] constexpr tcolor<L, T, Q> operator*(T scalar, tcolor<L, T, Q> rhs) noexcept {
  return rhs *= scalar;
}

// --- 7. Standard GLM Typedefs ---

// 3-Component (RGB)
using color3 = tcolor<3, f32>;
using dcolor3 = tcolor<3, f64>;
using u8color3 = tcolor<3, u8>;
using u16color3 = tcolor<3, u16>;

// 4-Component (RGBA)
using color4 = tcolor<4, f32>;
using dcolor4 = tcolor<4, f64>;
using u8color4 = tcolor<4, u8>;
using u16color4 = tcolor<4, u16>;

} // namespace glm

using glm::ivec2;
using glm::uvec2;

using glm::vec2;
using glm::vec3;
using glm::vec4;

using glm::mat3;
using glm::mat4;

using glm::irect;
using glm::rect;

using glm::color3;
using glm::u8color3;

using glm::color4;
using glm::u8color4;

// using namespace glm;

// NOLINTEND(readability-identifier-naming)