#pragma once
#include <Core/IO.hpp>

namespace danmakufu {
//*******************************************************************
// CompressorStream — zstd-backed streaming compressor/decompressor
//*******************************************************************
class CompressorStream {
public:
  static Option<size_t> deflate(Stream &bufIn, Stream &bufOut, size_t count);

  static Option<size_t> inflate(Stream &bufIn, Stream &bufOut, size_t count);
};
} // namespace danmakufu
