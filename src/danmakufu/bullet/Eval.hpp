#pragma once

// The value of every pure instruction on one lane, shared by the interpreter and the compiler's constant folding so a folded
// constant has the same bits the interpreter would have computed.

#include "danmakufu/bullet/BulletMath.hpp"
#include "danmakufu/bullet/Program.hpp"

#include <bit>
#include <cstdint>

namespace danmakufu::bullet::eval {
inline float f(const uint32_t bits) { return std::bit_cast<float>(bits); }
inline uint32_t u(const float value) { return std::bit_cast<uint32_t>(value); }
inline int32_t i(const uint32_t bits) { return static_cast<int32_t>(bits); }
inline uint32_t u(const int32_t value) { return static_cast<uint32_t>(value); }
inline uint32_t b(const bool value) { return value ? 1u : 0u; }

inline float fmin(const float x, const float y) { return y < x ? y : x; }
inline float fmax(const float x, const float y) { return x < y ? y : x; }

// True if `op` is a pure function of its register operands b, c and d (with a the result)
constexpr bool isPure(const Op op) {
  switch (op) {
  case Op::Const:
  case Op::Mov:
  case Op::Store:
  case Op::LoadCol:
  case Op::StoreCol:
  case Op::LoadState:
  case Op::StoreState:
  case Op::LoadUniform:
  case Op::LoadGroupUniform:
  case Op::LoadGlobal:
  case Op::LoadStyle:
  case Op::Rand:
  case Op::NearestEnemy:
  case Op::SyncPolar:
  case Op::SyncCartesian:
  case Op::MaskPush:
  case Op::MaskElse:
  case Op::MaskPop:
  case Op::Emit: return false;
  default: return true;
  }
}

// Number of register operands a pure op reads (b, then c, then d)
constexpr int pureArity(const Op op) {
  switch (op) {
  case Op::FNeg:
  case Op::FAbs:
  case Op::FSign:
  case Op::FFloor:
  case Op::FCeil:
  case Op::FRound:
  case Op::FFract:
  case Op::FSqrt:
  case Op::FSin:
  case Op::FCos:
  case Op::FTan:
  case Op::FAsin:
  case Op::FAcos:
  case Op::FAtan:
  case Op::FExp:
  case Op::FLog:
  case Op::INeg:
  case Op::IAbs:
  case Op::Not:
  case Op::IToF:
  case Op::FToI:
  case Op::FToB: return 1;
  case Op::Select: return 3;
  default: return 2;
  }
}

inline uint32_t scalar(const Op op, const uint32_t x, const uint32_t y, const uint32_t z) {
  switch (op) {
  case Op::FAdd: return u(f(x) + f(y));
  case Op::FSub: return u(f(x) - f(y));
  case Op::FMul: return u(f(x) * f(y));
  case Op::FDiv: return u(f(x) / f(y));
  case Op::FNeg: return x ^ 0x80000000u;
  case Op::FAbs: return x & 0x7FFFFFFFu;
  case Op::FSign: return u(math::sign(f(x)));
  case Op::FFloor: return u(math::floor(f(x)));
  case Op::FCeil: return u(math::ceil(f(x)));
  case Op::FRound: return u(math::round(f(x)));
  case Op::FFract: return u(math::fract(f(x)));
  case Op::FMod: return u(math::mod(f(x), f(y)));
  case Op::FMin: return u(fmin(f(x), f(y)));
  case Op::FMax: return u(fmax(f(x), f(y)));
  case Op::FSqrt: return u(math::sqrt(f(x)));
  case Op::FSin: return u(math::sinDeg(f(x)));
  case Op::FCos: return u(math::cosDeg(f(x)));
  case Op::FTan: return u(math::tanDeg(f(x)));
  case Op::FAsin: return u(math::asinDeg(f(x)));
  case Op::FAcos: return u(math::acosDeg(f(x)));
  case Op::FAtan: return u(math::atanDeg(f(x)));
  case Op::FAtan2: return u(math::atan2Deg(f(x), f(y)));
  case Op::FPow: return u(math::pow(f(x), f(y)));
  case Op::FExp: return u(math::exp(f(x)));
  case Op::FLog: return u(math::log(f(x)));
  case Op::IAdd: return x + y;
  case Op::ISub: return x - y;
  case Op::IMul: return x * y;
  case Op::IDiv: return u(math::idiv(i(x), i(y)));
  case Op::IMod: return u(math::imod(i(x), i(y)));
  case Op::INeg: return 0u - x;
  case Op::IAbs: return i(x) < 0 ? 0u - x : x;
  case Op::IMin: return i(y) < i(x) ? y : x;
  case Op::IMax: return i(x) < i(y) ? y : x;
  case Op::FEq: return b(f(x) == f(y));
  case Op::FNe: return b(f(x) != f(y));
  case Op::FLt: return b(f(x) < f(y));
  case Op::FLe: return b(f(x) <= f(y));
  case Op::IEq: return b(x == y);
  case Op::INe: return b(x != y);
  case Op::ILt: return b(i(x) < i(y));
  case Op::ILe: return b(i(x) <= i(y));
  case Op::And: return x & y;
  case Op::Or: return x | y;
  case Op::Not: return x ^ 1u;
  case Op::Select: return x != 0 ? y : z;
  case Op::IToF: return u(static_cast<float>(i(x)));
  case Op::FToI: return u(math::toInt(f(x)));
  case Op::FToB: return b(f(x) != 0.0f);
  default: return 0;
  }
}
} // namespace danmakufu::bullet::eval
