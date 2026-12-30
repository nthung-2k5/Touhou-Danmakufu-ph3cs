#pragma once

namespace danmakufu {
// Xoroshiro256**
class RandProvider {
private:
  Array<uint64_t, 4> mStates{};
  uint32_t mSeed{};

  uint64_t generateRandomInt64();

  static inline uint64_t rotl(uint64_t u, size_t x);
  static inline uint64_t rotr(uint64_t u, size_t x);

public:
  RandProvider();
  explicit RandProvider(uint32_t s);

  virtual ~RandProvider() = default;

  RandProvider(const RandProvider &other) = default;
  RandProvider(RandProvider &&other) noexcept = default;
  RandProvider &operator=(const RandProvider &other) = default;
  RandProvider &operator=(RandProvider &&other) noexcept = default;

  void initialize(uint32_t s);

  uint32_t getSeed() const { return mSeed; }

  int getInt();
  int getInt(int min, int max);

  int64_t getInt64();
  int64_t getInt64(int64_t min, int64_t max);

  double getReal();
  double getReal(double min, double max);
};
} // namespace danmakufu
