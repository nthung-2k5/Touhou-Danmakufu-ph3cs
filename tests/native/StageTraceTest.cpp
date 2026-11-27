#include <doctest/doctest.h>

#include "ScriptCore/StageTrace.hpp"
#include "TestSupport.hpp"

using namespace danmakufu;

// The expected hashes come from an independent FNV-1a implementation (Python) following the managed StageTrace's recipe, so
// they pin the algorithm itself; the end-to-end check against the real stage is the replay regression test.

namespace {
StageTrace::Frame frame(const i32 number, const i64 score, const i64 graze, const i32 shots) {
  return {.frame = number, .score = score, .graze = graze, .shots = shots};
}

StageTrace::Frame withPlayer(StageTrace::Frame f, const f32 x, const f32 y, const f64 life) {
  f.hasPlayer = true;
  f.playerX = x;
  f.playerY = y;
  f.playerLife = life;
  return f;
}
} // namespace

TEST_CASE("trace: the rolling hash starts at the FNV offset and mixes each frame's seven values") {
  StageTrace trace{"unused.json", 0};
  CHECK(trace.hash() == 14695981039346656037ULL);

  trace.sample(withPlayer(frame(1, 0, 0, 12), 0.0F, 416.0F, 3.0));
  CHECK(trace.hash() == 0xbc7f22abbd541f15ULL);

  // -3.03125 * 16 = -48.5 and 415.96875 * 16 = 6655.5 and 0.125 * 100 = 12.5: all three round half to even
  trace.sample(withPlayer(frame(2, 100, 1, 20), -3.03125F, 415.96875F, 0.125));
  CHECK(trace.hash() == 0x5951d448430e29dfULL);

  trace.sample(frame(3, 5000, 2, 7)); // no player: position and life count as 0
  CHECK(trace.hash() == 0x262081ec200aa010ULL);

  CHECK(trace.frames() == 3);
  CHECK(trace.peakShots() == 20);
}

TEST_CASE("trace: the report lists one sample every 60 frames, in the managed layout") {
  StageTrace trace{"unused.json", 0};
  trace.sample(withPlayer(frame(60, 123456, 7, 200), 236.0F, 448.0F, 2.0));

  CHECK(trace.hash() == 0x3f683bdd41bcd637ULL);
  CHECK(
    trace.report(StageResult::PlayerDown, 123456, 7) ==
    "{\n"
    "  \"result\": \"PlayerDown\",\n"
    "  \"frames\": 60,\n"
    "  \"score\": 123456,\n"
    "  \"graze\": 7,\n"
    "  \"peakShots\": 200,\n"
    "  \"traceHash\": \"3f683bdd41bcd637\",\n"
    "  \"samples\": [\n"
    "    {\"frame\": 60, \"score\": 123456, \"graze\": 7, \"shots\": 200, \"life\": 2, \"px\": 3776, \"py\": 7168, "
    "\"hash\": \"3f683bdd41bcd637\"}\n"
    "  ]\n"
    "}\n"
  );
}

TEST_CASE("trace: life is printed as the shortest number, not in scientific notation") {
  StageTrace trace{"unused.json", 0};
  trace.sample(withPlayer(frame(60, 0, 0, 0), 0.0F, 0.0F, 2.97));
  trace.sample(withPlayer(frame(120, 0, 0, 0), 0.0F, 0.0F, 0.01));
  trace.sample(withPlayer(frame(180, 0, 0, 0), 0.0F, 0.0F, 0.0));

  const String report = trace.report(StageResult::Cleared, 0, 0);
  CHECK(report.find("\"life\": 2.97,") != String::npos);
  CHECK(report.find("\"life\": 0.01,") != String::npos);
  CHECK(report.find("\"life\": 0,") != String::npos);
}

TEST_CASE("trace: samples are separated by commas and the report ends with a newline") {
  StageTrace trace{"unused.json", 0};
  trace.sample(frame(60, 1, 0, 1));
  trace.sample(frame(120, 2, 0, 1));

  const String report = trace.report(StageResult::Cleared, 2, 0);
  CHECK(report.find("},\n    {\"frame\": 120") != String::npos);
  CHECK(report.ends_with("\n  ]\n}\n"));
}

TEST_CASE("trace: the frame limit is reached only when one is set") {
  StageTrace unlimited{"unused.json", 0};
  unlimited.sample(frame(5000, 0, 0, 0));
  CHECK_FALSE(unlimited.frameLimitReached());

  StageTrace limited{"unused.json", 3};
  limited.sample(frame(2, 0, 0, 0));
  CHECK_FALSE(limited.frameLimitReached());
  limited.sample(frame(3, 0, 0, 0));
  CHECK(limited.frameLimitReached());
}

TEST_CASE("trace: complete writes the report with plain newlines, creating the folder") {
  TempDir dir;
  StageTrace trace{dir / "nested/report.json", 0};
  trace.sample(frame(60, 9, 0, 3));

  CHECK(trace.complete(StageResult::BrokenOff, 9, 0));

  const Vec<byte> written = readFile(dir / "nested/report.json");
  const String text{reinterpret_cast<const char *>(written.data()), written.size()};
  CHECK(text == trace.report(StageResult::BrokenOff, 9, 0));
  CHECK(text.find('\r') == String::npos);
}

TEST_CASE("trace: result names are what the report prints") {
  CHECK(String{stageResultName(StageResult::Cleared)} == "Cleared");
  CHECK(String{stageResultName(StageResult::PlayerDown)} == "PlayerDown");
  CHECK(String{stageResultName(StageResult::BrokenOff)} == "BrokenOff");
}
