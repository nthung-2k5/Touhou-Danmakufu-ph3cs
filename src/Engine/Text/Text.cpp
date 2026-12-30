#include "Text/Text.hpp"

#include "Core/Exception.hpp"
#include "Core/Functional.hpp"
#include "Core/Log.hpp"
#include "Core/Sync.hpp"

#include <atomic>
#include <cmath>
#include <cstring>
#include <format>
#include <glm/ext/matrix_transform.hpp>

#include "Graphics/Camera.hpp"
#include "Engine.hpp"
#include "Graphics/FrameRenderer.hpp"
#include "Graphics/Graphics.hpp"
#include "Graphics/RenderObject.hpp"
#include "Graphics/Texture.hpp"
#include "Text/MarkupParser.hpp"
#include "Utility/StringUtils.hpp"
#include "Utility/System.hpp"
#include "Utility/SystemFont.hpp"

using namespace danmakufu;

namespace {
String asciiLower(String s) {
  ranges::transform(s, s.begin(), [](const unsigned char c) { return static_cast<char>(std::tolower(c)); });
  return s;
}

int toQuarterPx(const float size) { return static_cast<int>(std::lround(std::max(size, 1.0f) * 4.0f)); }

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

Array<Vertex2D, 4> makeGlyphQuad(const AtlasGlyph &g, const vec2 pos, const u8color4 topColor, const u8color4 bottomColor) {
  const float x0 = pos.x + static_cast<float>(g.bearing.x);
  const float y0 = pos.y + static_cast<float>(g.bearing.y);
  const float x1 = x0 + static_cast<float>(g.size.x);
  const float y1 = y0 + static_cast<float>(g.size.y);

  const float u0 = g.uv.x();
  const float v0 = g.uv.y();
  const float u1 = g.uv.x() + g.uv.width();
  const float v1 = g.uv.y() + g.uv.height();

  // Order matches Sprite2D / QuadBatch2D: top-left, top-right, bottom-left, bottom-right.
  return Array<Vertex2D, 4>{
    Vertex2D{.position = {x0, y0, 0.f}, .color = topColor, .texCoord = {u0, v0}},
    Vertex2D{.position = {x1, y0, 0.f}, .color = topColor, .texCoord = {u1, v0}},
    Vertex2D{.position = {x0, y1, 0.f}, .color = bottomColor, .texCoord = {u0, v1}},
    Vertex2D{.position = {x1, y1, 0.f}, .color = bottomColor, .texCoord = {u1, v1}},
  };
}
} // namespace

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

namespace {
class TextParser {
public:
  static Vec<NodeTag> convertSequence(const Vec<Box<MarkupNode>> &astNodes) {
    Vec<NodeTag> sequence;

    for (const auto &astNode : astNodes) {
      if (astNode->type == NodeType::Text) {
        sequence.emplace_back(TextTag{.text = astNode->textContent});
      } else if (astNode->tagName == "r") {
        sequence.emplace_back(NewlineTag{});
      } else if (astNode->tagName == "font" || astNode->tagName == "f") {
        sequence.emplace_back(parseFontProps(*astNode));
      } else if (astNode->tagName == "ruby") {
        sequence.emplace_back(parseRubyProps(*astNode));
      } else {
        sequence.emplace_back(UnknownTag{.name = astNode->tagName});
      }
    }

    return sequence;
  }

private:
  static bool hasFlag(const MarkupNode &node, const std::initializer_list<Str> keys) {
    for (auto key : keys) {
      if (node.parameters.contains(key)) return true;
    }
    return false;
  }

  static Option<String> getString(const MarkupNode &node, const std::initializer_list<Str> keys) {
    for (auto key : keys) {
      if (auto it = node.parameters.find(key); it != node.parameters.end() && it->second.has_value()) {
        return it->second;
      }
    }
    return None;
  }

  static Option<float> getFloat(const MarkupNode &node, const std::initializer_list<Str> keys) {
    const auto str = getString(node, keys);
    if (!str) return None;
    try {
      return std::stof(*str);
    } catch (...) {
      return None;
    }
  }

  static Option<bool> getBool(const MarkupNode &node, const std::initializer_list<Str> keys) {
    const auto str = getString(node, keys);
    if (!str) return None;

    const String lowerStr = asciiLower(*str);
    if (lowerStr == "1" || lowerStr == "true") return true;
    if (lowerStr == "0" || lowerStr == "false") return false;
    return None;
  }

  static Option<u8color3> parseColorString(const Option<String> &str) {
    if (!str) return None;

    constexpr auto colorPattern = ctll::fixed_string{"^\\(\\s*(\\d+)\\s*,\\s*(\\d+)\\s*,\\s*(\\d+)\\s*\\)$"};
    if (const auto match = ctre::match<colorPattern>(*str)) {
      return u8color3{
        static_cast<u8>(std::stoi(match.get<1>().to_string())),
        static_cast<u8>(std::stoi(match.get<2>().to_string())),
        static_cast<u8>(std::stoi(match.get<3>().to_string())),
      };
    }
    return None;
  }

  static Option<u8color3> extractColor(const MarkupNode &node, Str compositeKey, Str rKey, Str gKey, Str bKey) {
    if (const auto colorOpt = parseColorString(getString(node, {compositeKey}))) {
      return colorOpt;
    }

    const auto r = getFloat(node, {rKey});
    const auto g = getFloat(node, {gKey});

    if (const auto b = getFloat(node, {bKey}); r && g && b) {
      return u8color3{static_cast<u8>(*r), static_cast<u8>(*g), static_cast<u8>(*b)};
    }
    return None;
  }

  static FontTag parseFontProps(const MarkupNode &node) {
    return {
      .reset = hasFlag(node, {"reset", "rs", "r", "clear", "clr", "c"}),
      .size = getFloat(node, {"size", "sz"}),
      .ox = getFloat(node, {"ox"}),
      .oy = getFloat(node, {"oy"}),
      .italic = getBool(node, {"it"}),
      .weight = getFloat(node, {"wg"}),
      .backgroundColor = extractColor(node, "bc", "br", "bg", "bb"),
      .textColor = extractColor(node, "tc", "tr", "tg", "tb"),
      .outlineColor = extractColor(node, "oc", "or", "og", "ob"),
    };
  }

  static RubyTag parseRubyProps(const MarkupNode &node) {
    return {
      .rubyBase = getString(node, {"rb"}).value_or(""),
      .rubyText = getString(node, {"rt"}).value_or(""),
      .size = getFloat(node, {"sz"}),
      .weight = getFloat(node, {"wg"}),
      .leftMargin = getFloat(node, {"ox"}),
      .topMargin = getFloat(node, {"op"}),
    };
  }
};

TextFont resolveFontColors(const TextFont &base, const TextStyle &style) {
  TextFont f = base;
  if (style.topColor)
    f.color.first = u8color4(style.topColor->r(), style.topColor->g(), style.topColor->b(), base.color.first.a());
  if (style.bottomColor)
    f.color.second = u8color4(
      style.bottomColor->r(), style.bottomColor->g(), style.bottomColor->b(), base.color.second.a()
    );
  if (style.borderColor)
    f.borderColor = u8color4(
      style.borderColor->r(), style.borderColor->g(), style.borderColor->b(), base.borderColor.a()
    );
  return f;
}
} // namespace

//*******************************************************************
// TextRenderObject
//*******************************************************************
void TextRenderObject::addQuad(
  Vec<Rc<QuadBatch2D>> &batches, const Rc<Texture> &texture, const Array<Vertex2D, 4> &corners
) {
  if (!texture) return;

  if (batches.empty() || batches.back()->material.texture != texture || batches.back()->full()) {
    auto batch = std::make_shared<QuadBatch2D>();
    batch->material.texture = texture;
    batches.push_back(MOVE(batch));
  }
  batches.back()->addQuad(corners);
}

void TextRenderObject::enqueue(const RenderLayer layer, const u16 subLayer, const DrawKey &drawKey) {
  if (mBatches.empty()) return;

  if (!mGroupMatrix) mGroupMatrix = std::make_shared<mat4>();

  const vec2 pivot = mAutoCenter ? mCenter : vec2{0.f};
  mat4 mat = glm::translate(mat4{1.f}, vec3(mPosition, 0.f));
  mat = glm::rotate(mat, mAngle.y, vec3{0, 1, 0});
  mat = glm::rotate(mat, mAngle.x, vec3{1, 0, 0});
  mat = glm::rotate(mat, mAngle.z, vec3{0, 0, 1});
  mat = glm::scale(mat, mScale);
  mat = glm::translate(mat, vec3(-pivot, 0.f));
  *mGroupMatrix = mat;

  const bool combined = !mBordered.empty() && (mColor.a() < 255 || mBlendMode != BlendMode::ALPHA);
  if (combined && mCombined.empty()) {
    TextRenderer &renderer = engine().graphics().textRenderer();
    constexpr u8color4 white{255, 255, 255, 255}; // (the colours are in the picture)
    for (const BorderedGlyph &glyph : mBordered) {
      if (const auto picture = renderer.borderedGlyph(glyph)) {
        addQuad(mCombined, picture->texture, makeGlyphQuad(*picture, glyph.position, white, white));
      }
    }
  }

  for (auto &batch : combined ? mCombined : mBatches) {
    batch->color = mColor;
    batch->blendMode = mBlendMode;
    batch->material.shader = mShader;
    batch->transform.relativeMatrix = mGroupMatrix;
    batch->layer = layer;
    batch->subLayer = subLayer;
    batch->drawKey = drawKey;
    engine().frameRenderer().layers().enqueue(*batch);
  }
}

//*******************************************************************
// TextRenderer
// テキスト描画エンジン
//*******************************************************************
TextRenderer::TextRenderer() {
  if (TTF_WasInit() == 0 && !TTF_Init()) {
    DNH_LOG_ERROR("TextRenderer: TTF_Init failed. [{}]", SDL_GetError());
  }
}

TextRenderer::~TextRenderer() {
  mAtlas.clear();
  mFonts.clear();
  mCustomNames.clear();
  mCustomSources.clear();
}

void TextRenderer::clearCache() {
  Lock lock(mLock);
  mAtlas.clear();
}

void TextRenderer::forgetCustomFonts() {
  Lock lock(mLock);
  Lock fontsLock(mFontsLock);
  if (mCustomSources.empty()) return;

  std::erase_if(mFonts, [&](const auto &entry) { return mCustomSources.contains(entry.first.source); });
  mCustomNames.clear();
  mCustomSources.clear();
  mAtlas.clear();
}

Option<AtlasGlyph> TextRenderer::borderedGlyph(const BorderedGlyph &glyph) {
  Lock lock(mLock);
  return mAtlas.getOrCreateBordered(glyph);
}

Rc<SDL::Font> TextRenderer::_ResolveSpanFont(const Text *dxText, const TextStyle &style, const int outline) {
  const float size = static_cast<float>(style.size.value_or(static_cast<int>(std::lround(dxText->fontSize()))));
  const bool wantBold = style.weight ? (*style.weight >= 700) : dxText->isFontBold();
  const bool wantItalic = style.italic.value_or(dxText->isFontItalic());
  const bool wantUnderline = dxText->isFontUnderline();

  String source = dxText->fontPath();
  SDL::FontStyleFlags flags = SDL::STYLE_NORMAL;
  if (wantUnderline) flags |= SDL::STYLE_UNDERLINE;

  // When a family name is known and bold/italic is requested, prefer a real bold/italic OS face
  // over FreeType synthetic emboldening/oblique if one is installed.
  bool hasRealBold = false;
  bool hasRealItalic = false;
  if (!dxText->fontFamily().empty() && (wantBold || wantItalic)) {
    if (const auto resolved = resolveFace(dxText->fontFamily(), wantBold, wantItalic)) {
      source = resolved->source;
      hasRealBold = resolved->hasRealBold;
      hasRealItalic = resolved->hasRealItalic;
    }
  }
  if (wantBold && !hasRealBold) flags |= SDL::STYLE_BOLD;
  if (wantItalic && !hasRealItalic) flags |= SDL::STYLE_ITALIC;

  Rc<SDL::Font> f = font(source, size, flags, outline);
  if (!f && source != dxText->fontPath()) {
    SDL::FontStyleFlags fallbackFlags = wantUnderline ? SDL::STYLE_UNDERLINE : SDL::STYLE_NORMAL;
    if (wantBold) fallbackFlags |= SDL::STYLE_BOLD;
    if (wantItalic) fallbackFlags |= SDL::STYLE_ITALIC;
    f = font(dxText->fontPath(), size, fallbackFlags, outline);
  }
  return f;
}

bool TextRenderer::_LayoutSpanText(
  TextLine &destLine, TextInfo &textInfo, const Str text, const TextStyle &style, const SDL::Font *font, Text *dxText,
  float &totalWidth, float &totalHeight
) {
  if (!font) return true;

  const float sidePitch = dxText->sidePitch();
  const float linePitch = dxText->linePitch();
  const float maxWidth = static_cast<float>(dxText->maxWidth());
  const float maxHeight = static_cast<float>(dxText->maxHeight());
  const float fixedWidth = dxText->fixedWidth() > 0.0f ? dxText->fixedWidth() * dxText->markupScale() : 0.0f;
  const TextFont &dxFont = dxText->font();
  const float borderWidth = static_cast<float>(dxFont.borderType != TextBorderType::None ? dxFont.borderWidth : 0);
  const float lineHeight = static_cast<float>(font->GetHeight()) + borderWidth * 2.0f;

  const char *ptr = text.data();
  size_t remaining = text.size();

  while (remaining > 0) {
    const u32 code = SDL::StepUTF8(&ptr, &remaining);
    if (code == 0) break;

    float glyphWidth = 0.0f;
    if (fixedWidth > 0.0f) {
      glyphWidth = fixedWidth + sidePitch;
    } else {
      int minx = 0, maxx = 0, miny = 0, maxy = 0, advance = 0;
      font->GetGlyphMetrics(code, &minx, &maxx, &miny, &maxy, &advance);
      glyphWidth = static_cast<float>(advance) + borderWidth + sidePitch;
    }

    if (maxHeight > 0.0f && totalHeight + lineHeight > maxHeight) return false;

    if (maxWidth > 0.0f && !destLine.glyphs.empty() && destLine.width + glyphWidth > maxWidth) {
      totalWidth = std::max(totalWidth, destLine.width);
      totalHeight += destLine.height + linePitch;
      textInfo.AddTextLine(MOVE(destLine));
      destLine = TextLine();
    }

    destLine.glyphs.push_back(PlacedGlyph{.code = code, .offset = vec2(destLine.width, 0.0f), .style = style});
    destLine.width += glyphWidth;
    destLine.height = std::max(destLine.height, lineHeight);
  }

  return true;
}

TextInfo TextRenderer::createTextInfo(Text *dxText) {
  Lock lock(mLock);

  TextInfo res;
  if (!dxText || dxText->fontPath().empty()) return res;

  const TextFont &fontRef = dxText->font();
  const int borderWidth = fontRef.borderType != TextBorderType::None ? fontRef.borderWidth : 0;
  const irect margin = dxText->margin();

  const TextStyle baseStyle{
    .size = static_cast<int>(std::lround(dxText->fontSize())),
    .weight = dxText->isFontBold() ? 700 : 400,
    .italic = dxText->isFontItalic(),
    .topColor = fontRef.color.first.rgb(),
    .bottomColor = fontRef.color.second.rgb(),
    .borderColor = fontRef.borderColor.rgb(),
  };

  Vec<TextSpan> spans;
  if (dxText->isSyntacticAnalysis()) {
    const String text = _ReplaceRenderText(String(dxText->text()));
    const auto ast = MarkupParser::parse(text);
    const auto sequence = TextParser::convertSequence(ast);

    const float scale = dxText->markupScale();
    const auto scaled = [scale](const float pixels) { return pixels * scale; };

    TextSpanBuilder builder(baseStyle);
    for (auto &tag : sequence) {
      std::visit(
        overloaded{
          [&](const TextTag &t) { builder.text(t.text); },
          [&](const NewlineTag &) { builder.newline(); },
          [&](const FontTag &f) {
            if (f.reset) builder.clear();
            if (f.size) builder.size(static_cast<int>(std::lround(scaled(*f.size))));
            if (f.ox) builder.offsetX(scaled(*f.ox));
            if (f.oy) builder.offsetY(scaled(*f.oy));
            if (f.italic) builder.italic(*f.italic);
            if (f.weight) builder.weight(static_cast<int>(*f.weight));
            if (f.backgroundColor) builder.bottomColor(*f.backgroundColor);
            if (f.textColor) builder.topColor(*f.textColor);
            if (f.outlineColor) builder.borderColor(*f.outlineColor);
          },
          [&](const RubyTag &r) {
            RubyConfig cfg;
            cfg.text = r.rubyText;
            if (r.size) cfg.size = static_cast<int>(std::lround(scaled(*r.size)));
            if (r.weight) cfg.weight = static_cast<int>(*r.weight);
            cfg.margin = vec2(scaled(r.leftMargin.value_or(0.0f)), scaled(r.topMargin.value_or(0.0f)));
            builder.ruby(r.rubyBase, cfg);
          },
          [](const UnknownTag &) {},
        },
        tag
      );
    }
    spans = builder.extract();
  } else {
    spans.push_back(TextSpan{.text = _ReplaceRenderText(String(dxText->text())), .style = baseStyle});
  }

  float totalWidth = 0.0f;
  float totalHeight = 0.0f;
  TextLine curLine;
  curLine.width = static_cast<float>(margin.x());

  for (auto &[text, style, ruby, isNewline] : spans) {
    if (isNewline) {
      totalWidth = std::max(totalWidth, curLine.width);
      totalHeight += curLine.height + dxText->linePitch();
      res.AddTextLine(MOVE(curLine));
      curLine = TextLine();
      continue;
    }

    const Rc<SDL::Font> spanFont = _ResolveSpanFont(dxText, style, 0);
    if (!spanFont) continue;

    if (ruby) {
      const float lineStartX = curLine.width;
      if (!_LayoutSpanText(curLine, res, text, style, spanFont.get(), dxText, totalWidth, totalHeight)) break;
      const float baseWidth = curLine.width - lineStartX;

      TextStyle rubyStyle = style;
      const int rubySize = ruby->size.value_or(static_cast<int>(dxText->fontSize() / 2.0f));
      rubyStyle.size = rubySize;

      curLine.rubies.emplace_back(
        vec2(lineStartX + ruby->margin.x, -static_cast<float>(rubySize) + ruby->margin.y),
        ruby->text,
        rubyStyle,
        baseWidth
      );
    } else {
      if (!_LayoutSpanText(curLine, res, text, style, spanFont.get(), dxText, totalWidth, totalHeight)) break;
    }
  }

  if (!curLine.glyphs.empty() || res.GetLineCount() == 0) {
    totalWidth = std::max(totalWidth, curLine.width);
    totalHeight += curLine.height;
    res.AddTextLine(MOVE(curLine));
  }

  res.totalWidth = totalWidth + static_cast<float>(borderWidth);
  res.totalHeight = totalHeight + static_cast<float>(borderWidth);

  return res;
}

String TextRenderer::_ReplaceRenderText(String text) {
  text = StringUtils::replace(text, "\r", "");
  text = StringUtils::replace(text, "\n", "");
  text = StringUtils::replace(text, "\t", "");
  text = StringUtils::replace(text, "&nbsp;", " ");
  text = StringUtils::replace(text, "&quot;", "\"");
  text = StringUtils::replace(text, "&osb;", "[");
  text = StringUtils::replace(text, "&csb;", "]");
  return text;
}

Rc<TextRenderObject> TextRenderer::createRenderObject(Text *text, const TextInfo &textInfo) {
  Lock lock(mLock);

  auto render = std::make_shared<TextRenderObject>();
  if (!text || text->fontPath().empty()) return render;

  render->position(vec2(text->position()));
  render->vertexColor(text->vertexColor());
  render->isPermitCamera(text->isPermitCamera());
  render->shader(text->shader());

  const TextFont &dxFont = text->font();
  const float maxWidth = static_cast<float>(text->maxWidth());
  const float maxHeight = static_cast<float>(text->maxHeight());
  const irect margin = text->margin();
  const TextAlignment horizontalAlignment = text->horizontalAlignment();
  const TextAlignment verticalAlignment = text->verticalAlignment();
  const bool bAutoIndent = textInfo.IsAutoIndent();

  struct QueuedQuad {
    Rc<Texture> texture;
    Array<Vertex2D, 4> corners;
  };
  Vec<QueuedQuad> borderQuads;
  Vec<QueuedQuad> fillQuads;

  auto emitGlyph = [&](const u32 code, const TextFont &glyphFont, const TextStyle &style, const vec2 drawPos) {
    const Rc<SDL::Font> fillFont = _ResolveSpanFont(text, style, 0);
    if (!fillFont) return;

    const Option<AtlasGlyph> fillGlyph = mAtlas.getOrCreate(fillFont, code, 0);
    if (!fillGlyph) return;

    const int borderW = glyphFont.borderType != TextBorderType::None ? std::max(glyphFont.borderWidth, 0) : 0;
    if (borderW > 0) {
      const bool shadow = glyphFont.borderType == TextBorderType::Shadow;
      const Rc<SDL::Font> borderFont = shadow ? fillFont : _ResolveSpanFont(text, style, borderW);
      const Option<AtlasGlyph> borderGlyph = shadow ? fillGlyph : mAtlas.getOrCreate(borderFont, code, borderW);
      if (borderGlyph) {
        const vec2 borderPos = shadow ? drawPos + vec2(static_cast<float>(borderW)) : drawPos;
        borderQuads.push_back(QueuedQuad{
          .texture = borderGlyph->texture,
          .corners = makeGlyphQuad(*borderGlyph, borderPos, glyphFont.borderColor, glyphFont.borderColor),
        });
      }
      render->addBorderedGlyph(BorderedGlyph{
        .font = fillFont,
        .borderFont = borderFont ? borderFont : fillFont,
        .borderOffset = !borderFont ? 0 : shadow ? borderW : -borderW,
        .code = code,
        .position = drawPos,
        .topColor = glyphFont.color.first,
        .bottomColor = glyphFont.color.second,
        .borderColor = glyphFont.borderColor,
      });
    }

    fillQuads.push_back(QueuedQuad{
      .texture = fillGlyph->texture,
      .corners = makeGlyphQuad(*fillGlyph, drawPos, glyphFont.color.first, glyphFont.color.second),
    });
  };

  vec2 pos{0.0f, 0.0f};
  switch (verticalAlignment) {
  case TextAlignment::Center:
    pos.y = maxHeight / 2.0f - textInfo.GetTotalHeight() / 2.0f;
    break;
  case TextAlignment::Bottom:
    pos.y = maxHeight - textInfo.GetTotalHeight();
    break;
  case TextAlignment::Top:
  default:
    break;
  }
  pos.y += static_cast<float>(margin.y());

  const int lineStart = textInfo.GetValidStartLine() - 1;
  const int lineEnd = textInfo.GetValidEndLine() - 1;
  const int lineCount = static_cast<int>(textInfo.GetLineCount());

  for (int iLine = lineStart; iLine <= lineEnd && iLine >= 0 && iLine < lineCount; ++iLine) {
    const auto &[width, height, glyphs, ruby] = textInfo.GetTextLine(iLine);

    pos.x = iLine == 0 ? static_cast<float>(margin.x()) : 0.0f;

    switch (horizontalAlignment) {
    case TextAlignment::Center:
      pos.x = maxWidth / 2.0f - width / 2.0f;
      break;
    case TextAlignment::Right:
      pos.x = maxWidth - width;
      break;
    case TextAlignment::Left:
    default:
      if (iLine >= 1 && bAutoIndent) pos.x = text->fontSize();
      break;
    }

    if (maxHeight > 0.0f && pos.y + height > maxHeight) break;

    for (const auto &[code, offset, style] : glyphs) {
      const TextFont glyphFont = resolveFontColors(dxFont, style);
      emitGlyph(code, glyphFont, style, pos + offset + style.offset);
    }

    for (const RubyPlacement &rb : ruby) {
      const TextFont rubyFont = resolveFontColors(dxFont, rb.style);
      const Rc<SDL::Font> rubySdlFont = _ResolveSpanFont(text, rb.style, 0);
      if (!rubySdlFont) continue;

      float rx = pos.x + rb.offset.x;
      const char *ptr = rb.text.data();
      size_t remaining = rb.text.size();
      while (remaining > 0) {
        const u32 code = SDL::StepUTF8(&ptr, &remaining);
        if (code == 0) break;
        emitGlyph(code, rubyFont, rb.style, vec2(rx, pos.y + rb.offset.y));

        int minx = 0, maxx = 0, miny = 0, maxy = 0, advance = 0;
        rubySdlFont->GetGlyphMetrics(code, &minx, &maxx, &miny, &maxy, &advance);
        rx += static_cast<float>(advance);
      }
    }

    pos.y += height + text->linePitch();
  }

  // Emit all borders/shadows behind all fills so outlines never obscure neighbouring characters
  // and all quads on the same atlas page merge into a single QuadBatch2D draw call.
  for (const auto &q : borderQuads) render->addQuad(q.texture, q.corners);
  for (const auto &q : fillQuads) render->addQuad(q.texture, q.corners);

  return render;
}

namespace {
// Font number `index` of a font file that is (and stays) in memory; null if it cannot be opened
TTF_Font *openFontInMemory(const Vec<u8> &bytes, const int index, const float size) {
  SDL_IOStream *io = SDL_IOFromConstMem(bytes.data(), bytes.size());
  if (!io) return nullptr;

  const SDL_PropertiesID props = SDL_CreateProperties();
  if (!props) {
    SDL_CloseIO(io);
    return nullptr;
  }
  SDL_SetPointerProperty(props, TTF_PROP_FONT_CREATE_IOSTREAM_POINTER, io);
  SDL_SetBooleanProperty(props, TTF_PROP_FONT_CREATE_IOSTREAM_AUTOCLOSE_BOOLEAN, true);
  SDL_SetFloatProperty(props, TTF_PROP_FONT_CREATE_SIZE_FLOAT, size);
  SDL_SetNumberProperty(props, TTF_PROP_FONT_CREATE_FACE_NUMBER, index);
  TTF_Font *font = TTF_OpenFontWithProperties(props);
  SDL_DestroyProperties(props);
  return font;
}
} // namespace

Rc<SDL::Font> TextRenderer::_OpenFont(
  const String &source, const float size, const SDL::FontStyleFlags style, const int outline
) {
  const FontInstanceKey key{source, toQuarterPx(size), style, std::max(outline, 0)};
  if (const auto it = mFonts.find(key); it != mFonts.end()) return it->second;

  auto holder = std::make_shared<FontHolder>();
  try {
    if (const auto custom = mCustomSources.find(source); custom != mCustomSources.end()) {
      holder->memoryBacking = custom->second.bytes;
      TTF_Font *raw = openFontInMemory(*holder->memoryBacking, custom->second.index, size);
      if (!raw) return nullptr;
      holder->font = SDL::Font(raw);
    } else {
      holder->font = SDL::Font(source, size);
    }
  } catch (...) {
    return nullptr;
  }

  if (style != SDL::STYLE_NORMAL) holder->font.SetStyle(style);
  if (outline > 0) holder->font.SetOutline(outline);

  // Attach the engine's default font as a fallback when opening any other face, so missing
  // CJK/symbol glyphs render cleanly instead of tofu.
  if (mDefaultFontPath && source != *mDefaultFontPath) {
    if (Rc<SDL::Font> fb = _OpenFont(*mDefaultFontPath, size, style, outline)) {
      if (TTF_AddFallbackFont(holder->font.get(), fb->get())) holder->fallback = MOVE(fb);
    }
  }

  Rc<SDL::Font> result{holder, &holder->font};
  mFonts.emplace(key, result);
  return result;
}

Rc<SDL::Font> TextRenderer::font(
  const String &source, const float size, const SDL::FontStyleFlags style, const int outline
) {
  Lock lock(mFontsLock);
  return _OpenFont(source, size, style, outline);
}

size_t TextRenderer::openFontCount() {
  Lock lock(mFontsLock);
  return mFonts.size();
}

Option<TextRenderer::ResolvedFace> TextRenderer::resolveFace(const String &faceName, const bool bold, const bool italic) {
  if (faceName.empty()) return None;

  // 1. Check loaded custom/bundled fonts first (by alias, family name, or sanitized path).
  {
    Lock lock(mFontsLock);
    auto found = mCustomNames.find(asciiLower(faceName));
    if (found == mCustomNames.end()) {
      if (const auto sanitized = Path::sanitize(faceName)) found = mCustomNames.find(asciiLower(*sanitized));
    }
    if (found != mCustomNames.end()) {
      const CustomFace &face = System::pickFace(found->second, bold, italic);
      return ResolvedFace{.source = face.source, .hasRealBold = face.bold, .hasRealItalic = face.italic};
    }
  }

  // 2. Check OS-installed fonts (preferring real bold/italic faces when requested).
  const auto styledPath = System::getSystemFontFilePath(faceName, bold, italic);
  if (!styledPath) return None;

  bool hasRealBold = false;
  bool hasRealItalic = false;
  if (bold || italic) {
    const auto regularPath = System::getSystemFontFilePath(faceName, false, false);
    if (regularPath && *styledPath != *regularPath) {
      hasRealBold = bold;
      hasRealItalic = italic;
    }
  }

  return ResolvedFace{
    .source = styledPath->string(),
    .hasRealBold = hasRealBold,
    .hasRealItalic = hasRealItalic,
  };
}

String TextRenderer::defaultFontPath() {
  Lock lock(mFontsLock);
  if (!mDefaultFontResolved) {
    mDefaultFontResolved = true;
    if (_OpenFont(SystemFont::GOTHIC, 20.0f, SDL::STYLE_NORMAL, 0)) {
      mDefaultFontPath = SystemFont::GOTHIC;
    } else {
      for (const char *face : {"Meiryo", "Yu Gothic", "Segoe UI", "MS Gothic", "Hiragino Sans", "Noto Sans CJK JP", "Noto Sans JP",
                               "IPAexGothic", "IPAGothic", "TakaoGothic", "VL Gothic", "DejaVu Sans", "Liberation Sans", "Arial"}) {
        const auto path = System::getSystemFontFilePath(face);
        if (path && _OpenFont(path->string(), 20.0f, SDL::STYLE_NORMAL, 0)) {
          mDefaultFontPath = path->string();
          break;
        }
      }
    }
  }
  if (!mDefaultFontPath) throw Exception("Text: no usable system font found");
  return *mDefaultFontPath;
}

bool TextRenderer::addFontFromFile(const Str path, const Str alias) {
  const Rc<Stream> stream = engine().files().getFileStream(path);
  if (!stream) {
    DNH_LOG_ERROR("addFontFromFile: Font file not found. [{}]", path);
    return false;
  }

  const size_t size = stream->length();
  if (size == 0) {
    DNH_LOG_ERROR("addFontFromFile: Font file is empty. [{}]", path);
    return false;
  }

  auto bytes = std::make_shared<Vec<u8>>(size);
  stream->seek(0);
  if (stream->read(bytes->data(), size) != size) {
    DNH_LOG_ERROR("addFontFromFile: Failed to read font file. [{}]", path);
    return false;
  }

  // Validate that SDL_ttf can actually open this font before registering it.
  TTF_Font *probe = openFontInMemory(*bytes, 0, 20.0f);
  if (!probe) {
    DNH_LOG_ERROR("addFontFromFile: Invalid font file. [{}] ({})", path, SDL_GetError());
    return false;
  }
  TTF_CloseFont(probe);

  const String canonicalPath = Path::sanitize(path).value_or(String(path));
  const String pathName = asciiLower(canonicalPath);
  Vec<System::FontFileFace> fileFaces = System::readFontFaces(*bytes);
  if (fileFaces.empty()) fileFaces.push_back({.style = {.regular = true, .plain = true}}); // (no usable names: by path and alias only)

  size_t familyNames = 0;
  {
    Lock lock(mFontsLock);

    // Loading the same file again keeps the fonts already open from it
    const auto known = mCustomNames.find(pathName);
    const bool same = known != mCustomNames.end() && *known->second.front().bytes == *bytes;
    if (same) bytes = known->second.front().bytes;
    const String base = same ? known->second.front().source.substr(0, known->second.front().source.rfind('#'))
                             : std::format("custom-font:{}", mNextCustomFont++);

    // Adds a face to a name, in place of the one with the same style
    const auto addFace = [](Vec<CustomFace> &faces, const CustomFace &face) {
      if (const auto it = ranges::find_if(faces, [&](const CustomFace &f) { return f.sameStyle(face); }); it != faces.end()) {
        *it = face;
      } else {
        faces.push_back(face);
      }
    };

    Vec<CustomFace> named; // what the path and the alias stand for: the first font of the file, with its family's others in there
    for (const System::FontFileFace &fileFace : fileFaces) {
      const CustomFace face{
        fileFace.style, std::format("{}#{}", base, fileFace.index), bytes, fileFace.index,
        fileFace.families.empty() ? String{} : fileFace.families.front()
      };
      mCustomSources.insert_or_assign(face.source, face);
      for (const String &family : fileFace.families) addFace(mCustomNames[family], face);
      familyNames += fileFace.families.size();
      if (named.empty() || (!face.family.empty() && face.family == named.front().family)) addFace(named, face);
    }

    if (!alias.empty()) {
      Vec<CustomFace> &faces = mCustomNames[asciiLower(String(alias))];
      if (!faces.empty() && (faces.front().family.empty() || faces.front().family != named.front().family)) faces.clear();
      for (const CustomFace &face : named) addFace(faces, face);
    }
    mCustomNames.insert_or_assign(pathName, MOVE(named));
  }

  DNH_LOG_INFO("addFontFromFile: Font loaded. [{}] ({} family names)", canonicalPath, familyNames);
  return true;
}

//*******************************************************************
// Text
// テキスト描画
//*******************************************************************
Text::Text() {
  mFont.color.first = {255, 255, 255, 255};
  mFont.color.second = {255, 255, 255, 255};
  mFont.borderType = TextBorderType::None;
  mFont.borderWidth = 0;
  mFont.borderColor = {255, 255, 255, 255};

  TextRenderer &renderer = engine().graphics().textRenderer();
  mFontPath = renderer.defaultFontPath();
  mFont.mSDLFont = renderer.font(mFontPath, mFontSize);
  if (!mFont.mSDLFont) throw Exception("Text: no usable system font found");
}

Text::~Text() = default;

bool Text::fontFace(const String &faceName) {
  TextRenderer &renderer = engine().graphics().textRenderer();
  const auto resolved = renderer.resolveFace(faceName, false, false);
  if (!resolved) return false;

  Rc<SDL::Font> font = renderer.font(resolved->source, mFontSize);
  if (!font) return false;
  mFont.mSDLFont = MOVE(font);
  mFontPath = resolved->source;
  mFontFamily = faceName;
  return true;
}

void Text::fontSize(const float size) {
  if (size == mFontSize && mFont.mSDLFont) return;
  Rc<SDL::Font> font = engine().graphics().textRenderer().font(mFontPath, size);
  if (!font) return;
  mFont.mSDLFont = MOVE(font);
  mFontSize = size;
}

void Text::Copy(const Text &src) {
  mFont = src.mFont;
  mFontPath = src.mFontPath;
  mFontFamily = src.mFontFamily;
  mFontSize = src.mFontSize;
  mMarkupScale = src.mMarkupScale;
  mBaseStyle = src.mBaseStyle;
  mPosition = src.mPosition;
  mMaxSize = src.mMaxSize;
  mSidePitch = src.mSidePitch;
  mLinePitch = src.mLinePitch;
  mFixedWidth = src.mFixedWidth;
  mMargin = src.mMargin;
  mHorizontalAlignment = src.mHorizontalAlignment;
  mVerticalAlignment = src.mVerticalAlignment;
  mVertexColor = src.mVertexColor;
  mPermitCamera = src.mPermitCamera;
  mSyntacticAnalysis = src.mSyntacticAnalysis;
  mShader = src.mShader;
  mText = src.mText;
}

TextInfo Text::createTextInfo() { return engine().graphics().textRenderer().createTextInfo(this); }

Rc<TextRenderObject> Text::createRenderObject() {
  TextRenderer &renderer = engine().graphics().textRenderer();
  const TextInfo textInfo = renderer.createTextInfo(this);
  return renderer.createRenderObject(this, textInfo);
}

Rc<TextRenderObject> Text::createRenderObject(const TextInfo &textInfo) {
  return engine().graphics().textRenderer().createRenderObject(this, textInfo);
}
