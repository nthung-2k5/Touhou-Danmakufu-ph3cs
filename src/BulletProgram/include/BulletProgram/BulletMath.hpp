#pragma once

// The math library of bullet programs. Every function here gives the same bits on every platform: it is built only from IEEE-754
// basic operations (+ - * / and sqrt, which are correctly rounded everywhere) in double precision, rounded once to float at the
// end, and the library is compiled without floating-point contraction. Angles are degrees, as in the language.

#include <cstdint>

namespace danmakufu::bullet::math {
float sinDeg(float degrees);
float cosDeg(float degrees);
float tanDeg(float degrees);
float asinDeg(float x);
float acosDeg(float x);
float atanDeg(float x);
float atan2Deg(float y, float x);
float exp(float x);
float log(float x);
float pow(float x, float y);
float sqrt(float x);

float floor(float x);
float ceil(float x);
float round(float x); // half away from zero
float fract(float x); // x - floor(x)
float mod(float x, float y); // x - y * floor(x / y): the sign of y
float sign(float x);

// int(f): truncates toward zero; NaN and out-of-range values give 0
int32_t toInt(float x);
// Wrapping int arithmetic; division and remainder by zero give 0
int32_t idiv(int32_t a, int32_t b);
int32_t imod(int32_t a, int32_t b);
} // namespace danmakufu::bullet::math
