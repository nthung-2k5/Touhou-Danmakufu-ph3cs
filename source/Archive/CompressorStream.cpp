#include "CompressorStream.hpp"

#include <zstd.h>

using namespace danmakufu;

//*******************************************************************
// CompressorStream — zstd streaming implementation
//*******************************************************************
constexpr size_t CHUNK = 1U << 12;

Option<size_t> CompressorStream::deflate(BinaryReader &bufIn, BinaryWriter &bufOut, size_t count) {
  using CCtxPtr = Box<ZSTD_CCtx, decltype(&ZSTD_freeCCtx)>;
  const CCtxPtr cctx(ZSTD_createCCtx(), ZSTD_freeCCtx);
  if (!cctx) return {};

  // Setup the context (reset is good practice, though strictly optional for a newly created context)
  ZSTD_CCtx_reset(cctx.get(), ZSTD_reset_session_only);
  ZSTD_CCtx_setParameter(cctx.get(), ZSTD_c_compressionLevel, 15);

  Array<byte, CHUNK> inBuf{};
  Array<byte, CHUNK> outBuf{};
  size_t totalOut = 0;
  bool finished = false;

  while (!finished) {
    const size_t toRead = std::min(count, CHUNK);
    size_t readCount = 0;

    if (toRead > 0) {
      const usize pos = bufIn.baseStream().getPosition();
      bufIn.readRawBytes(Span<byte>{inBuf.data(), toRead});
      readCount = bufIn.baseStream().getPosition() - pos;
      count -= readCount;
    }

    // If there's no more data to process, signal the end of the stream
    const ZSTD_EndDirective mode = count == 0 || readCount == 0 ? ZSTD_e_end : ZSTD_e_continue;
    ZSTD_inBuffer input = {.src = inBuf.data(), .size = readCount, .pos = 0};

    bool chunkDone = false;
    while (!chunkDone) {
      ZSTD_outBuffer output = {.dst = outBuf.data(), .size = CHUNK, .pos = 0};

      const size_t remaining = ZSTD_compressStream2(cctx.get(), &output, &input, mode);
      if (ZSTD_isError(remaining) != 0U) return {};

      if (output.pos > 0) {
        bufOut.writeRawBytes(ReadOnlySpan<byte>{outBuf.data(), output.pos});
        totalOut += output.pos;
      }

      if (mode == ZSTD_e_end) {
        // Stream is fully flushed and ended when remaining == 0
        if (remaining == 0) {
          finished = true;
          chunkDone = true;
        }
      } else {
        // Continue mode: chunk is done when input buffer is fully consumed
        if (input.pos == input.size) {
          chunkDone = true;
        }
      }
    }

    // Break out if we hit an unexpected EOF during a continue phase
    if (readCount == 0 && mode != ZSTD_e_end) break;
  }

  return totalOut;
}

Option<size_t> CompressorStream::inflate(BinaryReader &bufIn, BinaryWriter &bufOut, size_t count) {
  using DCtxPtr = Box<ZSTD_DCtx, decltype(&ZSTD_freeDCtx)>;
  const DCtxPtr dctx(ZSTD_createDCtx(), ZSTD_freeDCtx);
  if (!dctx) return {};

  ZSTD_DCtx_reset(dctx.get(), ZSTD_reset_session_only);

  Array<byte, CHUNK> inBuf{};
  Array<byte, CHUNK> outBuf{};
  size_t totalOut = 0;

  while (count > 0) {
    const size_t toRead = std::min(count, CHUNK);
    const usize pos = bufIn.baseStream().getPosition();
    bufIn.readRawBytes(Span<byte>{inBuf.data(), toRead});
    const size_t readCount = bufIn.baseStream().getPosition() - pos;

    if (readCount == 0) break;
    count -= readCount;

    ZSTD_inBuffer input = {.src = inBuf.data(), .size = readCount, .pos = 0};
    while (input.pos < input.size) {
      ZSTD_outBuffer output = {.dst=outBuf.data(), .size=CHUNK, .pos=0};

      if (const size_t ret = ZSTD_decompressStream(dctx.get(), &output, &input); ZSTD_isError(ret)) return {};

      if (output.pos > 0) {
        bufOut.writeRawBytes(ReadOnlySpan<byte>{outBuf.data(), output.pos});
        totalOut += output.pos;
      }
    }
  }

  return totalOut;
}
