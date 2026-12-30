#pragma once

#include "danmakufu/core/Math.hpp"
#include "danmakufu/graphics/Texture.hpp"

namespace danmakufu {
//*******************************************************************
// AtlasGlyph & GlyphAtlas
//	Dynamic shelf-packed glyph texture atlas. Stores monochrome white+alpha
//	glyph masks (fill and outline separately) so vertex colors can apply
//	gradients, border colors, and shadows without duplicating atlas entries.
//*******************************************************************
struct GlyphKey {
  const SDL::Font *font{nullptr};
  u32 code{0};
  // Only for a glyph combined with its border (GlyphAtlas::getOrCreateBordered): what the border is drawn with, and the colours
  const SDL::Font *borderFont{nullptr};
  int borderOffset{0};
  u32 topColor{0};
  u32 bottomColor{0};
  u32 borderColor{0};

  bool operator==(const GlyphKey &) const = default;
};

struct GlyphKeyHash {
  size_t operator()(const GlyphKey &k) const noexcept {
    const size_t h1 = std::hash<const void *>{}(k.font);
    size_t h = h1;
    const auto mix = [&](const size_t v) { h ^= v + 0x9e3779b97f4a7c15ULL + (h << 6) + (h >> 2); };
    mix(k.code);
    if (k.borderFont) {
      mix(std::hash<const void *>{}(k.borderFont));
      mix(static_cast<size_t>(k.borderOffset));
      mix(k.topColor);
      mix(k.bottomColor);
      mix(k.borderColor);
    }
    return h;
  }
};

struct AtlasGlyph {
  Rc<Texture> texture;
  rect uv{};       // normalized [0, 1] UVs within texture
  uvec2 size{};    // rasterized bitmap size in pixels
  ivec2 bearing{}; // offset from pen top-left (e.g. {-outline, -outline} for outline glyphs)
  // The fonts of its key, kept open so that no other font can come to have the same address
  Rc<SDL::Font> font;
  Rc<SDL::Font> borderFont;
};

// A glyph with a border as a text shows it: enough to draw both in one picture later.
struct BorderedGlyph {
  Rc<SDL::Font> font;
  Rc<SDL::Font> borderFont; // the outline font, or `font` itself for a shadow
  int borderOffset{0};      // of the border's picture from the glyph's, in both directions
  u32 code{0};
  vec2 position{0.f};
  u8color4 topColor;
  u8color4 bottomColor;
  u8color4 borderColor;
};

class GlyphAtlas {
public:
  static constexpr u32 PAGE_SIZE = 1024;
  static constexpr u32 PADDING = 1;
  static constexpr size_t MAX_PAGES = 8;

  void clear();
  [[nodiscard]] size_t count() const { return mGlyphs.size(); }
  [[nodiscard]] size_t pageCount() const { return mPages.size(); }

  // By value: making one glyph can empty the atlas, and with it every glyph handed out before.
  Option<AtlasGlyph> getOrCreate(const Rc<SDL::Font> &font, u32 code, int outlineWidth);

  // The glyph drawn over its border, in their colours, as one picture: what a text needs that is see-through or blended.
  Option<AtlasGlyph> getOrCreateBordered(const BorderedGlyph &glyph);

private:
  struct Page {
    Rc<Texture> texture;
    u32 cursorX{PADDING};
    u32 cursorY{PADDING};
    u32 shelfHeight{0};
  };

  bool allocateInPage(Page &page, u32 w, u32 h, u32 &outX, u32 &outY);
  Page &addPage();

  // Puts the picture in a page (or a texture of its own if it is too big) and remembers it under `key`.
  Option<AtlasGlyph> store(const GlyphKey &key, AtlasGlyph glyph, Vec<u8> pixels);

  Vec<Page> mPages;
  std::unordered_map<GlyphKey, AtlasGlyph, GlyphKeyHash> mGlyphs;
};
} // namespace danmakufu
