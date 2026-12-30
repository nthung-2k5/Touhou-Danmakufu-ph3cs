#include <doctest/doctest.h>

#include "danmakufu/stage/ProgramRunner.hpp"

#include <format>

using namespace danmakufu;
using namespace danmakufu::stage;

// What a recording keeps of the bullet programs, and the checks that need no program files (those run in the engine).
TEST_CASE("program replay record: the programs bound while recording, each once, the preset left out") {
  ProgramCatalog catalog;
  const int32_t program = catalog.source("bullet_type motion;\nvoid spawn() { ACCEL = 0.1; }\n");
  INFO(catalog.lastErrors());
  REQUIRE(program >= 0);
  const int32_t preset = catalog.motionPreset();

  catalog.noteBound(program); // not recording yet
  CHECK(catalog.replayRecord().empty());

  catalog.replayStart(1);
  catalog.noteBound(program);
  catalog.noteBound(program);
  catalog.noteBound(preset);
  const String expected = std::format("{:016x} <inline>\n", catalog.library().program(program).hash);
  CHECK(catalog.replayRecord() == expected);

  catalog.replayStart(0); // stopping keeps the record for the stage to take
  CHECK(catalog.replayRecord() == expected);
  catalog.replayStart(1); // a new recording starts empty
  CHECK(catalog.replayRecord().empty());
}

TEST_CASE("program replay record: nothing to check plays") {
  ProgramCatalog catalog;
  CHECK(catalog.checkReplay(std::nullopt, "stage 1", true).empty()); // older than programs
  CHECK(catalog.checkReplay(String{}, "stage 1", true).empty());    // recorded with no programs
  CHECK(catalog.checkReplay(String{"0123456789abcdef <inline>\n"}, "stage 1", true).empty()); // inline: checked when bound

  // played back with the same inline program bound: no drift to report
  const int32_t program = catalog.source("bullet_type motion;\nvoid spawn() { ACCEL = 0.1; }\n");
  const String record = std::format("{:016x} <inline>\n", catalog.library().program(program).hash);
  CHECK(catalog.checkReplay(record, "stage 1", true).empty());
  catalog.replayStart(2);
  catalog.noteBound(program);
}
