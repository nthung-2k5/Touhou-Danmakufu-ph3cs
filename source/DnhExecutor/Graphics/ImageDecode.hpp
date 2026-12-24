#pragma once

#include "Core/Stream.hpp"

namespace danmakufu {
// A picture in memory: tightly packed RGBA8 rows, the top one first
struct DecodedImage {
  u32 width{0};
  u32 height{0};
  Vec<byte> pixels;
};

// Sets SDL_image up, the first time it is called. To be called before any use of SDL_image, on whatever thread: SDL_image fills a table
// for PNG and one for JPG the first time it meets the format, unguarded. That is all its threads share (checked in 3.4.10, with the
// formats this build has; with others, such as WebP, look for their `lib` tables too): once it is done, any number of threads may
// decode and encode at the same time, and open fonts with SDL_ttf, which guards what it shares itself.
void prepareImageLibrary();

// Decodes an image file (PNG, JPG ...); None if it cannot (logged, with `name`). Pure CPU work, for any thread, several at a time.
Option<DecodedImage> decodeImage(Stream &stream, const String &name);
} // namespace danmakufu
