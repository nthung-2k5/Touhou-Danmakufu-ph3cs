#pragma once

#include <concepts>
// Must be defined before the FIRST include of any glm header, anywhere in the translation
// unit - glm's clip-space/handedness behavior is baked in at header-parse time via these
// macros, not re-checked per-include. Keeping them here at the very top (rather than next to
// glm/glm.hpp's own #include further down) is what guarantees that: any other header pulled
// in above a bare "#include <glm/...>" would otherwise silently produce right-handed,
// [-1,1]-depth math instead of the left-handed, [0,1]-depth math SDL GPU's clip space needs.
#define GLM_FORCE_DEPTH_ZERO_TO_ONE
#define GLM_FORCE_LEFT_HANDED

#include <glm/glm.hpp>

#include <numbers>

// A full turn, 2π, next to std::numbers::pi
namespace std::numbers {
inline constexpr double tau = pi * 2;

template <typename _Tp> inline constexpr _Tp tau_v = pi_v<_Tp> * 2;
} // namespace std::numbers

namespace danmakufu {
// NOLINTBEGIN(readability-identifier-naming)
namespace Math {
//--------------------------------------------------------------------------
// Angles
//   Deg / Rad are strong float types: they only convert into each other, and to a plain
//   float explicitly (static_cast<float>(a) or the unary `*a`).
//--------------------------------------------------------------------------
template <bool IsDegrees> class Angle {
public:
  constexpr Angle() noexcept = default;

  constexpr explicit Angle(const float value) noexcept : mValue(value) {}

  // Deg <-> Rad
  template <bool OtherIsDegrees>
    requires(OtherIsDegrees != IsDegrees)
  constexpr Angle(const Angle<OtherIsDegrees> other) noexcept
      : mValue(
          IsDegrees ? *other * 180.f / std::numbers::pi_v<float> : *other * std::numbers::pi_v<float> / 180.f
        ) {}

  constexpr explicit operator float() const noexcept { return mValue; }

  constexpr float operator*() const noexcept { return mValue; }

  constexpr Angle operator-() const noexcept { return Angle(-mValue); }

  constexpr Angle &operator+=(const Angle rhs) noexcept {
    mValue += rhs.mValue;
    return *this;
  }

  constexpr Angle &operator-=(const Angle rhs) noexcept {
    mValue -= rhs.mValue;
    return *this;
  }

  constexpr Angle &operator*=(const float rhs) noexcept {
    mValue *= rhs;
    return *this;
  }

  constexpr Angle &operator/=(const float rhs) noexcept {
    mValue /= rhs;
    return *this;
  }

  friend constexpr Angle operator+(Angle lhs, const Angle rhs) noexcept { return lhs += rhs; }

  friend constexpr Angle operator-(Angle lhs, const Angle rhs) noexcept { return lhs -= rhs; }

  friend constexpr Angle operator*(Angle lhs, const float rhs) noexcept { return lhs *= rhs; }

  friend constexpr Angle operator*(const float lhs, Angle rhs) noexcept { return rhs *= lhs; }

  friend constexpr Angle operator/(Angle lhs, const float rhs) noexcept { return lhs /= rhs; }

  friend constexpr float operator/(const Angle lhs, const Angle rhs) noexcept { return lhs.mValue / rhs.mValue; }

  friend constexpr auto operator<=>(const Angle &, const Angle &) noexcept = default;

private:
  float mValue{0.f};
};

using Deg = Angle<true>;
using Rad = Angle<false>;

namespace Literals {
constexpr Deg operator""_degf(const long double value) noexcept { return Deg(static_cast<float>(value)); }

constexpr Deg operator""_degf(const unsigned long long value) noexcept { return Deg(static_cast<float>(value)); }

constexpr Rad operator""_radf(const long double value) noexcept { return Rad(static_cast<float>(value)); }

constexpr Rad operator""_radf(const unsigned long long value) noexcept { return Rad(static_cast<float>(value)); }
} // namespace Literals

inline float sin(const Rad angle) noexcept { return std::sin(*angle); }

inline float cos(const Rad angle) noexcept { return std::cos(*angle); }

inline float tan(const Rad angle) noexcept { return std::tan(*angle); }

inline float sin(const Deg angle) noexcept { return Math::sin(Rad(angle)); }

inline float cos(const Deg angle) noexcept { return Math::cos(Rad(angle)); }

inline float tan(const Deg angle) noexcept { return Math::tan(Rad(angle)); }

// {sin, cos}
inline std::pair<float, float> sincos(const Rad angle) noexcept { return {std::sin(*angle), std::cos(*angle)}; }

inline std::pair<float, float> sincos(const Deg angle) noexcept { return Math::sincos(Rad(angle)); }

constexpr Deg NormalizeAngle(const Deg degrees) {
  const float angle = std::fmod(*degrees, 360.f);
  return Deg(angle < 0.f ? angle + 360.f : angle);
}

constexpr Rad NormalizeAngle(const Rad radians) {
  constexpr float tau = std::numbers::tau_v<float>;
  const float angle = std::fmod(*radians, tau);
  return Rad(angle < 0.f ? angle + tau : angle);
}

constexpr Deg AngleDifference(const Deg a, const Deg b) {
  const float dist = *NormalizeAngle(Deg(b - a));
  return Deg(dist > 180.f ? dist - 360.f : dist);
}

constexpr Rad AngleDifference(const Rad a, const Rad b) {
  constexpr float tau = std::numbers::tau_v<float>;
  const float dist = *NormalizeAngle(Rad(b - a));
  return Rad(dist > std::numbers::pi_v<float> ? dist - tau : dist);
}

template <typename T>
  requires std::is_arithmetic_v<T>
constexpr T HypotSq(T x, T y) noexcept {
  return x * x + y * y;
}

//--------------------------------------------------------------------------
// Fixed-size vector
//   Plain zero-initialised array with x()/y()/z() accessors; used for the double-precision
//   gameplay vectors (DVec2/DVec3 below). Single precision math uses glm.
//--------------------------------------------------------------------------
template <size_t N, typename T = double> struct Vector {
  T mData[N]{};

  static constexpr size_t size() noexcept { return N; }

  constexpr T *data() noexcept { return mData; }

  constexpr const T *data() const noexcept { return mData; }

  constexpr T &operator[](const size_t i) noexcept { return mData[i]; }

  constexpr const T &operator[](const size_t i) const noexcept { return mData[i]; }

  constexpr T &x() noexcept
    requires(N >= 1)
  {
    return mData[0];
  }

  constexpr const T &x() const noexcept
    requires(N >= 1)
  {
    return mData[0];
  }

  constexpr T &y() noexcept
    requires(N >= 2)
  {
    return mData[1];
  }

  constexpr const T &y() const noexcept
    requires(N >= 2)
  {
    return mData[1];
  }

  constexpr T &z() noexcept
    requires(N >= 3)
  {
    return mData[2];
  }

  constexpr const T &z() const noexcept
    requires(N >= 3)
  {
    return mData[2];
  }

  constexpr bool operator==(const Vector &) const noexcept = default;
};

constexpr void Rotate2D(Span<float, 2> pos, const float s, const float c) {
  const float x = pos[0] * c - pos[1] * s;
  const float y = pos[0] * s + pos[1] * c;
  pos[0] = x;
  pos[1] = y;
}

constexpr void Rotate2D(glm::vec2 &pos, const float s, const float c) {
  const float x = pos.x * c - pos.y * s;
  const float y = pos.x * s + pos.y * c;
  pos.x = x;
  pos.y = y;
}

constexpr void Rotate2D(glm::vec2 &pos, const Rad ang, const glm::vec2 &origin) {
  auto [sin, cos] = sincos(ang);
  pos -= origin;
  Rotate2D(pos, sin, cos);
  pos += origin;
}

constexpr void Rotate2D(glm::vec2 &pos, const Deg ang, const glm::vec2 &origin) {
  auto [sin, cos] = sincos(ang);
  pos -= origin;
  Rotate2D(pos, sin, cos);
  pos += origin;
}

constexpr void Rotate2D(const Span<float, 2> pos, const Deg ang, const glm::vec2 &origin) {
  glm::vec2 posVec{pos[0], pos[1]};
  Rotate2D(posVec, ang, origin);
  pos[0] = posVec.x;
  pos[1] = posVec.y;
}

constexpr void Rotate2D(const Span<float, 2> pos, const Rad ang, const glm::vec2 &origin) {
  glm::vec2 posVec{pos[0], pos[1]};
  Rotate2D(posVec, ang, origin);
  pos[0] = posVec.x;
  pos[1] = posVec.y;
}

constexpr void Rotate2D(glm::vec2 &pos, const glm::vec2 &sc) { Rotate2D(pos, sc[0], sc[1]); }

constexpr void Rotate2D(const Span<float, 2> pos, const glm::vec2 &sc) { Rotate2D(pos, sc[0], sc[1]); }

// Double-precision gameplay vectors (the script engine works in doubles).
template <size_t N> using DVec = Vector<N, double>;
using DVec2 = DVec<2>;
using DVec3 = DVec<3>;

// Double-precision angle/rotation helpers (plain doubles, not Deg/Rad: script values are untyped).
inline constexpr double DegreeToRadian(const double angle) { return angle * std::numbers::pi / 180.0; }

inline constexpr double RadianToDegree(const double angle) { return angle * 180.0 / std::numbers::pi; }

inline double NormalizeAngleDeg(double angle) {
  angle = std::fmod(angle, 360.0);
  return angle < 0.0 ? angle + 360.0 : angle;
}

inline double NormalizeAngleRad(double angle) {
  angle = std::fmod(angle, std::numbers::tau);
  return angle < 0.0 ? angle + std::numbers::tau : angle;
}

inline double AngleDifferenceDeg(const double a, const double b) {
  const double dist = NormalizeAngleDeg(b - a);
  return dist > 180.0 ? dist - 360.0 : dist;
}

inline double AngleDifferenceRad(const double a, const double b) {
  const double dist = NormalizeAngleRad(b - a);
  return dist > std::numbers::pi ? dist - std::numbers::tau : dist;
}

// res = {sin, cos}
inline void DoSinCos(const double angle, double *pRes) {
  pRes[0] = std::sin(angle);
  pRes[1] = std::cos(angle);
}

inline void DoSinCos(const double angle, DVec2 &res) { DoSinCos(angle, res.data()); }

inline void Rotate2D(double *pos, const double s, const double c) {
  const double x = pos[0] * c - pos[1] * s;
  const double y = pos[0] * s + pos[1] * c;
  pos[0] = x;
  pos[1] = y;
}

inline void Rotate2D(double *pos, const double ang, const double ox, const double oy) {
  double sc[2];
  DoSinCos(ang, sc);
  pos[0] -= ox;
  pos[1] -= oy;
  Rotate2D(pos, sc[0], sc[1]);
  pos[0] += ox;
  pos[1] += oy;
}

inline void Rotate2D(DVec2 &pos, const double ang, const double ox, const double oy) {
  Rotate2D(pos.data(), ang, ox, oy);
}

inline void Rotate2D(DVec2 &pos, const DVec2 &sc) { Rotate2D(pos.data(), sc[0], sc[1]); }

inline void Rotate2D(double *pos, const DVec2 &sc) { Rotate2D(pos, sc[0], sc[1]); }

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
    return static_cast<T>(a + (b - a) * t);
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
} // namespace danmakufu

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

  [[nodiscard]] constexpr vec_type top_left() const noexcept { return position; }

  [[nodiscard]] constexpr vec_type top_right() const noexcept { return {position.x + size.x, position.y}; }

  [[nodiscard]] constexpr vec_type bottom_left() const noexcept { return {position.x, position.y + size.y}; }

  [[nodiscard]] constexpr vec_type bottom_right() const noexcept { return position + size; }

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
    return !(
      other.max().x <= min().x || other.min().x >= max().x || other.max().y <= min().y || other.min().y >= max().y
    );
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

  // --- 6b. Legacy DxRect (left/top/right/bottom) compatibility ---
  // The old D3D9-era DxRect<T> stored its 4 corners directly and was constructed
  // DxRect<T>(left, top, right, bottom). trect stores position+size instead; these are for
  // porting DxRect callers without hand-recomputing width/height at every call site.
  [[nodiscard]] static constexpr trect fromLTRB(T left, T top, T right, T bottom) noexcept {
    return trect{left, top, right - left, bottom - top};
  }

  [[nodiscard]] constexpr T left() const noexcept { return position.x; }

  [[nodiscard]] constexpr T top() const noexcept { return position.y; }

  [[nodiscard]] constexpr T right() const noexcept { return position.x + size.x; }

  [[nodiscard]] constexpr T bottom() const noexcept { return position.y + size.y; }

  // --- 7. Operators ---
  // C++20/23 defaulted equality operator automatically implements `==` and `!=`
  [[nodiscard]] constexpr bool operator==(trect const &rhs) const noexcept = default;
};

// --- 8. Standard GLM Typedefs ---
using rect = trect<float>;
using drect = trect<double>;
using irect = trect<int>;
using urect = trect<unsigned int>;

using i8rect = trect<int8_t>;
using u8rect = trect<uint8_t>;
using i16rect = trect<int16_t>;
using u16rect = trect<uint16_t>;
using i32rect = trect<int32_t>;
using u32rect = trect<uint32_t>;
using i64rect = trect<int64_t>;
using u64rect = trect<uint64_t>;

// --- 1. Concepts & Traits ---
// Restrict to the requested floating point and unsigned integer types
template <typename T>
concept ColorComponent = std::same_as<T, float> || std::same_as<T, double> || std::same_as<T, uint8_t> ||
                         std::same_as<T, uint16_t>;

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
    // Precise scaling between uint8_t and uint16_t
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
using u8color3 = tcolor<3, uint8_t>;
using u16color3 = tcolor<3, uint16_t>;

// 4-Component (RGBA)
using color4 = tcolor<4, f32>;
using dcolor4 = tcolor<4, f64>;
using u8color4 = tcolor<4, uint8_t>;
using u16color4 = tcolor<4, uint16_t>;

} // namespace glm

namespace danmakufu {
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
} // namespace danmakufu
