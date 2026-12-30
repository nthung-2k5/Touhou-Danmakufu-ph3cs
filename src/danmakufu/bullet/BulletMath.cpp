// Deterministic math for bullet programs. Only IEEE-754 basic operations (correctly rounded on every platform) and the exact
// functions fmod, frexp, ldexp and floor are used, in double precision, with one rounding to float at the end; this file is
// compiled without floating-point contraction (see CMakeLists.txt), so no compiler may fuse a multiply and an add.

#include "danmakufu/bullet/BulletMath.hpp"

#include <cmath>
#include <cstdint>
#include <limits>

namespace danmakufu::bullet::math {
namespace {
constexpr double pi = 3.14159265358979323846;
constexpr double halfPi = 1.57079632679489661923;
constexpr double degToRad = pi / 180.0;
constexpr double radToDeg = 180.0 / pi;
constexpr double ln2Hi = 6.93147180369123816490e-01; // ln 2, high part (exact product with small ints)
constexpr double ln2Lo = 1.90821492927058770002e-10; // ln 2 - ln2Hi
constexpr double ln2 = 0.69314718055994530942;
constexpr double invLn2 = 1.44269504088896338700;
constexpr double sqrt3 = 1.73205080756887729353;
constexpr double tanPi12 = 0.26794919243112270647; // tan(15 degrees)
constexpr double piOver6 = 0.52359877559829887308;
constexpr float quietNaN = std::numeric_limits<float>::quiet_NaN();

// sin and cos of |x| <= pi/4 by their Taylor series (the last term is below 1e-19)
double sinSeries(const double x) {
  const double x2 = x * x;
  double term = x;
  double sum = x;
  for (int n = 1; n <= 9; ++n) {
    term = -term * x2 / static_cast<double>((2 * n) * (2 * n + 1));
    sum = sum + term;
  }
  return sum;
}

double cosSeries(const double x) {
  const double x2 = x * x;
  double term = 1.0;
  double sum = 1.0;
  for (int n = 1; n <= 9; ++n) {
    term = -term * x2 / static_cast<double>((2 * n - 1) * (2 * n));
    sum = sum + term;
  }
  return sum;
}

// sin (cosine: quadrantShift 1) of a finite angle in degrees, in double. The reduction is exact: fmod is exact, and the
// remainder after taking out whole quarter turns needs no more bits than the float it came from.
double sinCosDeg(const float degrees, const int quadrantShift) {
  double d = std::fmod(static_cast<double>(degrees), 360.0);
  bool negate = false;
  if (d < 0) {
    if (quadrantShift == 0) {
      d = -d; // sin(-x) = -sin(x)
      negate = true;
    } else {
      d = -d; // cos(-x) = cos(x)
    }
  }
  int quadrant = static_cast<int>(std::floor(d / 90.0));
  double r = d - static_cast<double>(quadrant) * 90.0;
  if (r > 45.0) {
    r = r - 90.0;
    ++quadrant;
  }
  quadrant = (quadrant + quadrantShift) & 3;
  const double x = r * degToRad;
  double result = 0;
  switch (quadrant) {
  case 0: result = sinSeries(x); break;
  case 1: result = cosSeries(x); break;
  case 2: result = -sinSeries(x); break;
  default: result = -cosSeries(x); break;
  }
  return negate ? -result : result;
}

// atan of 0 <= x <= 1, in radians
double atanUnit(double x) {
  double offset = 0;
  if (x > tanPi12) {
    // atan(x) = pi/6 + atan((x*sqrt3 - 1) / (x + sqrt3))
    x = (x * sqrt3 - 1.0) / (x + sqrt3);
    offset = piOver6;
  }
  const double x2 = x * x;
  double power = x;
  double sum = x;
  for (int n = 1; n <= 14; ++n) {
    power = -power * x2;
    sum = sum + power / static_cast<double>(2 * n + 1);
  }
  return offset + sum;
}

// atan of any x, in radians
double atanRad(const double x) {
  if (std::isnan(x)) return x;
  const bool negative = x < 0;
  const double a = negative ? -x : x;
  double result;
  if (std::isinf(a)) {
    result = halfPi;
  } else if (a > 1.0) {
    result = halfPi - atanUnit(1.0 / a);
  } else {
    result = atanUnit(a);
  }
  return negative ? -result : result;
}

// atan2 in degrees, with the C library's rules for zeros and infinities
double atan2Deg(const double y, const double x) {
  if (std::isnan(x) || std::isnan(y)) return std::numeric_limits<double>::quiet_NaN();
  const bool yNegative = std::signbit(y);
  const bool xNegative = std::signbit(x);
  double result;
  if (y == 0) {
    result = xNegative ? 180.0 : 0.0;
  } else if (x == 0) {
    result = 90.0;
  } else if (std::isinf(x) && std::isinf(y)) {
    result = xNegative ? 135.0 : 45.0;
  } else if (std::isinf(x)) {
    result = xNegative ? 180.0 : 0.0;
  } else if (std::isinf(y)) {
    result = 90.0;
  } else {
    const double ay = yNegative ? -y : y;
    const double ax = xNegative ? -x : x;
    const double a = atanRad(ay / ax) * radToDeg;
    result = xNegative ? 180.0 - a : a;
  }
  return yNegative ? -result : result;
}

// e^x in double, for |x| below about 745
double expD(const double x) {
  if (std::isnan(x)) return x;
  if (x > 709.78) return std::numeric_limits<double>::infinity();
  if (x < -745.2) return 0.0;
  const double k = std::floor(x * invLn2 + 0.5);
  const double r = (x - k * ln2Hi) - k * ln2Lo;
  double term = 1.0;
  double sum = 1.0;
  for (int n = 1; n <= 16; ++n) {
    term = term * r / static_cast<double>(n);
    sum = sum + term;
  }
  return std::ldexp(sum, static_cast<int>(k));
}

// ln x in double, for finite x > 0
double logD(const double x) {
  int exponent = 0;
  double m = std::frexp(x, &exponent); // x = m * 2^exponent, m in [0.5, 1)
  if (m < 0.70710678118654752440) {
    m = m * 2.0;
    --exponent;
  }
  const double s = (m - 1.0) / (m + 1.0);
  const double s2 = s * s;
  double power = s;
  double sum = s;
  for (int n = 1; n <= 11; ++n) {
    power = power * s2;
    sum = sum + power / static_cast<double>(2 * n + 1);
  }
  return 2.0 * sum + static_cast<double>(exponent) * ln2;
}

float toFloat(const double value) { return static_cast<float>(value); }
} // namespace

float sinDeg(const float degrees) {
  if (!std::isfinite(degrees)) return quietNaN;
  return toFloat(sinCosDeg(degrees, 0));
}

float cosDeg(const float degrees) {
  if (!std::isfinite(degrees)) return quietNaN;
  return toFloat(sinCosDeg(degrees, 1));
}

float tanDeg(const float degrees) {
  if (!std::isfinite(degrees)) return quietNaN;
  return toFloat(sinCosDeg(degrees, 0) / sinCosDeg(degrees, 1));
}

float asinDeg(const float x) {
  if (std::isnan(x) || x > 1.0f || x < -1.0f) return quietNaN;
  const double xd = x;
  return toFloat(atan2Deg(xd, std::sqrt(1.0 - xd * xd)));
}

float acosDeg(const float x) {
  if (std::isnan(x) || x > 1.0f || x < -1.0f) return quietNaN;
  const double xd = x;
  return toFloat(atan2Deg(std::sqrt(1.0 - xd * xd), xd));
}

float atanDeg(const float x) { return toFloat(atanRad(x) * radToDeg); }

float atan2Deg(const float y, const float x) { return toFloat(atan2Deg(static_cast<double>(y), static_cast<double>(x))); }

float exp(const float x) { return toFloat(expD(x)); }

float log(const float x) {
  if (std::isnan(x) || x < 0) return quietNaN;
  if (x == 0) return -std::numeric_limits<float>::infinity();
  if (std::isinf(x)) return x;
  return toFloat(logD(x));
}

float pow(const float x, const float y) {
  if (y == 0) return 1.0f;
  if (x == 1.0f) return 1.0f;
  if (std::isnan(x) || std::isnan(y)) return quietNaN;
  const double yd = y;
  const bool yInteger = std::floor(yd) == yd;
  bool negate = false;
  double base = x;
  if (x < 0) {
    if (!yInteger) return quietNaN;
    base = -base;
    // Odd integer powers keep the sign; integers above 2^24 are all even
    negate = std::fabs(yd) < 16777216.0 && (static_cast<int64_t>(yd) & 1) != 0;
  }
  double result;
  if (base == 0) {
    result = yd > 0 ? 0.0 : std::numeric_limits<double>::infinity();
    if (std::signbit(x) && yInteger && std::fabs(yd) < 16777216.0 && (static_cast<int64_t>(yd) & 1) != 0) negate = true;
  } else if (std::isinf(base)) {
    result = yd > 0 ? std::numeric_limits<double>::infinity() : 0.0;
  } else {
    const double t = yd * logD(base);
    result = expD(t);
  }
  return toFloat(negate ? -result : result);
}

float sqrt(const float x) { return std::sqrt(x); }

float floor(const float x) { return std::floor(x); }

float ceil(const float x) { return std::ceil(x); }

float round(const float x) { return std::round(x); }

float fract(const float x) {
  const float f = std::floor(x);
  return x - f;
}

float mod(const float x, const float y) {
  const float q = x / y;
  const float f = std::floor(q);
  const float p = y * f;
  return x - p;
}

float sign(const float x) {
  if (x > 0) return 1.0f;
  if (x < 0) return -1.0f;
  return 0.0f;
}

int32_t toInt(const float x) {
  if (std::isnan(x) || x >= 2147483648.0f || x < -2147483648.0f) return 0;
  return static_cast<int32_t>(x);
}

int32_t idiv(const int32_t a, const int32_t b) {
  if (b == 0) return 0;
  if (b == -1) return static_cast<int32_t>(0u - static_cast<uint32_t>(a));
  return a / b;
}

int32_t imod(const int32_t a, const int32_t b) {
  if (b == 0 || b == -1) return 0;
  return a % b;
}
} // namespace danmakufu::bullet::math
