#include "danmakufu/utility/RandProvider.hpp"

using namespace danmakufu;

inline uint64_t RandProvider::rotl(const uint64_t u, const size_t x) { return u << x | u >> (64U - x); }

inline uint64_t RandProvider::rotr(const uint64_t u, const size_t x) { return u >> x | u << (64U - x); }

RandProvider::RandProvider() { this->initialize(0); }

RandProvider::RandProvider(const uint32_t s) { this->initialize(s); }

void RandProvider::initialize(const uint32_t s) {
  mStates = {};

  static constexpr auto JUMP = std::to_array<uint64_t>(
    {0x180ec6d33cfd0abaULL, 0xd5a61266f0c9392cULL, 0xa9582618e03fc9aaULL, 0x39abdc4529b1661cULL}
  );

  mSeed = s;

  mStates.at(0) = s ^ JUMP.at(0);
  for (uint64_t i = 1ULL; i < 4ULL; ++i) {
    uint64_t n = 0x76e15d3efefdcbbfULL * mStates.at(i - 1) ^ (mStates.at(i - 1) >> 37) + i;
    n ^= JUMP.at(i);
    mStates.at(i) = n & 0xffffffffffffffffULL;
  }
}

uint64_t RandProvider::generateRandomInt64() {
  const uint64_t result = rotl(mStates.at(1) * 5ULL, 7U) * 9ULL;

  const uint64_t t = mStates.at(1) << 17U;

  mStates.at(2) ^= mStates.at(0);
  mStates.at(3) ^= mStates.at(1);
  mStates.at(1) ^= mStates.at(2);
  mStates.at(0) ^= mStates.at(3);

  mStates.at(2) ^= t;

  mStates.at(3) = rotl(mStates.at(3), 45U);

  return result;
}

int RandProvider::getInt() { return static_cast<int>(generateRandomInt64() >> 1U); }

int RandProvider::getInt(const int min, const int max) { return static_cast<int>(this->getReal(min, max)); }

int64_t RandProvider::getInt64() { return static_cast<int64_t>(this->getReal()); }

int64_t RandProvider::getInt64(const int64_t min, const int64_t max) {
  return static_cast<int64_t>(this->getReal(static_cast<double>(min), static_cast<double>(max)));
}

double RandProvider::getReal() { return static_cast<double>(generateRandomInt64()) / static_cast<double>(UINT64_MAX); }

double RandProvider::getReal(const double min, const double max) {
  if (min == max) return min;
  return min + getReal() * (max - min);
}