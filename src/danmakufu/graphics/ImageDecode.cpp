#include "danmakufu/graphics/ImageDecode.hpp"

#include "danmakufu/core/Log.hpp"

#include <SDL3/SDL.h>
#include <SDL3_image/SDL_image.h>

using namespace danmakufu;

void danmakufu::prepareImageLibrary() {
  // (the initialization of a static runs once, and every other thread that comes by waits for it)
  [[maybe_unused]] static const bool prepared = [] {
    // Neither a PNG nor a JPG, which the loaders only find out after setting themselves up
    static constexpr char NO_PICTURE[] = "no picture";
    for (const auto load : {IMG_LoadPNG_IO, IMG_LoadJPG_IO}) {
      SDL_IOStream *io = SDL_IOFromConstMem(NO_PICTURE, sizeof NO_PICTURE);
      SDL_DestroySurface(load(io));
      SDL_CloseIO(io);
    }
    SDL_ClearError();
    return true;
  }();
}

Option<DecodedImage> danmakufu::decodeImage(Stream &stream, const String &name) {
  prepareImageLibrary();
  const Box<SDL_Surface, decltype(&SDL_DestroySurface)> surface{
    IMG_Load_IO(stream.baseStream(), false),
    SDL_DestroySurface,
  };
  if (!surface) {
    DNH_LOG_ERROR("SDL_image could not load {}: {}", name, SDL_GetError());
    return None;
  }

  const Box<SDL_Surface, decltype(&SDL_DestroySurface)> converted{
    SDL_ConvertSurface(surface.get(), SDL_PIXELFORMAT_RGBA32),
    SDL_DestroySurface,
  };
  if (!converted) {
    DNH_LOG_ERROR("SDL_ConvertSurface failed for {}: {}", name, SDL_GetError());
    return None;
  }

  DecodedImage image{.width = static_cast<u32>(converted->w), .height = static_cast<u32>(converted->h), .pixels = {}};

  // Repack to tightly-packed rows (the surface pitch may include padding).
  const size_t rowBytes = static_cast<size_t>(converted->w) * 4;
  image.pixels = PixelBuffer{rowBytes * static_cast<size_t>(converted->h)};
  for (int y = 0; y < converted->h; ++y) {
    const auto *src = static_cast<const byte *>(converted->pixels) + static_cast<size_t>(y) * converted->pitch;
    std::copy_n(src, rowBytes, image.pixels.data() + static_cast<size_t>(y) * rowBytes);
  }

  return image;
}
