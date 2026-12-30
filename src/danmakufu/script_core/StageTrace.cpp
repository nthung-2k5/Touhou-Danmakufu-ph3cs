#include "danmakufu/script_core/StageTrace.hpp"

#include "danmakufu/core/Log.hpp"

#include <charconv>
#include <cmath>
#include <format>
#include <fstream>

using namespace danmakufu;

namespace {
constexpr u64 FNV_PRIME = 1099511628211ULL;

// What .NET prints for an integer-valued double divided down to hundredths: the shortest text that reads back as the same
// number, never in scientific notation ("3", "2.97", "0.01").
String shortest(const double value) {
  char buffer[64];
  const auto result = std::to_chars(buffer, buffer + sizeof buffer, value, std::chars_format::fixed);
  return {buffer, result.ptr};
}
} // namespace

const char *danmakufu::stageResultName(const StageResult result) {
  switch (result) {
  case StageResult::Running:
    return "Running";
  case StageResult::Cleared:
    return "Cleared";
  case StageResult::PlayerDown:
    return "PlayerDown";
  case StageResult::BrokenOff:
    return "BrokenOff";
  }
  return "Running";
}

void StageTrace::mix(const i64 value) {
  // FNV-1a over the eight bytes of each value, low byte first
  for (int i = 0; i < 8; ++i) {
    mHash ^= static_cast<u8>(static_cast<u64>(value) >> (i * 8));
    mHash *= FNV_PRIME;
  }
}

void StageTrace::sample(const Frame &frame) {
  mFrames = frame.frame;

  // Banker's rounding (std::nearbyint under the default rounding mode), as Math.Round / MathF.Round: not std::round.
  i64 px = 0;
  i64 py = 0;
  i64 life = 0;
  if (frame.hasPlayer) {
    px = static_cast<i64>(std::nearbyint(frame.playerX * POSITION_SCALE));
    py = static_cast<i64>(std::nearbyint(frame.playerY * POSITION_SCALE));
    life = static_cast<i64>(std::nearbyint(frame.playerLife * 100));
  }

  mPeakShots = std::max(mPeakShots, frame.shots);
  for (const i64 value : {static_cast<i64>(frame.frame), frame.score, frame.graze, static_cast<i64>(frame.shots), px, py, life}) {
    mix(value);
  }

  if (frame.frame % SAMPLE_INTERVAL == 0) {
    mSamples.push_back(std::format(
      R"(    {{"frame": {}, "score": {}, "graze": {}, "shots": {}, "life": {}, "px": {}, "py": {}, "hash": "{:016x}"}})",
      frame.frame, frame.score, frame.graze, frame.shots, shortest(static_cast<double>(life) / 100.0), px, py, mHash
    ));
  }
}

String StageTrace::report(const StageResult result, const i64 score, const i64 graze) const {
  String json = std::format("{{\n  \"result\": \"{}\",\n  \"frames\": {},\n", stageResultName(result), mFrames);
  json += std::format("  \"score\": {},\n  \"graze\": {},\n  \"peakShots\": {},\n", score, graze, mPeakShots);
  json += std::format("  \"traceHash\": \"{:016x}\",\n  \"samples\": [\n", mHash);

  for (usize i = 0; i < mSamples.size(); ++i) {
    if (i > 0) json += ",\n";
    json += mSamples[i];
  }
  json += "\n  ]\n}\n";
  return json;
}

bool StageTrace::complete(const StageResult result, const i64 score, const i64 graze) const {
  std::error_code ec;
  if (const path_t directory = fs::absolute(mReportPath, ec).parent_path(); !ec && !directory.empty()) {
    fs::create_directories(directory, ec);
  }

  const String json = report(result, score, graze);
  std::ofstream out{mReportPath, std::ios::binary | std::ios::trunc}; // binary: the "\n" must stay "\n"
  out.write(json.data(), static_cast<std::streamsize>(json.size()));
  out.flush();
  if (!out) {
    DNH_LOG_ERROR("StageTrace: could not write [{}]", mReportPath.generic_string());
    return false;
  }
  return true;
}
