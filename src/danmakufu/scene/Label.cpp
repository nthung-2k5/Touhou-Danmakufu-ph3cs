#include "danmakufu/scene/Label.hpp"

#include "danmakufu/core/Log.hpp"
#include "danmakufu/utility/System.hpp"

using namespace danmakufu;

namespace {
constexpr const char *FACE = "MS Gothic";
constexpr float MIN_OUTLINE_SIZE = 24.f;
} // namespace

Label::Label(const String &text, const vec2 position, const LabelStyle &style)
    : mPosition{position}, mStyle{style} {
  rebuild(style, text);
}

void Label::rebuild(const LabelStyle &style, const String &text) {
  mText = std::make_unique<Text>();

  // The original always used MS Gothic; fall back to the engine default (Meiryo) when it isn't installed.
  static const bool hasFace = [] { return System::getSystemFontFilePath(FACE).has_value(); }();
  if (hasFace) mText->fontFace(FACE);

  // MS Gothic ships embedded bitmap strikes for small sizes, and FreeType uses them instead of the outline:
  // no outline stroke, no bold. Build small text at 24 (a real outline glyph) and draw it scaled down.
  mSupersample = style.size < MIN_OUTLINE_SIZE ? std::ceil(MIN_OUTLINE_SIZE / style.size) : 1.f; // (whole factor: no blur)
  const float f = mSupersample;

  mText->fontSize(style.size * f);
  mText->isFontBold(style.bold);
  mText->fontTopColor(style.top);
  mText->fontBottomColor(style.bottom);
  mText->fontBorderType(style.border);
  // (the original's border fades out over its width, so it reads thinner than SDL_ttf's solid stroke of the same width)
  mText->fontBorderWidth(static_cast<int>(f > 1.f ? std::round(style.borderWidth * f * 0.75f) : style.borderWidth));
  mText->fontBorderColor(style.borderColor);
  mText->isSyntacticAnalysis(style.markup);
  mText->maxWidth(static_cast<int>(static_cast<float>(style.maxWidth) * f));
  mText->linePitch(style.linePitch * f);
  mText->horizontalAlignment(style.horizontalAlignment);
  mText->text(text);

  const TextInfo info = mText->createTextInfo();
  mBase = mText->createRenderObject(info);
  mWidth = static_cast<float>(info.GetTotalWidth()) / f;
  mHeight = static_cast<float>(info.GetTotalHeight()) / f;
  mGlow.reset();
}

void Label::enqueue(const RenderLayer layer, const u16 subLayer) {
  if (!mBase) return;

  mBase->position(mPosition);
  mBase->scale(vec3{1.f / mSupersample, 1.f / mSupersample, 1.f});
  mBase->vertexColor(mVertexColor);
  mBase->enqueue(layer, subLayer);
}

void Label::enqueueGlow(const u8 level, const RenderLayer layer, const u16 subLayer) {
  if (!mBase || level == 0) return;

  if (!mGlow) {
    mGlow = mText->createRenderObject();
    mGlow->blendMode(BlendMode::ADD_RGB);
  }

  mGlow->position(mPosition);
  mGlow->scale(vec3{1.f / mSupersample, 1.f / mSupersample, 1.f});
  mGlow->vertexColor(u8color4(level, level, level, 255));
  mGlow->enqueue(layer, subLayer);
}
