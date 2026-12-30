#include <doctest/doctest.h>

#include "TestSupport.hpp"

#include "danmakufu/configuration/RecordBuffer.hpp"

#include "danmakufu/Version.hpp"

using namespace danmakufu;

namespace {
constexpr uint32_t kVersion = DATA_VERSION_CONFIG;

struct Packed {
  int32_t a;
  float b;
  bool c;
};
} // namespace

TEST_CASE("record buffer: a struct round-trips through a file") {
  const TempDir dir;

  RecordBuffer out;
  out.setRecord("packed", Packed{7, 1.5f, true});
  out.setRecord("level", 3);
  out.setRecordAsString("name", "reimu");
  REQUIRE(out.writeToFile(dir / "config.dat", kVersion));

  RecordBuffer in;
  REQUIRE(in.readFromFile(dir / "config.dat", kVersion));
  CHECK(in.getEntryCount() == 3);

  const auto packed = in.getRecordAs<Packed>("packed");
  REQUIRE(packed.has_value());
  CHECK(packed->a == 7);
  CHECK(packed->b == doctest::Approx(1.5f));
  CHECK(packed->c);
  CHECK(in.getRecordAsInteger("level").value() == 3);
  CHECK(in.getRecordAsString("name").value() == "reimu");

  auto keys = in.getKeyList();
  ranges::sort(keys);
  CHECK(keys == Vec<String>{"level", "name", "packed"});
}

TEST_CASE("record buffer: nested buffers and raw byte buffers round-trip") {
  const TempDir dir;

  RecordBuffer inner;
  inner.setRecord("x", 11);

  RecordBuffer out;
  out.setRecordAsRecordBuffer("inner", inner);
  MemoryStream blob;
  const Vec<byte> bytes = noiseBytes(64);
  blob.write(bytes);
  out.setRecordAsByteBuffer("blob", MOVE(blob));
  REQUIRE(out.writeToFile(dir / "nested.dat", kVersion));

  RecordBuffer in;
  REQUIRE(in.readFromFile(dir / "nested.dat", kVersion));

  auto innerIn = in.getRecordAsRecordBuffer("inner");
  REQUIRE(innerIn.has_value());
  CHECK(innerIn->getRecordAsInteger("x").value() == 11);

  const auto blobIn = in.getRecordAsByteBuffer("blob");
  REQUIRE(blobIn.has_value());
  const auto span = blobIn->getBuffer();
  CHECK(Vec<byte>{span.begin(), span.end()} == bytes);
}

TEST_CASE("record buffer: files with the wrong version or header are refused") {
  const TempDir dir;

  RecordBuffer out;
  out.setRecord("n", 1);
  REQUIRE(out.writeToFile(dir / "v.dat", kVersion));

  RecordBuffer in;
  CHECK_FALSE(in.readFromFile(dir / "v.dat", kVersion + 1));
  CHECK_FALSE(in.readFromFile(dir / "missing.dat", kVersion));

  writeFile(dir / "junk.dat", noiseBytes(128));
  CHECK_FALSE(in.readFromFile(dir / "junk.dat", kVersion));

  writeFile(dir / "empty.dat", {});
  CHECK_FALSE(in.readFromFile(dir / "empty.dat", kVersion));
}
