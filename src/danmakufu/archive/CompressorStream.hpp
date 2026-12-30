#pragma once
#include "danmakufu/core/IO.hpp"

namespace danmakufu {
//*******************************************************************
// CompressorStream — zstd-backed streaming compressor/decompressor
//*******************************************************************
class CompressorStream {
public:
  // In DnhArchive::Writer only, so that the reader (and the game) links no zstd compressor.
  static Option<size_t> deflate(Stream &bufIn, Stream &bufOut, size_t count);

  static Option<size_t> inflate(Stream &bufIn, Stream &bufOut, size_t count);
};
} // namespace danmakufu
