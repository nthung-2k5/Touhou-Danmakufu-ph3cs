#pragma once

#include <atomic>
#include <chrono>
#include <format>
#include <fstream>

namespace danmakufu {
// A fresh, empty directory under the system temp dir, removed (with everything in it) on scope exit.
class TempDir {
public:
  TempDir() {
    static std::atomic<unsigned> counter{0};
    mPath = fs::temp_directory_path() /
            std::format("dnh_test_{}_{}", std::chrono::steady_clock::now().time_since_epoch().count(), counter++);
    fs::create_directories(mPath);
  }

  TempDir(const TempDir &) = delete;
  TempDir &operator=(const TempDir &) = delete;

  ~TempDir() {
    std::error_code ec;
    fs::remove_all(mPath, ec);
  }

  [[nodiscard]] const path_t &path() const { return mPath; }

  [[nodiscard]] path_t operator/(const path_t &rel) const { return mPath / rel; }

private:
  path_t mPath;
};

// Lines joined by " | ", to show a log in a failed check's message.
inline String joinedLines(const Vec<String> &lines) {
  String all;
  for (const String &line : lines) all += line + " | ";
  return all;
}

inline void writeFile(const path_t &path, const Vec<byte> &data) {
  fs::create_directories(path.parent_path());
  std::ofstream out{path, std::ios::binary};
  out.write(reinterpret_cast<const char *>(data.data()), static_cast<std::streamsize>(data.size()));
}

inline Vec<byte> readFile(const path_t &path) {
  std::ifstream in{path, std::ios::binary};
  Vec<byte> data;
  for (char c; in.get(c);) data.push_back(static_cast<byte>(c));
  return data;
}

// Deterministic bytes that zstd cannot shrink (xorshift32 noise).
inline Vec<byte> noiseBytes(const size_t count, uint32_t seed = 0x12345678U) {
  Vec<byte> data(count);
  for (byte &b : data) {
    seed ^= seed << 13;
    seed ^= seed >> 17;
    seed ^= seed << 5;
    b = static_cast<byte>(seed & 0xFFU);
  }
  return data;
}

// Highly compressible bytes: a short phrase repeated to `count` bytes.
inline Vec<byte> repetitiveBytes(const size_t count) {
  constexpr Str phrase = "touhou danmakufu ";
  Vec<byte> data(count);
  for (size_t i = 0; i < count; ++i) data[i] = static_cast<byte>(phrase[i % phrase.size()]);
  return data;
}
} // namespace danmakufu
