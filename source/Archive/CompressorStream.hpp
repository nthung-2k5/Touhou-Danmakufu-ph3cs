#pragma once
#include "Util/Memory.hpp"

namespace danmakufu {
//*******************************************************************
// CompressorStream — zstd-backed streaming compressor/decompressor
//*******************************************************************
class CompressorStream {
public:
  static Option<size_t> deflate(BinaryReader &bufIn, BinaryWriter &bufOut, size_t count);

  static Option<size_t> deflate(Stream &bufIn, BinaryWriter &bufOut, const size_t count) {
    BinaryReader reader(bufIn);
    return deflate(reader, bufOut, count);
  }

  static Option<size_t> deflate(BinaryReader &bufIn, Stream &bufOut, const size_t count) {
    BinaryWriter writer(bufOut);
    return deflate(bufIn, writer, count);
  }

  static Option<size_t> deflate(Stream &bufIn, Stream &bufOut, const size_t count) {
    BinaryReader reader(bufIn);
    BinaryWriter writer(bufOut);
    return deflate(reader, writer, count);
  }

  static Option<size_t> inflate(BinaryReader &bufIn, BinaryWriter &bufOut, size_t count);

  static Option<size_t> inflate(Stream &bufIn, BinaryWriter &bufOut, const size_t count) {
    BinaryReader reader(bufIn);
    return inflate(reader, bufOut, count);
  }

  static Option<size_t> inflate(BinaryReader &bufIn, Stream &bufOut, const size_t count) {
    BinaryWriter writer(bufOut);
    return inflate(bufIn, writer, count);
  }

  static Option<size_t> inflate(Stream &bufIn, Stream &bufOut, const size_t count) {
    BinaryReader reader(bufIn);
    BinaryWriter writer(bufOut);
    return inflate(reader, writer, count);
  }
};
} // namespace danmakufu
