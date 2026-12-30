#pragma once

namespace danmakufu {
// Raw DEFLATE (no zlib or gzip wrapper), the format of .NET's DeflateStream, which replay files store their key words in.

[[nodiscard]] Vec<byte> deflateRaw(ReadOnlySpan<byte> data);

// Decompresses exactly `size` bytes. Nothing if the stream is damaged or ends before `size` bytes; data after them is ignored
// (like reading `size` bytes from a DeflateStream).
[[nodiscard]] Option<Vec<byte>> inflateRaw(ReadOnlySpan<byte> packed, usize size);
} // namespace danmakufu
