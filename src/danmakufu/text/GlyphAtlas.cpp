#include "danmakufu/text/GlyphAtlas.hpp"

#include "danmakufu/assets/Asset.hpp"
#include "danmakufu/core/Log.hpp"
#include "danmakufu/core/Math.hpp"
#include "danmakufu/graphics/Texture.hpp"
#include "danmakufu/text/MarkupParser.hpp"
#include "danmakufu/utility/StringUtils.hpp"

#include <atomic>
#include <cmath>
#include <cstring>
#include <format>

using namespace danmakufu;

//*******************************************************************
// GlyphAtlas
//*******************************************************************
void GlyphAtlas::clear() {
  mGlyphs.clear();
  mPages.clear();
}

bool GlyphAtlas::allocateInPage(Page &page, const u32 w, const u32 h, u32 &outX, u32 &outY) {
  if (page.cursorX + w + PADDING > PAGE_SIZE) {
    page.cursorX = PADDING;
    page.cursorY += page.shelfHeight + PADDING;
    page.shelfHeight = 0;
  }
  if (page.cursorY + h + PADDING > PAGE_SIZE) return false;

  outX = page.cursorX;
  outY = page.cursorY;
  page.cursorX += w + PADDING;
  page.shelfHeight = std::max(page.shelfHeight, h);
  return true;
}

GlyphAtlas::Page &GlyphAtlas::addPage() {
  static std::atomic<u64> nextPageId{0};
  const String name = std::format("__glyph_atlas_page_{}", nextPageId++);
  Page page;
  page.texture = TextureManager::instance().createAnonymousEmpty(name, PAGE_SIZE, PAGE_SIZE);
  mPages.push_back(MOVE(page));
  return mPages.back();
}

namespace {
// Copies an SDL_Surface into a tightly-packed RGBA8 buffer suitable for GL_RGBA / GL_UNSIGNED_BYTE.
bool extractRgbaPixels(SDL_Surface *src, Vec<u8> &outPixels, u32 &outW, u32 &outH) {
  if (!src || src->w <= 0 || src->h <= 0) return false;

  SDL_Surface *rgba = src;
  SDL_Surface *converted = nullptr;
  if (src->format != SDL_PIXELFORMAT_RGBA32) {
    converted = SDL_ConvertSurface(src, SDL_PIXELFORMAT_RGBA32);
    if (!converted) return false;
    rgba = converted;
  }

  outW = static_cast<u32>(rgba->w);
  outH = static_cast<u32>(rgba->h);
  const usize rowBytes = static_cast<usize>(outW) * 4;
  outPixels.resize(rowBytes * outH);

  if (SDL_LockSurface(rgba)) {
    const auto *srcBytes = static_cast<const u8 *>(rgba->pixels);
    const auto pitch = static_cast<usize>(rgba->pitch);
    if (pitch == rowBytes) {
      std::memcpy(outPixels.data(), srcBytes, outPixels.size());
    } else {
      for (u32 y = 0; y < outH; ++y) {
        std::memcpy(outPixels.data() + static_cast<usize>(y) * rowBytes, srcBytes + static_cast<usize>(y) * pitch, rowBytes);
      }
    }
    SDL_UnlockSurface(rgba);
  } else {
    if (converted) SDL_DestroySurface(converted);
    return false;
  }

  if (converted) SDL_DestroySurface(converted);
  return true;
}

// The white picture of a glyph, its shape in the alpha
bool rasterizeGlyph(const SDL::Font &font, const u32 code, Vec<u8> &pixels, u32 &w, u32 &h) {
  SDL_Surface *surf = TTF_RenderGlyph_Blended(const_cast<TTF_Font *>(font.get()), code, SDL_Color{255, 255, 255, 255});
  if (!surf) return false;
  const bool ok = extractRgbaPixels(surf, pixels, w, h);
  SDL_DestroySurface(surf);
  return ok && w > 0 && h > 0 && w < 8192 && h < 8192;
}

u32 packColor(const u8color4 c) {
  return static_cast<u32>(c.r()) | static_cast<u32>(c.g()) << 8 | static_cast<u32>(c.b()) << 16 | static_cast<u32>(c.a()) << 24;
}
} // namespace

Option<AtlasGlyph> GlyphAtlas::getOrCreate(const Rc<SDL::Font> &font, const u32 code, const int outlineWidth) {
  if (!font) return None;

  const GlyphKey key{.font = font.get(), .code = code};
  if (const auto it = mGlyphs.find(key); it != mGlyphs.end()) return it->second;

  Vec<u8> pixels;
  u32 w = 0, h = 0;
  if (!rasterizeGlyph(*font, code, pixels, w, h)) return None;

  return store(key, AtlasGlyph{.size = uvec2{w, h}, .bearing = ivec2{-outlineWidth}, .font = font}, MOVE(pixels));
}

Option<AtlasGlyph> GlyphAtlas::getOrCreateBordered(const BorderedGlyph &glyph) {
  if (!glyph.font || !glyph.borderFont) return None;

  const GlyphKey key{
    .font = glyph.font.get(),
    .code = glyph.code,
    .borderFont = glyph.borderFont.get(),
    .borderOffset = glyph.borderOffset,
    .topColor = packColor(glyph.topColor),
    .bottomColor = packColor(glyph.bottomColor),
    .borderColor = packColor(glyph.borderColor),
  };
  if (const auto it = mGlyphs.find(key); it != mGlyphs.end()) return it->second;

  Vec<u8> fill, border;
  u32 fillW = 0, fillH = 0, borderW = 0, borderH = 0;
  if (!rasterizeGlyph(*glyph.font, glyph.code, fill, fillW, fillH)) return None;
  if (!rasterizeGlyph(*glyph.borderFont, glyph.code, border, borderW, borderH)) borderW = borderH = 0;

  // Both pictures in one that holds them, its top-left corner at `origin` from the glyph's
  const int origin = std::min(0, glyph.borderOffset);
  const int width = std::max(static_cast<int>(fillW), static_cast<int>(borderW) + glyph.borderOffset) - origin;
  const int height = std::max(static_cast<int>(fillH), static_cast<int>(borderH) + glyph.borderOffset) - origin;

  const auto alphaAt = [](const Vec<u8> &pixels, const u32 w, const u32 h, const int x, const int y) {
    if (x < 0 || y < 0 || x >= static_cast<int>(w) || y >= static_cast<int>(h)) return 0.f;
    return static_cast<float>(pixels[(static_cast<usize>(y) * w + static_cast<usize>(x)) * 4 + 3]) / 255.f;
  };
  const auto toByte = [](const float v) { return static_cast<u8>(std::clamp(v + 0.5f, 0.f, 255.f)); };

  const u8color4 &top = glyph.topColor, &bottom = glyph.bottomColor, &edge = glyph.borderColor;
  Vec<u8> pixels(static_cast<usize>(width) * static_cast<usize>(height) * 4, 0);
  for (int y = 0; y < height; ++y) {
    const int fillY = y + origin;
    const float t = std::clamp((static_cast<float>(fillY) + 0.5f) / static_cast<float>(fillH), 0.f, 1.f);
    const auto shade = [&](const u8 from, const u8 to) { return std::lerp(static_cast<float>(from), static_cast<float>(to), t); };
    const float r = shade(top.r(), bottom.r()), g = shade(top.g(), bottom.g()), b = shade(top.b(), bottom.b());
    const float fillAlpha = shade(top.a(), bottom.a()) / 255.f;

    for (int x = 0; x < width; ++x) {
      const int fillX = x + origin;
      const float over = alphaAt(fill, fillW, fillH, fillX, fillY) * fillAlpha;
      const float under = alphaAt(border, borderW, borderH, fillX - glyph.borderOffset, fillY - glyph.borderOffset) *
                          static_cast<float>(edge.a()) / 255.f * (1.f - over);
      const float alpha = over + under;
      if (alpha <= 0.f) continue;

      u8 *out = pixels.data() + (static_cast<usize>(y) * static_cast<usize>(width) + static_cast<usize>(x)) * 4;
      out[0] = toByte((r * over + static_cast<float>(edge.r()) * under) / alpha);
      out[1] = toByte((g * over + static_cast<float>(edge.g()) * under) / alpha);
      out[2] = toByte((b * over + static_cast<float>(edge.b()) * under) / alpha);
      out[3] = toByte(alpha * 255.f);
    }
  }

  AtlasGlyph res{.size = uvec2{width, height}, .bearing = ivec2{origin}, .font = glyph.font, .borderFont = glyph.borderFont};
  return store(key, MOVE(res), MOVE(pixels));
}

Option<AtlasGlyph> GlyphAtlas::store(const GlyphKey &key, AtlasGlyph glyph, Vec<u8> pixels) {
  const u32 w = glyph.size.x;
  const u32 h = glyph.size.y;

  // Oversized glyph fallback: allocate a dedicated anonymous texture if it cannot fit in a page.
  if (w + PADDING * 2 > PAGE_SIZE || h + PADDING * 2 > PAGE_SIZE) {
    static std::atomic<u64> nextOversizedId{0};
    const String name = std::format("__glyph_oversized_{}_{}", key.code, nextOversizedId++);
    glyph.texture = TextureManager::instance().createAnonymousFromPixels(name, w, h, MOVE(pixels));
    if (!glyph.texture || glyph.texture->state() == AssetState::Error) return None;
    glyph.uv = rect{0.f, 0.f, 1.f, 1.f};
  } else {
    u32 x = 0, y = 0;
    Page *targetPage = nullptr;
    if (!mPages.empty() && allocateInPage(mPages.back(), w, h, x, y)) {
      targetPage = &mPages.back();
    } else {
      if (mPages.size() >= MAX_PAGES) {
        // Existing TextRenderObjects still hold Rc<Texture> to old pages safely.
        clear();
      }
      Page &newPage = addPage();
      if (!newPage.texture || newPage.texture->state() == AssetState::Error) return None;
      if (!allocateInPage(newPage, w, h, x, y)) return None;
      targetPage = &newPage;
    }

    targetPage->texture->updateRegion(x, y, w, h, pixels.data());
    glyph.texture = targetPage->texture;
    constexpr float invSize = 1.0f / static_cast<float>(PAGE_SIZE);
    glyph.uv = rect{
      static_cast<float>(x) * invSize,
      static_cast<float>(y) * invSize,
      static_cast<float>(w) * invSize,
      static_cast<float>(h) * invSize,
    };
  }

  mGlyphs.insert_or_assign(key, glyph);
  return glyph;
}
