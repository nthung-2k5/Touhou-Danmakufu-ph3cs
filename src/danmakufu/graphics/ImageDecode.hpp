#pragma once

#include "danmakufu/core/Stream.hpp"

namespace danmakufu {
// The bytes of a picture. Not a Vec<byte>: that one writes every byte once more when it is made, and a debug build visits every byte
// again to let go of it (140 ms for 2048 x 2048, on the main thread).
class PixelBuffer {
  Box<byte[]> mBytes;
  usize mSize{0};

public:
  PixelBuffer() = default;
  // The bytes are not set to anything
  explicit PixelBuffer(const usize size) : mBytes{std::make_unique_for_overwrite<byte[]>(size)}, mSize{size} {}

  [[nodiscard]] usize size() const { return mSize; }
  [[nodiscard]] byte *data() { return mBytes.get(); }
  [[nodiscard]] const byte *data() const { return mBytes.get(); }
  [[nodiscard]] byte operator[](const usize at) const { return mBytes[at]; }
};

// A picture in memory: tightly packed RGBA8 rows, the top one first
struct DecodedImage {
  u32 width{0};
  u32 height{0};
  PixelBuffer pixels;
};

// Sets SDL_image up, the first time it is called. To be called before any use of SDL_image, on whatever thread: SDL_image fills a table
// for PNG and one for JPG the first time it meets the format, unguarded. That is all its threads share (checked in 3.4.10, with the
// formats this build has; with others, such as WebP, look for their `lib` tables too): once it is done, any number of threads may
// decode and encode at the same time, and open fonts with SDL_ttf, which guards what it shares itself.
void prepareImageLibrary();

// Decodes an image file (PNG, JPG ...); None if it cannot (logged, with `name`). Pure CPU work, for any thread, several at a time.
Option<DecodedImage> decodeImage(Stream &stream, const String &name);
} // namespace danmakufu
