#include "danmakufu/script_core/Deflate.hpp"

#include <zlib.h>

using namespace danmakufu;

namespace {
constexpr int RAW_WINDOW_BITS = -15; // negative: no zlib header or checksum

// zlib counts in unsigned int; a single replay stage is far below 4 GiB (see ReplayFile's limits), but refuse rather than wrap.
bool fitsZlib(const usize size) { return size <= std::numeric_limits<uInt>::max(); }
} // namespace

Vec<byte> danmakufu::deflateRaw(const ReadOnlySpan<byte> data) {
  if (!fitsZlib(data.size())) return {};

  z_stream stream{};
  if (deflateInit2(&stream, Z_DEFAULT_COMPRESSION, Z_DEFLATED, RAW_WINDOW_BITS, 8, Z_DEFAULT_STRATEGY) != Z_OK) return {};

  Vec<byte> packed(deflateBound(&stream, static_cast<uLong>(data.size())));
  stream.next_in = const_cast<Bytef *>(data.data());
  stream.avail_in = static_cast<uInt>(data.size());
  stream.next_out = packed.data();
  stream.avail_out = static_cast<uInt>(packed.size());

  const int rc = deflate(&stream, Z_FINISH);
  const usize written = stream.total_out;
  deflateEnd(&stream);

  if (rc != Z_STREAM_END) return {};
  packed.resize(written);
  return packed;
}

Option<Vec<byte>> danmakufu::inflateRaw(const ReadOnlySpan<byte> packed, const usize size) {
  if (size == 0) return Vec<byte>{};
  if (!fitsZlib(packed.size()) || !fitsZlib(size)) return {};

  z_stream stream{};
  if (inflateInit2(&stream, RAW_WINDOW_BITS) != Z_OK) return {};

  Vec<byte> out(size);
  stream.next_in = const_cast<Bytef *>(packed.data());
  stream.avail_in = static_cast<uInt>(packed.size());
  stream.next_out = out.data();
  stream.avail_out = static_cast<uInt>(out.size());

  const int rc = inflate(&stream, Z_FINISH);
  const usize produced = stream.total_out;
  inflateEnd(&stream);

  // Z_BUF_ERROR with a full output buffer just means the stream has more to give than was asked for.
  const bool complete = produced == size && (rc == Z_STREAM_END || rc == Z_BUF_ERROR || rc == Z_OK);
  if (!complete) return {};
  return out;
}
