#include <doctest/doctest.h>

#include "ScriptCore/BinaryIO.hpp"
#include "ScriptCore/CommonData.hpp"
#include "TestSupport.hpp"

using namespace danmakufu;

TEST_CASE("common data: values live in areas") {
  CommonData data;
  data.set("score", 120.0);
  data.set("name", "Reimu");
  data.set("score", 7.0, "stage1");

  CHECK(data.getNumber("score", -1) == 120.0);
  CHECK(data.getNumber("score", -1, "stage1") == 7.0);
  CHECK(data.getString("name", "?") == "Reimu");
  CHECK(data.contains("score"));
  CHECK_FALSE(data.contains("name", "stage1"));
  CHECK(data.containsArea("stage1"));
  CHECK_FALSE(data.containsArea("stage2"));
}

TEST_CASE("common data: a missing key or another type gives the fallback") {
  CommonData data;
  data.set("flag", true);
  data.set("text", "x");

  CHECK(data.getNumber("absent", 5.0) == 5.0);
  CHECK(data.getNumber("flag", 5.0) == 5.0);
  CHECK(data.getBool("text", true));
  CHECK(data.getBool("flag", false));
  CHECK(data.getString("flag", "none") == "none");
  CHECK(data.getNumber("flag", 1.0, "no-such-area") == 1.0);
}

TEST_CASE("common data: keys are listed in order, and removed, cleared") {
  CommonData data;
  data.set("b", 1.0);
  data.set("a", 2.0);
  data.set("c", 3.0, "other");

  CHECK(data.keys() == Vec<String>{"a", "b"});
  CHECK(data.keys("nothing").empty());
  CHECK(data.areaNames() == Vec<String>{"default", "other"});

  CHECK(data.remove("a"));
  CHECK_FALSE(data.remove("a"));
  CHECK_FALSE(data.remove("a", "nothing"));
  CHECK(data.keys() == Vec<String>{"b"});

  data.clearArea("other");
  CHECK_FALSE(data.containsArea("other"));
  data.clearAll();
  CHECK(data.areaNames().empty());
}

TEST_CASE("common data: arrays nest and compare by value") {
  CommonData data;
  data.set("list", Vec<CommonValue>{1.0, "two", true, Vec<CommonValue>{3.0}});

  const CommonValue *found = data.find("list");
  REQUIRE(found != nullptr);
  CHECK(*found == CommonValue{Vec<CommonValue>{1.0, "two", true, Vec<CommonValue>{3.0}}});
  CHECK_FALSE(*found == CommonValue{1.0});
}

TEST_CASE("common data: the file layout is magic, version, count and sorted tagged values") {
  CommonData data;
  data.set("b", true);
  data.set("a", 2.5);

  ByteWriter expected;
  expected.putU32(0x43484E44);
  expected.putI32(1);
  expected.putI32(2);
  expected.putString("a"); // sorted: "a" before "b"
  expected.putU8(0);       // number
  expected.putF64(2.5);
  expected.putString("b");
  expected.putU8(1); // bool
  expected.putBool(true);

  CHECK(data.serialize() == expected.bytes());
}

TEST_CASE("common data: every kind of value round-trips through a file") {
  TempDir dir;
  CommonData data;
  data.set("number", -12.375);
  data.set("flag", false);
  data.set("text", "\xE3\x83\x86\xE3\x82\xB9\xE3\x83\x88");
  data.set("list", Vec<CommonValue>{1.0, Vec<CommonValue>{"deep", false}, ""});
  data.set("elsewhere", 9.0, "area2");

  REQUIRE(data.save(dir / "sub/data.dat"));

  CommonData loaded;
  loaded.set("stale", 1.0); // replaced by the load
  REQUIRE(loaded.load(dir / "sub/data.dat"));

  CHECK_FALSE(loaded.contains("stale"));
  CHECK(loaded.getNumber("number", 0) == -12.375);
  CHECK_FALSE(loaded.getBool("flag", true));
  CHECK(loaded.getString("text", "") == "\xE3\x83\x86\xE3\x82\xB9\xE3\x83\x88");
  CHECK(*loaded.find("list") == *data.find("list"));
  CHECK_FALSE(loaded.containsArea("area2")); // only the named area is saved
}

TEST_CASE("common data: saving the same area twice gives the same bytes") {
  CommonData a;
  a.set("x", 1.0);
  a.set("y", 2.0);
  a.set("z", 3.0);

  CommonData b;
  b.set("z", 3.0);
  b.set("x", 1.0);
  b.set("y", 2.0);

  CHECK(a.serialize() == b.serialize());
}

TEST_CASE("common data: an area that does not exist saves as an empty one") {
  CommonData data;
  CommonData loaded;
  loaded.set("old", 1.0);

  CHECK(loaded.parse(data.serialize("nope")));
  CHECK(loaded.keys().empty());
}

TEST_CASE("common data: a damaged or foreign file leaves the area as it was") {
  TempDir dir;
  CommonData data;
  data.set("keep", 1.0);

  CHECK_FALSE(data.load(dir / "missing.dat"));

  writeFile(dir / "junk.dat", noiseBytes(64));
  CHECK_FALSE(data.load(dir / "junk.dat"));

  CommonData source;
  source.set("x", 5.0);
  Vec<byte> truncated = source.serialize();
  truncated.pop_back();
  CHECK_FALSE(data.parse(truncated));

  Vec<byte> wrongVersion = source.serialize();
  wrongVersion[4] = 3; // (2 is the C# host's version, which loads)
  CHECK_FALSE(data.parse(wrongVersion));

  CHECK(data.getNumber("keep", 0) == 1.0);
  CHECK_FALSE(data.contains("x"));
}

TEST_CASE("common data: truncation at every length is refused") {
  CommonData source;
  source.set("n", 1.0);
  source.set("t", "text");
  source.set("l", Vec<CommonValue>{1.0, "a"});
  const Vec<byte> bytes = source.serialize();

  for (usize length = 0; length < bytes.size(); ++length) {
    CAPTURE(length);
    CommonData target;
    CHECK_FALSE(target.parse(ReadOnlySpan<byte>{bytes.data(), length}));
  }
  CommonData ok;
  CHECK(ok.parse(bytes));
}

TEST_CASE("common data: bad tags, runaway arrays and deep nesting are refused") {
  const auto file = [](const std::function<void(ByteWriter &)> &body) {
    ByteWriter w;
    w.putU32(0x43484E44);
    w.putI32(1);
    w.putI32(1);
    w.putString("k");
    body(w);
    return w.bytes();
  };

  CommonData data;
  CHECK_FALSE(data.parse(file([](ByteWriter &w) { w.putU8(9); })));                         // unknown tag
  CHECK_FALSE(data.parse(file([](ByteWriter &w) { w.putU8(3); w.putI32(-1); })));            // negative length
  CHECK_FALSE(data.parse(file([](ByteWriter &w) { w.putU8(3); w.putI32(1000000); })));       // longer than the file

  // the limit is a depth of 32: 32 nested arrays are fine, 34 are too deep
  const auto nested = [&](const int depth) {
    return file([depth](ByteWriter &w) {
      for (int i = 0; i < depth; ++i) {
        w.putU8(3);
        w.putI32(1);
      }
      w.putU8(1);
      w.putBool(true);
    });
  };
  CHECK(data.parse(nested(32)));
  CHECK_FALSE(data.parse(nested(34)));
}

TEST_CASE("common data: a later duplicate key wins, as in a dictionary") {
  ByteWriter w;
  w.putU32(0x43484E44);
  w.putI32(1);
  w.putI32(2);
  w.putString("k");
  w.putU8(0);
  w.putF64(1.0);
  w.putString("k");
  w.putU8(0);
  w.putF64(2.0);

  CommonData data;
  REQUIRE(data.parse(w.bytes()));
  CHECK(data.getNumber("k", 0) == 2.0);
}

TEST_CASE("common data: a version 2 file of the C# host loads, its exact numbers as the nearest double") {
  const auto file = [](const i32 version, const u32 decimalFlags) {
    ByteWriter w;
    w.putU32(0x43484E44);
    w.putI32(version);
    w.putI32(3);
    w.putString("d"); // keys in ordinal order, as the host writes them
    w.putU8(6);       // Decimal: -12.5 is 125 with a scale of 1, negative
    w.putU32(125);
    w.putU32(0);
    w.putU32(0);
    w.putU32(decimalFlags);
    w.putString("i");
    w.putU8(4); // Integer
    w.putI64(-5);
    w.putString("u");
    w.putU8(5); // Unsigned
    w.putI64(static_cast<i64>(u64{1} << 63));
    return w.bytes();
  };

  CommonData data;
  REQUIRE(data.parse(file(2, (1u << 16) | 0x80000000u)));
  CHECK(data.getNumber("d", 0) == -12.5);
  CHECK(data.getNumber("i", 0) == -5.0);
  CHECK(data.getNumber("u", 0) == 9223372036854775808.0);

  CHECK_FALSE(data.parse(file(3, 1u << 16)));  // a later version
  CHECK_FALSE(data.parse(file(2, 29u << 16))); // a decimal scale past 28
}
