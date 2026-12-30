#include <doctest/doctest.h>

#include "danmakufu/script_core/StageTrace.hpp"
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
