#include <doctest/doctest.h>

#include "danmakufu/stage/Animation.hpp"

using namespace danmakufu;
using namespace danmakufu::stage;

// The sprite animation file (stage/Animation.hpp). That the stage shows the right frames is checked through the executor
// (tests/stages/scene/AnimationCheck.lua): a stage needs the graphics.
TEST_CASE("an animation file is read into frames, clips and rules") {
  const String text = R"(# Rumia
texture ExRumia.png
frame stand   64 1 127 64
frame left    128 1 191 64
frame a 0 0 8 8
frame b 8 0 16 8
clip  stand   stand
clip  left    left
clip  spin    a b rate 6 once
when speed == 0 and calm -> stand   # trailing comment
when not calm and vx < -0.5 -> left
when spinning -> spin
)";
  AnimationAsset asset;
  String error;
  REQUIRE(AnimationAsset::parse(text, asset, &error));
  CHECK(asset.texture == "ExRumia.png");
  REQUIRE(asset.frames.size() == 4);
  CHECK(asset.frames[1].left == 128);
  CHECK(asset.frames[1].bottom == 64);
  REQUIRE(asset.clips.size() == 3);
  CHECK(asset.clips[2].frames == Vec<int>{2, 3});
  CHECK(asset.clips[2].rate == 6);
  CHECK_FALSE(asset.clips[2].loop);
  CHECK(asset.clips[0].loop);

  REQUIRE(asset.rules.size() == 3);
  const auto &first = asset.rules[0];
  REQUIRE(first.conditions.size() == 2);
  CHECK(first.conditions[0].name == "speed");
  CHECK(first.conditions[0].op == AnimationAsset::Condition::Eq);
  CHECK(first.conditions[1].name == "calm");
  CHECK(first.conditions[1].op == AnimationAsset::Condition::Ne);
  CHECK(first.clip == 0);

  const auto &second = asset.rules[1];
  CHECK(second.conditions[0].op == AnimationAsset::Condition::Eq); // not calm: calm == 0
  CHECK(second.conditions[1].value == -0.5);
  CHECK(second.conditions[1].holds(-1));
  CHECK_FALSE(second.conditions[1].holds(0));
  CHECK(second.clip == 1);
  CHECK(asset.findClip("spin") == 2);
}

TEST_CASE("malformed animation files are refused with the line") {
  auto refuse = [](const String &text, const String &expected) {
    AnimationAsset asset;
    String error;
    CHECK_FALSE(AnimationAsset::parse(text, asset, &error));
    CHECK_MESSAGE(error.find(expected) != String::npos, error);
  };
  refuse("frame a 0 0 8\n", "line 1");
  refuse("frame a 0 0 8 8\nclip x b\n", "no frame named b");
  refuse("frame a 0 0 8 8\nclip x a\nwhen speed > fast -> x\n", "not a number");
  refuse("frame a 0 0 8 8\nclip x a\nwhen speed > 1 -> nowhere\n", "line 3: no clip named nowhere");
  refuse("frame a 0 0 8 8\nclip x a\nwhen speed > 1 or calm -> x\n", "joined with `and`");
  refuse("frame a 0 0 8 8\n", "at least one clip");
  refuse("sprite a\n", "unknown entry sprite");
  refuse("frame a 0 0 8 8\nclip x a rate 0\n", "rate");
}
