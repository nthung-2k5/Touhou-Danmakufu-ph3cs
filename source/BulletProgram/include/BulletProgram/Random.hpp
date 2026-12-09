#pragma once

// The random functions of bullet programs: pure hashes, fixed by the specification so their values never change between engine
// versions.

#include <cstdint>

namespace danmakufu::bullet {
// The 32-bit finaliser of MurmurHash3
constexpr uint32_t mix32(uint32_t h) {
  h ^= h >> 16;
  h *= 0x85EBCA6Bu;
  h ^= h >> 13;
  h *= 0xC2B2AE35u;
  h ^= h >> 16;
  return h;
}

// The hash behind rand(key)
constexpr uint32_t randHash(const uint32_t seed, const int32_t key) {
  return mix32(seed ^ mix32(static_cast<uint32_t>(key) + 0x9E3779B9u));
}

// rand(key): the top 24 bits of the hash over 2^24, in [0, 1)
constexpr float randUnit(const uint32_t seed, const int32_t key) {
  return static_cast<float>(randHash(seed, key) >> 8) * (1.0f / 16777216.0f);
}

// The base seed of what a bullet emits: a hash of its SEED, its AGE and the emit's number among its emits this frame
constexpr uint32_t emitSeed(const uint32_t parentSeed, const int32_t parentAge, const uint32_t emitNumber) {
  return mix32(mix32(parentSeed ^ 0x6A09E667u) ^ mix32(static_cast<uint32_t>(parentAge) * 0xBB67AE85u + emitNumber));
}

// The SEED of the i-th bullet of an emit (0 for a single emit)
constexpr uint32_t childSeed(const uint32_t base, const int32_t i) {
  return i == 0 ? base : mix32(base + static_cast<uint32_t>(i) * 0x9E3779B9u);
}
} // namespace danmakufu::bullet
