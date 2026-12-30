#pragma once

#include "danmakufu/graphics/Texture.hpp"

namespace danmakufu {
// The file formats a picture can be saved in (SaveSnapShotA3 / SaveRenderedTextureA3)
enum class ImageFormat : i32 {
  Png = 0,
  Bmp = 1,
  Jpg = 2,
};

// What a script means by a texture name when it saves one: "" is the screen (the last frame drawn, as the player saw it), any other
// name a render target or a picture that is loaded now. Null if there is no such texture, or it is not ready.
Rc<Texture> textureToSave(Str name);

// Reads `texture` back from the graphics card - all of it, or `rect` (pixels from its top-left corner, clipped to it) - and encodes
// it as a file of `format`. `opaque` makes every pixel fully opaque (the screen, whose alpha means nothing). Null if there is nothing
// to save or the encoder failed (logged).
Option<Vec<u8>> encodeTextureImage(const Texture &texture, Option<irect> rect, ImageFormat format, bool opaque);
} // namespace danmakufu
