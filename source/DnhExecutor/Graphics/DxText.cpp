#include "DxText.hpp"

#include "Core/Functional.hpp"
#include "Core/Log.hpp"
#include "Core/Sync.hpp"

#include <atomic>
#include <cmath>
#include <cstring>
#include <format>
#include <glm/ext/matrix_transform.hpp>

#include "Camera.hpp"
#include "Engine.hpp"
#include "FrameRenderer.hpp"
#include "Graphics.hpp"
#include "RenderObject.hpp"
#include "Texture.hpp"
#include "Utility/MarkupParser.hpp"
#include "Utility/System.hpp"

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

const AtlasGlyph *GlyphAtlas::getOrCreate(const SDL::Font *font, const u32 code, const int outlineWidth) {
  if (!font) return nullptr;

  const GlyphKey key{font, code};
  if (const auto it = mGlyphs.find(key); it != mGlyphs.end()) return &it->second;

  SDL_Surface *surf = TTF_RenderGlyph_Blended(const_cast<TTF_Font *>(font->get()), code, SDL_Color{255, 255, 255, 255});
  if (!surf) return nullptr;

  Vec<u8> pixels;
  u32 w = 0, h = 0;
  const bool ok = extractRgbaPixels(surf, pixels, w, h);
  SDL_DestroySurface(surf);
  if (!ok || w == 0 || h == 0 || w >= 8192 || h >= 8192) return nullptr;

  AtlasGlyph glyph;
  glyph.size = uvec2{w, h};
  glyph.bearing = ivec2{-outlineWidth, -outlineWidth};

  // Oversized glyph fallback: allocate a dedicated anonymous texture if it cannot fit in a page.
  if (w + PADDING * 2 > PAGE_SIZE || h + PADDING * 2 > PAGE_SIZE) {
    static std::atomic<u64> nextOversizedId{0};
    const String name = std::format("__glyph_oversized_{}_{}", code, nextOversizedId++);
    glyph.texture = TextureManager::instance().createAnonymousFromPixels(name, w, h, MOVE(pixels));
    if (!glyph.texture || glyph.texture->state() == AssetState::Error) return nullptr;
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
      if (!newPage.texture || newPage.texture->state() == AssetState::Error) return nullptr;
      if (!allocateInPage(newPage, w, h, x, y)) return nullptr;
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

  const auto [it, inserted] = mGlyphs.emplace(key, MOVE(glyph));
  return &it->second;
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
void TextRenderObject::addQuad(const Rc<Texture> &texture, const Array<Vertex2D, 4> &corners) {
  if (!texture) return;

  if (mBatches.empty() || mBatches.back()->material.texture != texture || mBatches.back()->full()) {
    auto batch = std::make_shared<QuadBatch2D>();
    batch->material.texture = texture;
    mBatches.push_back(MOVE(batch));
  }
  mBatches.back()->addQuad(corners);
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

  for (auto &batch : mBatches) {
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
  mMemoryFonts.clear();
}

void TextRenderer::clearCache() {
  Lock lock(mLock);
  mAtlas.clear();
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

    const AtlasGlyph *fillGlyph = mAtlas.getOrCreate(fillFont.get(), code, 0);
    if (!fillGlyph) return;

    const int borderW = glyphFont.borderType != TextBorderType::None ? std::max(glyphFont.borderWidth, 0) : 0;
    if (borderW > 0) {
      if (glyphFont.borderType == TextBorderType::Full) {
        if (const Rc<SDL::Font> outlineFont = _ResolveSpanFont(text, style, borderW)) {
          if (const AtlasGlyph *outlineGlyph = mAtlas.getOrCreate(outlineFont.get(), code, borderW)) {
            borderQuads.push_back(QueuedQuad{
              .texture = outlineGlyph->texture,
              .corners = makeGlyphQuad(*outlineGlyph, drawPos, glyphFont.borderColor, glyphFont.borderColor),
            });
          }
        }
      } else if (glyphFont.borderType == TextBorderType::Shadow) {
        const vec2 shadowPos = drawPos + vec2(static_cast<float>(borderW), static_cast<float>(borderW));
        borderQuads.push_back(QueuedQuad{
          .texture = fillGlyph->texture,
          .corners = makeGlyphQuad(*fillGlyph, shadowPos, glyphFont.borderColor, glyphFont.borderColor),
        });
      }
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

Rc<SDL::Font> TextRenderer::_OpenFont(
  const String &source, const float size, const SDL::FontStyleFlags style, const int outline
) {
  const FontInstanceKey key{source, toQuarterPx(size), style, std::max(outline, 0)};
  if (const auto it = mFonts.find(key); it != mFonts.end()) return it->second.font;

  FontEntry entry;
  try {
    if (const auto memIt = mMemoryFonts.find(source); memIt != mMemoryFonts.end()) {
      entry.memoryBacking = memIt->second;
      SDL_IOStream *io = SDL_IOFromConstMem(entry.memoryBacking->data(), entry.memoryBacking->size());
      if (!io) return nullptr;
      TTF_Font *raw = TTF_OpenFontIO(io, true, size);
      if (!raw) return nullptr;
      entry.font = std::make_shared<SDL::Font>(raw);
    } else {
      entry.font = std::make_shared<SDL::Font>(source, size);
    }
  } catch (...) {
    return nullptr;
  }

  if (style != SDL::STYLE_NORMAL) entry.font->SetStyle(style);
  if (outline > 0) entry.font->SetOutline(outline);

  // Attach the engine's default font as a fallback when opening any other face, so missing
  // CJK/symbol glyphs render cleanly instead of tofu.
  if (mDefaultFontPath && source != *mDefaultFontPath) {
    if (Rc<SDL::Font> fb = _OpenFont(*mDefaultFontPath, size, style, outline)) {
      if (TTF_AddFallbackFont(entry.font->get(), fb->get())) {
        entry.fallback = MOVE(fb);
      }
    }
  }

  Rc<SDL::Font> result = entry.font;
  mFonts.emplace(key, MOVE(entry));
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
    const String lower = asciiLower(faceName);
    if (mMemoryFonts.contains(lower)) {
      return ResolvedFace{.source = lower, .hasRealBold = false, .hasRealItalic = false};
    }
    if (const auto sanitized = Path::sanitize(faceName)) {
      const String lowerPath = asciiLower(*sanitized);
      if (mMemoryFonts.contains(lowerPath)) {
        return ResolvedFace{.source = lowerPath, .hasRealBold = false, .hasRealItalic = false};
      }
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
  SDL_IOStream *io = SDL_IOFromConstMem(bytes->data(), bytes->size());
  TTF_Font *probe = io ? TTF_OpenFontIO(io, true, 20.0f) : nullptr;
  if (!probe) {
    DNH_LOG_ERROR("addFontFromFile: Invalid font file. [{}] ({})", path, SDL_GetError());
    return false;
  }
  TTF_CloseFont(probe);

  const String canonicalPath = Path::sanitize(path).value_or(String(path));
  const Vec<String> families = System::readFontFamilyNames(*bytes);

  {
    Lock lock(mFontsLock);
    mMemoryFonts.insert_or_assign(asciiLower(canonicalPath), bytes);
    if (!alias.empty()) {
      mMemoryFonts.insert_or_assign(asciiLower(String(alias)), bytes);
    }
    for (const String &family : families) {
      mMemoryFonts.insert_or_assign(asciiLower(family), bytes);
    }
  }

  DNH_LOG_INFO("addFontFromFile: Font loaded. [{}] ({} family names)", canonicalPath, families.size());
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
