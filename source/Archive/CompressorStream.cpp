#include "CompressorStream.hpp"

#include <zstd.h>

using namespace danmakufu;

//*******************************************************************
// CompressorStream — zstd streaming implementation
//*******************************************************************
constexpr size_t CHUNK = 1U << 12;

using FnRead = Func<size_t, Span<char>>;
using FnWrite = Action<ReadOnlySpan<char>>;

// Compress: fnRead(buf, maxBytes) -> bytes_read; fnWrite(buf, bytes)
Option<size_t> deflateImpl(const FnRead &fnRead, const FnWrite &fnWrite, size_t count) {
  using CStreamPtr = Box<ZSTD_CStream, decltype(&ZSTD_freeCStream)>;
  const CStreamPtr cstream(ZSTD_createCStream(), ZSTD_freeCStream);
  if (!cstream) return {};
  if (ZSTD_isError(ZSTD_initCStream(cstream.get(), ZSTD_CLEVEL_DEFAULT))) return {};

  Array<char, CHUNK> inBuf{};
  Array<char, CHUNK> outBuf{};
  size_t totalOut = 0;

  while (count > 0) {
    const size_t nRead = fnRead({inBuf.data(), std::min(count, CHUNK)});
    if (nRead == 0) break;
    count -= nRead;

    ZSTD_inBuffer input = {.src = inBuf.data(), .size = nRead, .pos = 0};
    while (input.pos < input.size) {
      ZSTD_outBuffer output = {.dst = outBuf.data(), .size = CHUNK, .pos = 0};
      if (ZSTD_isError(ZSTD_compressStream(cstream.get(), &output, &input))) return {};
      if (output.pos > 0) {
        fnWrite({outBuf.data(), output.pos});
        totalOut += output.pos;
      }
    }
  }

  // Flush end-of-frame
  size_t ret;
  do {
    ZSTD_outBuffer output = {.dst = outBuf.data(), .size = CHUNK, .pos = 0};
    ret = ZSTD_endStream(cstream.get(), &output);
    if (ZSTD_isError(ret)) return {};
    if (output.pos > 0) {
      fnWrite({outBuf.data(), output.pos});
      totalOut += output.pos;
    }
  } while (ret > 0);

  return totalOut;
}

// Decompress: fnRead(buf, maxBytes) -> bytes_read; fnWrite(buf, bytes)
Option<size_t> inflateImpl(const FnRead &fnRead, const FnWrite &fnWrite, size_t count) {
  using DStreamPtr = Box<ZSTD_DStream, decltype(&ZSTD_freeDStream)>;
  const DStreamPtr dstream(ZSTD_createDStream(), ZSTD_freeDStream);
  if (!dstream) return {};
  ZSTD_initDStream(dstream.get());

  Array<char, CHUNK> inBuf{};
  Array<char, CHUNK> outBuf{};
  size_t totalOut = 0;

  while (count > 0) {
    const size_t nRead = fnRead({inBuf.data(), std::min(count, CHUNK)});
    if (nRead == 0) break;
    count -= nRead;

    ZSTD_inBuffer input = {.src = inBuf.data(), .size = nRead, .pos = 0};
    while (input.pos < input.size) {
      ZSTD_outBuffer output = {.dst = outBuf.data(), .size = CHUNK, .pos = 0};
      if (ZSTD_isError(ZSTD_decompressStream(dstream.get(), &output, &input))) return {};
      if (output.pos > 0) {
        fnWrite({outBuf.data(), output.pos});
        totalOut += output.pos;
      }
    }
  }

  return totalOut;
}

Option<size_t> CompressorStream::deflate(BinaryReader &bufIn, BinaryWriter &bufOut, const size_t count) {
  return deflateImpl(
      [&](const Span<char> buf) -> size_t {
        const int64_t pos = bufIn.baseStream().getPosition();
        bufIn >> buf;
        return static_cast<size_t>(bufIn.baseStream().getPosition() - pos);
      },
      [&](const ReadOnlySpan<char> buf) { bufOut << buf; }, count);
}

Option<size_t> CompressorStream::inflate(BinaryReader &bufIn, BinaryWriter &bufOut, const size_t count) {
  return inflateImpl(
      [&](const Span<char> buf) -> size_t {
        const int64_t pos = bufIn.baseStream().getPosition();
        bufIn >> buf;
        return static_cast<size_t>(bufIn.baseStream().getPosition() - pos);
      },
      [&](const ReadOnlySpan<char> buf) { bufOut << buf; }, count);
}
