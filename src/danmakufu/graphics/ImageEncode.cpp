#include "danmakufu/graphics/ImageEncode.hpp"

#include "danmakufu/graphics/GL.hpp"
#include "danmakufu/graphics/ImageDecode.hpp"
#include "danmakufu/core/Log.hpp"

#include <SDL3/SDL.h>
#include <SDL3_image/SDL_image.h>

using namespace danmakufu;

namespace {
// The texture FrameRenderer keeps the finished picture of the last frame in
constexpr Str LAST_FRAME = "__LAST_FRAME__";

constexpr int JPEG_QUALITY = 90;
} // namespace

Rc<Texture> danmakufu::textureToSave(const Str name) {
  const Rc<Texture> texture = TextureManager::instance().texture(String{name.empty() ? LAST_FRAME : name});
  if (!texture || texture->state() != AssetState::Ready || texture->handle() == 0) return nullptr;
  return texture;
}

Option<Vec<u8>> danmakufu::encodeTextureImage(const Texture &texture, const Option<irect> rect, const ImageFormat format, const bool opaque) {
  const i32 textureWidth = static_cast<i32>(texture.width()), textureHeight = static_cast<i32>(texture.height());
  i32 left = 0, top = 0, right = textureWidth, bottom = textureHeight;
  if (rect) {
    left = std::clamp(rect->left(), 0, textureWidth);
    top = std::clamp(rect->top(), 0, textureHeight);
    right = std::clamp(rect->right(), left, textureWidth);
    bottom = std::clamp(rect->bottom(), top, textureHeight);
  }
  const i32 width = right - left, height = bottom - top;
  if (width <= 0 || height <= 0) return std::nullopt;

  // Rows of a texture run from its top (see GLState's clip-origin note): the readback is already the right way up
  Vec<u8> pixels(static_cast<usize>(width) * height * 4);
  glGetTextureSubImage(
    texture.handle(), 0, left, top, 0, width, height, 1, GL_RGBA, GL_UNSIGNED_BYTE, static_cast<GLsizei>(pixels.size()),
    pixels.data()
  );
  if (opaque) {
    for (usize i = 3; i < pixels.size(); i += 4) pixels[i] = 255;
  }

  SDL_Surface *surface = SDL_CreateSurfaceFrom(width, height, SDL_PIXELFORMAT_RGBA32, pixels.data(), width * 4);
  if (!surface) {
    DNH_LOG_ERROR("encodeTextureImage: no surface for [{}]: {}", texture.name(), SDL_GetError());
    return std::nullopt;
  }
  SDL_IOStream *io = SDL_IOFromDynamicMem();
  if (!io) {
    SDL_DestroySurface(surface);
    DNH_LOG_ERROR("encodeTextureImage: no memory stream: {}", SDL_GetError());
    return std::nullopt;
  }

  prepareImageLibrary();
  bool saved = false;
  switch (format) {
  case ImageFormat::Bmp:
    saved = SDL_SaveBMP_IO(surface, io, false);
    break;
  case ImageFormat::Jpg:
    saved = IMG_SaveJPG_IO(surface, io, false, JPEG_QUALITY);
    break;
  case ImageFormat::Png:
  default:
    saved = IMG_SavePNG_IO(surface, io, false);
    break;
  }

  Option<Vec<u8>> bytes;
  if (saved) {
    const Sint64 size = SDL_TellIO(io);
    const auto *memory = static_cast<const u8 *>(
      SDL_GetPointerProperty(SDL_GetIOProperties(io), SDL_PROP_IOSTREAM_DYNAMIC_MEMORY_POINTER, nullptr)
    );
    if (memory && size > 0) bytes = Vec<u8>(memory, memory + size);
  } else {
    DNH_LOG_ERROR("encodeTextureImage: could not encode [{}]: {}", texture.name(), SDL_GetError());
  }
  SDL_CloseIO(io);
  SDL_DestroySurface(surface);
  return bytes;
}
