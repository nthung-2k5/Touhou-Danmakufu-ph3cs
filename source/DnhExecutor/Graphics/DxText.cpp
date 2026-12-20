#include "DxText.hpp"

#include "Core/Functional.hpp"
#include "Core/Sync.hpp"

#include <glm/ext/matrix_transform.hpp>

#include "Camera.hpp"
#include "Core/Log.hpp"
#include "FrameRenderer.hpp"
#include "Graphics.hpp"
#include "RenderObject.hpp"
#include "Texture.hpp"
#include "Utility/MarkupParser.hpp"
#include "Utility/System.hpp"
#include "Engine.hpp"

using namespace danmakufu;

//*******************************************************************
// CharGlyph
//*******************************************************************
CharGlyph::CharGlyph(const u32 code) : mGlyphCode{code} {}

bool CharGlyph::create(Mutex & /*mutex*/, SDL::FontRef font, const TextFont *textFont) {
  // The caller (TextRenderer::createRenderObject) already holds TextRenderer::mLock - taking the same
  // non-recursive mutex again here deadlocked every glyph build, so the lock is the caller's job.

  const u8color4 colorTop = textFont->color.first;
  const u8color4 colorBottom = textFont->color.second;
  const u8color4 colorBorder = textFont->borderColor;
  const TextBorderType typeBorder = textFont->borderType;
  const int widthBorder = typeBorder != TextBorderType::None ? textFont->borderWidth : 0;

  SDL::Surface fillSurf = font.RenderGlyph_Blended(mGlyphCode, SDL::Color{255, 255, 255, 255});
  if (!fillSurf) return false;

  const int fw = fillSurf.GetWidth();
  const int fh = fillSurf.GetHeight();

  int minx = 0, maxx = 0, miny = 0, maxy = 0, advance = 0;
  font.GetGlyphMetrics(mGlyphCode, &minx, &maxx, &miny, &maxy, &advance);

  const int totalW = fw + widthBorder * 2;
  const int totalH = fh + widthBorder * 2;
  if (totalW <= 0 || totalH <= 0 || totalW >= 8192 || totalH >= 8192) return false;

  mSize = uvec2{static_cast<u32>(advance + widthBorder * 2), static_cast<u32>(font.GetHeight() + widthBorder * 2)};
  mMaxSize = uvec2{static_cast<u32>(totalW), static_cast<u32>(totalH)};
  // SDL_ttf's glyph surface is the whole character cell (advance wide, line high) with the glyph already
  // placed inside it, so the only offset left is the extra border padding around the cell.
  mBearing = ivec2{-widthBorder, -widthBorder};

  Vec<u8> pixels(static_cast<size_t>(totalW) * totalH * 4, 0);
  auto blendPixel = [&](const int x, const int y, u8color4 c) {
    if (x < 0 || x >= totalW || y < 0 || y >= totalH || c.a() == 0) return;
    const size_t idx = (static_cast<size_t>(y) * totalW + x) * 4;
    const float srcA = c.a() / 255.0f;
    const float dstA = pixels[idx + 3] / 255.0f;
    const float outA = srcA + dstA * (1.0f - srcA);
    if (outA <= 0.0f) return;
    auto blendCh = [&](const u8 s, const u8 d) {
      const float v = (s * srcA + d * dstA * (1.0f - srcA)) / outA;
      return static_cast<u8>(std::clamp(v, 0.0f, 255.0f));
    };
    pixels[idx + 0] = blendCh(c.r(), pixels[idx + 0]);
    pixels[idx + 1] = blendCh(c.g(), pixels[idx + 1]);
    pixels[idx + 2] = blendCh(c.b(), pixels[idx + 2]);
    pixels[idx + 3] = static_cast<u8>(std::clamp(outA * 255.0f, 0.0f, 255.0f));
  };

  if (widthBorder > 0) {
    font.SetOutline(widthBorder);
    SDL::Surface borderSurf = font.RenderGlyph_Blended(
      mGlyphCode, SDL::Color{colorBorder.r(), colorBorder.g(), colorBorder.b(), 255}
    );
    font.SetOutline(0);

    if (borderSurf) {
      auto blk = borderSurf.Lock();
      const int bw = borderSurf.GetWidth();
      const int bh = borderSurf.GetHeight();
      for (int y = 0; y < bh; ++y) {
        for (int x = 0; x < bw; ++x) {
          const SDL::Color px = SDL::ReadSurfacePixel(blk, SDL::Point{x, y});
          blendPixel(x, y, u8color4(colorBorder.r(), colorBorder.g(), colorBorder.b(), px.a));
        }
      }
    }
  }

  {
    auto flk = fillSurf.Lock();
    for (int y = 0; y < fh; ++y) {
      const float t = fh > 1 ? static_cast<float>(y) / static_cast<float>(fh - 1) : 0.0f;
      const u8 r = static_cast<u8>(std::lerp(static_cast<float>(colorTop.r()), static_cast<float>(colorBottom.r()), t));
      const u8 g = static_cast<u8>(std::lerp(static_cast<float>(colorTop.g()), static_cast<float>(colorBottom.g()), t));
      const u8 b = static_cast<u8>(std::lerp(static_cast<float>(colorTop.b()), static_cast<float>(colorBottom.b()), t));
      for (int x = 0; x < fw; ++x) {
        const SDL::Color px = SDL::ReadSurfacePixel(flk, SDL::Point{x, y});
        blendPixel(x + widthBorder, y + widthBorder, u8color4(r, g, b, px.a));
      }
    }
  }

  // createAnonymousFromPixels(), not createFromPixels(): each glyph raster gets a unique
  // debug name (there is no shared identity to cache under - CharCache is the only owner
  // of this Rc<Texture>), so going through the shared name->asset cache would grow it by
  // one permanently-dead entry per glyph ever drawn.
  static std::atomic<u64> nextGlyphTextureId{0};
  const String debugName = std::format(
    "glyph_{}_{}", static_cast<unsigned long long>(mGlyphCode), nextGlyphTextureId++
  );
  mTexture = TextureManager::instance().createAnonymousFromPixels(
    debugName, static_cast<u32>(totalW), static_cast<u32>(totalH), MOVE(pixels)
  );

  return mTexture != nullptr && mTexture->state() != AssetState::Error;
}

//*******************************************************************
// CharCache
//*******************************************************************
CharCache::CharCache() { countPri_ = 0; }

CharCache::~CharCache() { clear(); }

void CharCache::arrange() {
  countPri_ = 0;

  BTreeMap<int, CharCacheKey> mapPriKeyLast = mPriorityKeyMap;

  mPriorityKeyMap.clear();
  mKeyPriorityMap.clear();

  for (auto &key : mapPriKeyLast | views::values) {
    int pri = countPri_;

    mPriorityKeyMap[pri] = key;
    mKeyPriorityMap[key] = pri;

    countPri_++;
  }
}

void CharCache::clear() {
  mPriorityKeyMap.clear();
  mKeyPriorityMap.clear();
  mCache.clear();
}

CharGlyph *CharCache::glyph(const CharCacheKey &key) {
  const auto itr = mCache.find(key);
  if (itr != mCache.end()) {
    return &itr->second;
    /*
                    //キーの優先順位をトップにする
                    int tPri = mKeyPriorityMap[key];
                    mPriorityKeyMap.erase(tPri);

                    countPri_++;
                    int nPri = countPri_;
                    mKeyPriorityMap[key] = nPri;
                    mPriorityKeyMap[nPri] = key;

                    if(countPri_ >= INT_MAX)
                    {
                            //再配置
                            _arrange();
                    }
    */
  }
  return nullptr;
}

CharGlyph *CharCache::addGlyph(const CharCacheKey &key, CharGlyph &&value) {
  if (mCache.size() >= MAX) {
    mCache.clear();
    /*
                    //優先度の低いキャッシュを削除
                    BTreeMap<int, CharCacheKey>::iterator itrMinPri = mPriorityKeyMap.begin();
                    int minPri = itrMinPri->first;
                    CharCacheKey keyMinPri = itrMinPri->second;

                    mCache.erase(keyMinPri);
                    mKeyPriorityMap.erase(keyMinPri);
                    mPriorityKeyMap.erase(minPri);
    */
  }

  // bool bExist = mCache.find(key) != mCache.end();
  // if (bExist) return;
  const auto [fst, snd] = mCache.insert({key, value});
  return &fst->second;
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

    String lowerStr = *str;
    ranges::transform(lowerStr, lowerStr.begin(), tolower);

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
      .rubyBase = getString(node, {"rb"}).value(),
      .rubyText = getString(node, {"rt"}).value(),
      .size = getFloat(node, {"sz"}),
      .weight = getFloat(node, {"wg"}),
      .leftMargin = getFloat(node, {"ox"}),
      .topMargin = getFloat(node, {"op"}),
    };
  }
};
} // namespace

//*******************************************************************
// TextRenderObject
//*******************************************************************
void TextRenderObject::enqueue(const RenderLayer layer, const u16 subLayer, const DrawKey &drawKey) {
  if (mSprites.empty()) return;

  if (!mGroupMatrix) mGroupMatrix = std::make_shared<mat4>();

  const vec2 pivot = mAutoCenter ? mCenter : vec2{0.f};
  mat4 mat = glm::translate(mat4{1.f}, vec3(mPosition, 0.f));
  mat = glm::rotate(mat, mAngle.y, vec3{0, 1, 0});
  mat = glm::rotate(mat, mAngle.x, vec3{1, 0, 0});
  mat = glm::rotate(mat, mAngle.z, vec3{0, 0, 1});
  mat = glm::scale(mat, mScale);
  mat = glm::translate(mat, vec3(-pivot, 0.f));
  *mGroupMatrix = mat;

  for (auto &sprite : mSprites) {
    sprite->color = mColor;
    sprite->blendMode = mBlendMode;
    sprite->material.shader = mShader;
    sprite->transform.relativeMatrix = mGroupMatrix;
    sprite->layer = layer;
    sprite->subLayer = subLayer;
    sprite->drawKey = drawKey;
    engine().frameRenderer().layers().enqueue(*sprite);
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

namespace {
// Applies a resolved TextStyle's size/weight/italic onto a shared SDL::Font before
// measuring/rendering with it - mirrors the old code's SelectObject(hDC, font) pattern of
// swapping in a differently-configured font per span, just mutating one shared SDL::Font in
// place instead of juggling GDI font handles.
void applyStyle(SDL::FontRef font, const TextStyle &style, const Text *dxText) {
  font.SetSize(static_cast<float>(style.size.value_or(dxText->fontSize())));
  SDL::FontStyleFlags flags = dxText->baseFontStyle() & SDL::STYLE_UNDERLINE;
  if (style.italic.value_or(dxText->isFontItalic())) flags |= SDL::STYLE_ITALIC;
  if (style.weight.value_or(dxText->fontWeight()) >= 700) flags |= SDL::STYLE_BOLD;
  font.SetStyle(flags);
}

// Merges a span's color overrides onto the Text's base TextFont - used as the CharCacheKey/
// CharGlyph::create font for glyphs from that span. Only RGB is overridden (TextStyle's colors
// are u8color3); alpha always comes from the base font.
TextFont resolveFont(const TextFont &base, const TextStyle &style) {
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

// Measures text (already tag-free - the caller resolved markup into spans) against font's
// CURRENT size/style, appending PlacedGlyphs to destLine and wrapping into new lines (pushed
// onto textInfo) whenever maxWidth is exceeded. Returns false if maxHeight was exceeded and the
// caller should stop laying out entirely (matches the old _GetTextInfoSub's "res=false" cutoff).
bool TextRenderer::_LayoutSpanText(
  TextLine &destLine, TextInfo &textInfo, const Str text, const TextStyle &style, const SDL::FontRef font, Text *dxText,
  float &totalWidth, float &totalHeight
) {
  const float sidePitch = dxText->sidePitch();
  const float linePitch = dxText->linePitch();
  const float maxWidth = static_cast<float>(dxText->maxWidth());
  const float maxHeight = static_cast<float>(dxText->maxHeight());
  const TextFont &dxFont = dxText->font();
  const float borderWidth = static_cast<float>(dxFont.borderType != TextBorderType::None ? dxFont.borderWidth : 0);
  const float lineHeight = static_cast<float>(font.GetHeight()) + borderWidth * 2.0f;

  const char *ptr = text.data();
  size_t remaining = text.size();

  while (remaining > 0) {
    const u32 code = SDL::StepUTF8(&ptr, &remaining);
    if (code == 0) break;

    int minx = 0, maxx = 0, miny = 0, maxy = 0, advance = 0;
    font.GetGlyphMetrics(code, &minx, &maxx, &miny, &maxy, &advance);
    // The original stepped by the cell width plus ONE border width (each glyph's cell carries a border on both sides, but
    // neighbours share the one between them).
    const float glyphWidth = static_cast<float>(advance) + borderWidth + sidePitch;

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

  const TextFont &font = dxText->font();
  if (!font.mSDLFont) return res;
  const SDL::FontRef sdlFont = *font.mSDLFont;

  const int borderWidth = font.borderType != TextBorderType::None ? font.borderWidth : 0;
  const irect margin = dxText->margin();

  const TextStyle baseStyle{
    .size = static_cast<int>(dxText->fontSize()),
    .weight = dxText->fontWeight(),
    .italic = dxText->isFontItalic(),
    .topColor = font.color.first.rgb(),
    .bottomColor = font.color.second.rgb(),
    .borderColor = font.borderColor.rgb(),
  };

  Vec<TextSpan> spans;
  if (dxText->isSyntacticAnalysis()) {
    const String text = _ReplaceRenderText(String(dxText->text()));
    const auto ast = MarkupParser::parse(text);
    const auto sequence = TextParser::convertSequence(ast);

    // Markup sizes and offsets are pixels as drawn: laid out at a multiple of the text's size, they are scaled with it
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
          [](const UnknownTag &) {
            // UnknownTag: ignored
          },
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

    applyStyle(sdlFont, style, dxText);

    if (ruby) {
      const float lineStartX = curLine.width;
      if (!_LayoutSpanText(curLine, res, text, style, sdlFont, dxText, totalWidth, totalHeight)) break;
      const float baseWidth = curLine.width - lineStartX;

      TextStyle rubyStyle = style;
      const int rubySize = ruby->size.value_or(dxText->fontSize() / 2);
      rubyStyle.size = rubySize;
      applyStyle(sdlFont, rubyStyle, dxText);

      curLine.rubies.emplace_back(
        vec2(lineStartX + ruby->margin.x, -static_cast<float>(rubySize) + ruby->margin.y),
        ruby->text,
        rubyStyle,
        baseWidth
      );

      applyStyle(sdlFont, style, dxText);
    } else {
      if (!_LayoutSpanText(curLine, res, text, style, sdlFont, dxText, totalWidth, totalHeight)) break;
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

// Looks up (or creates) the cached glyph bitmap for `code` at the given resolved font/style, and
// builds a fresh Sprite2D positioned at `offset` (+ the glyph's own bearing). Applies size/style
// to `font` itself first, so the CharCacheKey built here and the font state CharGlyph::create
// actually renders with are always in sync (see CharCacheKey's size_/weight_/italic_ fields).
Rc<Sprite2D> TextRenderer::_GetGlyphSprite(
  const u32 code, const TextFont &dxFont, const TextStyle &style, const SDL::FontRef font, Text *dxText,
  const vec2 offset
) {
  applyStyle(font, style, dxText);

  CharCacheKey key;
  key.mGlyphCode = code;
  key.font_ = dxFont;
  key.size_ = style.size.value_or(dxText->fontSize());
  key.weight_ = style.weight.value_or(dxText->fontWeight());
  key.italic_ = style.italic.value_or(dxText->isFontItalic());
  key.underline_ = dxText->isFontUnderline();

  CharGlyph *glyph = cache_.glyph(key);
  if (glyph == nullptr) {
    CharGlyph newGlyph(code);
    if (!newGlyph.create(mLock, font, &dxFont)) return nullptr;
    glyph = cache_.addGlyph(key, MOVE(newGlyph));
  }

  auto sprite = std::make_shared<Sprite2D>();
  sprite->material.texture = glyph->texture();
  sprite->sourceRect(rect(irect{0, 0, static_cast<int>(glyph->maxSize().x), static_cast<int>(glyph->maxSize().y)}));
  sprite->destinationRect(
    rect{0.0f, 0.0f, static_cast<float>(glyph->maxSize().x), static_cast<float>(glyph->maxSize().y)}
  );
  sprite->color = mVertexColor;
  sprite->transform.position = vec3(
    offset.x + static_cast<float>(glyph->bearing().x), offset.y + static_cast<float>(glyph->bearing().y), 0.0f
  );

  return sprite;
}

// Walks the already-laid-out TextInfo (see createTextInfo) line by line, applying
// horizontal/vertical alignment and margins, and builds one Sprite2D per glyph (base text and
// ruby annotations alike) via _GetGlyphSprite. Much simpler than the old code since layout
// (line-wrapping, per-glyph style resolution) already happened in createTextInfo - this is pure
// placement + cache lookup now, no GDI HDC/tag-scanner state machine.
Rc<TextRenderObject> TextRenderer::createRenderObject(Text *text, const TextInfo &textInfo) {
  Lock lock(mLock);

  auto render = std::make_shared<TextRenderObject>();
  render->position(vec2(text->position()));
  render->vertexColor(text->vertexColor());
  render->isPermitCamera(text->isPermitCamera());
  render->shader(text->shader());

  const TextFont &dxFont = text->font();
  if (!dxFont.mSDLFont) return render;
  const SDL::FontRef font = *dxFont.mSDLFont;

  const float maxWidth = static_cast<float>(text->maxWidth());
  const float maxHeight = static_cast<float>(text->maxHeight());
  const irect margin = text->margin();
  const TextAlignment horizontalAlignment = text->horizontalAlignment();
  const TextAlignment verticalAlignment = text->verticalAlignment();
  const bool bAutoIndent = textInfo.IsAutoIndent();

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
      const TextFont glyphFont = resolveFont(dxFont, style);
      if (Rc<Sprite2D> sprite = _GetGlyphSprite(code, glyphFont, style, font, text, pos + offset + style.offset))
        render->addGlyph(MOVE(sprite));
    }

    for (const RubyPlacement &rb : ruby) {
      const TextFont rubyFont = resolveFont(dxFont, rb.style);
      float rx = pos.x + rb.offset.x;
      const char *ptr = rb.text.data();
      size_t remaining = rb.text.size();
      while (remaining > 0) {
        const u32 code = SDL::StepUTF8(&ptr, &remaining);
        if (code == 0) break;
        if (Rc<Sprite2D> sprite = _GetGlyphSprite(code, rubyFont, rb.style, font, text, vec2(rx, pos.y + rb.offset.y)))
          render->addGlyph(MOVE(sprite));

        int minx = 0, maxx = 0, miny = 0, maxy = 0, advance = 0;
        font.GetGlyphMetrics(code, &minx, &maxx, &miny, &maxy, &advance);
        rx += static_cast<float>(advance);
      }
    }

    pos.y += height + text->linePitch();
  }

  return render;
}

namespace {
// The key of a font file at a size in TextRenderer::mFonts
String fontKey(const Str path, const float size) { return std::format("{}|{}", path, size); }
} // namespace

Rc<SDL::Font> TextRenderer::_OpenFont(const String &path, const float size) {
  const String key = fontKey(path, size);
  if (const auto it = mFonts.find(key); it != mFonts.end()) return it->second;
  try {
    Lock libraryLock(imageLibraryMutex());
    auto font = std::make_shared<SDL::Font>(path, size);
    mFonts.emplace(key, font);
    return font;
  } catch (...) {
    return nullptr; // (not remembered: a file that turns up later can still be opened)
  }
}

Rc<SDL::Font> TextRenderer::font(const String &path, const float size) {
  Lock lock(mFontsLock);
  return _OpenFont(path, size);
}

size_t TextRenderer::openFontCount() {
  Lock lock(mFontsLock);
  return mFonts.size();
}

String TextRenderer::defaultFontPath() {
  Lock lock(mFontsLock);
  if (!mDefaultFontResolved) {
    mDefaultFontResolved = true;
    // The engine's default gothic font isn't installed everywhere (Meiryo is missing on some Windows installs, and the Linux path
    // names one distribution's layout): fall back through common faces of every platform, Japanese ones first, rather than failing
    // to build text.
    if (_OpenFont(SystemFont::GOTHIC, 20.0f)) {
      mDefaultFontPath = SystemFont::GOTHIC;
    } else {
      for (const char *face : {"Meiryo", "Yu Gothic", "Segoe UI", "MS Gothic", "Hiragino Sans", "Noto Sans CJK JP", "Noto Sans JP",
                               "IPAexGothic", "IPAGothic", "TakaoGothic", "VL Gothic", "DejaVu Sans", "Liberation Sans", "Arial"}) {
        const auto path = System::getSystemFontFilePath(face);
        if (path && _OpenFont(path->string(), 20.0f)) {
          mDefaultFontPath = path->string();
          break;
        }
      }
    }
  }
  if (!mDefaultFontPath) throw Exception("Text: no usable system font found");
  return *mDefaultFontPath;
}

bool TextRenderer::addFontFromFile(const Str path) {
  const Rc<Stream> stream = engine().files().getFileStream(path);
  if (!stream) {
    throw Exception::fileNotFound(path);
  }

  const String name = Path::sanitize(path).value();
  Rc<SDL::Font> font;
  {
    Lock lock(mFontsLock);
    try {
      Lock libraryLock(imageLibraryMutex());
      font = std::make_shared<SDL::Font>(stream->baseStream(), 20.0f);
      mFonts.insert_or_assign(fontKey(name, 20.0f), font);
    } catch (...) {
    }
  }
  if (font) {
    DNH_LOG_INFO("addFontFromFile: Font loaded. [{}]", name);
  } else {
    DNH_LOG_ERROR("addFontFromFile: Failed to load font. [{}]", name);
  }
  return font != nullptr;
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

  // The default face, shared with every other text of it: nothing is opened here once a text has used it at this size
  TextRenderer &renderer = engine().graphics().textRenderer();
  mFontPath = renderer.defaultFontPath();
  mFont.mSDLFont = renderer.font(mFontPath, mFontSize);
  if (!mFont.mSDLFont) throw Exception("Text: no usable system font found");
}

Text::~Text() = default;

bool Text::fontFace(const String &faceName) {
  const auto path = System::getSystemFontFilePath(faceName);
  if (!path) return false;

  String file = path->string();
  Rc<SDL::Font> font = engine().graphics().textRenderer().font(file, mFontSize);
  if (!font) return false;
  mFont.mSDLFont = MOVE(font);
  mFontPath = MOVE(file);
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
  mFontSize = src.mFontSize;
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
  mText = src.mText;
}

TextInfo Text::createTextInfo() {
  TextRenderer &renderer = engine().graphics().textRenderer();

  renderer.vertexColor(mVertexColor);

  return renderer.createTextInfo(this);
}

Rc<TextRenderObject> Text::createRenderObject() {
  TextRenderer &renderer = engine().graphics().textRenderer();

  renderer.vertexColor(mVertexColor);

  const TextInfo textInfo = renderer.createTextInfo(this);
  return renderer.createRenderObject(this, textInfo);
}

Rc<TextRenderObject> Text::createRenderObject(const TextInfo &textInfo) {
  TextRenderer &renderer = engine().graphics().textRenderer();

  renderer.vertexColor(mVertexColor);
  return renderer.createRenderObject(this, textInfo);
}
