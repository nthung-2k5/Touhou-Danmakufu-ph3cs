#include "danmakufu/archive/CompressorStream.hpp"

#include <zstd.h>

using namespace danmakufu;

// deflate is in CompressorStreamDeflate.cpp, in the writer library: only FileArchiver compresses, and keeping it out of
// the reader keeps zstd's compressor (about 600 KB) out of the game.
constexpr size_t CHUNK = 1U << 12;

Option<size_t> CompressorStream::inflate(Stream &bufIn, Stream &bufOut, size_t count) {
  using DCtxPtr = Box<ZSTD_DCtx, decltype(&ZSTD_freeDCtx)>;
  const DCtxPtr dctx(ZSTD_createDCtx(), ZSTD_freeDCtx);
  if (!dctx) return {};

  ZSTD_DCtx_reset(dctx.get(), ZSTD_reset_session_only);

  Array<byte, CHUNK> inBuf{};
  Array<byte, CHUNK> outBuf{};
  size_t totalOut = 0;

  while (count > 0) {
    const size_t toRead = std::min(count, CHUNK);
    const size_t readCount = bufIn.read(inBuf.data(), toRead);

    if (readCount == 0) break;
    count -= readCount;

    ZSTD_inBuffer input = {.src = inBuf.data(), .size = readCount, .pos = 0};
    while (input.pos < input.size) {
      ZSTD_outBuffer output = {.dst = outBuf.data(), .size = CHUNK, .pos = 0};

      if (const size_t ret = ZSTD_decompressStream(dctx.get(), &output, &input); ZSTD_isError(ret)) return {};

      if (output.pos > 0) {
        bufOut.write(outBuf.data(), output.pos);
        totalOut += output.pos;
      }
    }
  }

  return totalOut;
}
