#include <doctest/doctest.h>

#include "danmakufu/core/Stream.hpp"
#include "danmakufu/script_core/BinaryIO.hpp"
#include "danmakufu/script_core/Deflate.hpp"
#include "TestSupport.hpp"

using namespace danmakufu;

namespace {
Vec<byte> bytesOf(std::initializer_list<int> values) {
  Vec<byte> out;
  for (const int v : values) out.push_back(static_cast<byte>(v));
  return out;
}
} // namespace

TEST_CASE("binary io: numbers are little-endian, as .NET writes them") {
  ByteWriter out;
  out.putI32(0x01020304);
  out.putI64(-2);
  out.putU32(0xFFFFFFFFU);
  out.putF64(1.5);
  out.putBool(true);

  CHECK(out.bytes() == bytesOf({
                         0x04, 0x03, 0x02, 0x01,                         // int
                         0xFE, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, // long -2
                         0xFF, 0xFF, 0xFF, 0xFF,                         // uint
                         0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xF8, 0x3F, // double 1.5
                         0x01,                                           // bool
                       }));

  ByteReader in{out.bytes()};
  CHECK(in.getI32() == 0x01020304);
  CHECK(in.getI64() == -2);
  CHECK(in.getU32() == 0xFFFFFFFFU);
  CHECK(in.getF64() == 1.5);
  CHECK(in.getBool());
  CHECK(in.remaining() == 0);
}

TEST_CASE("binary io: strings carry a 7-bit encoded byte count") {
  ByteWriter out;
  out.putString("hello");
  out.putString("");
  CHECK(out.bytes() == bytesOf({5, 'h', 'e', 'l', 'l', 'o', 0}));

  // 200 bytes need two length bytes: 200 = 0xC8 -> 0xC8, 0x01
  ByteWriter longer;
  longer.putString(String(200, 'x'));
  CHECK(longer.bytes().size() == 202);
  CHECK(longer.bytes()[0] == 0xC8);
  CHECK(longer.bytes()[1] == 0x01);

  ByteReader in{longer.bytes()};
  CHECK(in.getString() == String(200, 'x'));
}

TEST_CASE("binary io: the length counts UTF-8 bytes, not characters") {
  ByteWriter out;
  out.putString("\xE3\x83\xAB"); // one character, three bytes
  CHECK(out.bytes()[0] == 3);

  ByteReader in{out.bytes()};
  CHECK(in.getString() == "\xE3\x83\xAB");
}

TEST_CASE("binary io: reading past the end throws instead of running over") {
  const Vec<byte> data = bytesOf({1, 2, 3});
  ByteReader in{data};
  CHECK_THROWS_AS(in.getI32(), FormatError);

  ByteReader again{data};
  CHECK(again.getU8() == 1);
  CHECK_THROWS_AS(again.getRaw(5), FormatError);
}

TEST_CASE("binary io: a string that claims more bytes than there are is refused") {
  const Vec<byte> data = bytesOf({0x7F, 'a', 'b'});
  ByteReader in{data};
  CHECK_THROWS_AS(in.getString(), FormatError);
}

TEST_CASE("binary io: a string length that never ends or is negative is refused") {
  const Vec<byte> endless = bytesOf({0x80, 0x80, 0x80, 0x80, 0x80, 0x80, 0x01});
  ByteReader a{endless};
  CHECK_THROWS_AS(a.getString(), FormatError);

  const Vec<byte> negative = bytesOf({0xFF, 0xFF, 0xFF, 0xFF, 0x0F}); // 0xFFFFFFFF
  ByteReader b{negative};
  CHECK_THROWS_AS(b.getString(), FormatError);
}

TEST_CASE("deflate: raw streams round-trip and repetitive data shrinks") {
  const Vec<byte> data = repetitiveBytes(10000);
  const Vec<byte> packed = deflateRaw(data);

  CHECK_FALSE(packed.empty());
  CHECK(packed.size() < data.size() / 10);

  const Option<Vec<byte>> back = inflateRaw(packed, data.size());
  REQUIRE(back.has_value());
  CHECK(*back == data);
}

TEST_CASE("deflate: incompressible data and empty data round-trip") {
  const Vec<byte> noise = noiseBytes(4096);
  const Option<Vec<byte>> back = inflateRaw(deflateRaw(noise), noise.size());
  REQUIRE(back.has_value());
  CHECK(*back == noise);

  CHECK_FALSE(deflateRaw({}).empty()); // an empty stream still has its final block
  const Option<Vec<byte>> none = inflateRaw(deflateRaw({}), 0);
  REQUIRE(none.has_value());
  CHECK(none->empty());
}

TEST_CASE("deflate: asking for more than the stream holds, or a damaged stream, gives nothing") {
  const Vec<byte> data = repetitiveBytes(1000);
  const Vec<byte> packed = deflateRaw(data);

  CHECK_FALSE(inflateRaw(packed, data.size() + 1).has_value());

  Vec<byte> truncated(packed.begin(), packed.begin() + static_cast<isize>(packed.size() / 2));
  CHECK_FALSE(inflateRaw(truncated, data.size()).has_value());

  Vec<byte> garbage = noiseBytes(64, 99);
  garbage[0] = 0x07; // block type 3 is reserved
  CHECK_FALSE(inflateRaw(garbage, 100).has_value());
}

TEST_CASE("deflate: fewer bytes than the stream holds are returned, the rest ignored") {
  const Vec<byte> data = repetitiveBytes(1000);
  const Option<Vec<byte>> head = inflateRaw(deflateRaw(data), 100);
  REQUIRE(head.has_value());
  CHECK(*head == Vec<byte>(data.begin(), data.begin() + 100));
}

TEST_CASE("stream: a position counts from the start, in a file as in memory") {
  const TempDir dir;
  const Vec<byte> data = bytesOf({10, 11, 12, 13, 14});
  writeFile(dir / "data.bin", data);

  FileInputStream file{dir / "data.bin"};
  MemoryStream memory{data};
  for (Stream *stream : {static_cast<Stream *>(&file), static_cast<Stream *>(&memory)}) {
    CHECK(stream->readByte() == byte{10});
    CHECK(stream->readByte() == byte{11});
    stream->position(0);
    CHECK(stream->readByte() == byte{10});
    stream->position(3);
    CHECK(stream->position() == 3);
    CHECK(stream->readByte() == byte{13});
  }
}
