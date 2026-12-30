#include "danmakufu/script/TextObject.hpp"

#include "danmakufu/core/Math.hpp"
#include "danmakufu/graphics/ArgbColor.hpp"
#include "danmakufu/graphics/Shader.hpp"
#include "danmakufu/graphics/Types.hpp"
#include "danmakufu/script/ColorMath.hpp"
#include "danmakufu/script/ScriptObject.hpp"
#include "danmakufu/text/TextRenderer.hpp"
#include "danmakufu/text/Text.hpp"
#include "danmakufu/utility/System.hpp"

using namespace danmakufu;
using namespace danmakufu::script;

//****************************************************************************
// TextObject
//****************************************************************************
TextObject::TextObject() {
  typeObject_ = TypeObject::Text;
  change_ = CHANGE_ALL;
  bAutoCenter_ = true;
  center_ = vec2(0.f);

  // Like the original, script text is MS Gothic unless a font is asked for (the engine default, Meiryo, is much wider).
  static const bool hasFace = [] { return System::getSystemFontFilePath("MS Gothic").has_value(); }();
  if (hasFace) text_.fontFace("MS Gothic");
}

void TextObject::Clone(ObjectBase *_src) {
  DrawableObject::Clone(_src);

  auto src = (TextObject *)_src;

  change_ = CHANGE_ALL;

  text_.Copy(src->text_);

  textInfo_ = {};
  objRender_ = nullptr;
  _UpdateRenderer();

  center_ = src->center_;
  bAutoCenter_ = src->bAutoCenter_;
}

// Bypasses the base class's generic mRenderObject-based Render() entirely (mRenderObject stays
// null for this class) - Text's own TextRenderObject already holds one Sprite2D per glyph, so
// this just syncs the group transform/color from the usual D3D9-shaped fields and enqueues.
void TextObject::Render() {
  if (!bVisible_) return; // (the other render objects check this through RenderObject::visible)
  text_.position(ivec2(static_cast<int>(position_.x), static_cast<int>(position_.y)));
  _UpdateRenderer();
  if (!objRender_) return;

  objRender_->position(vec2(position_.x, position_.y));
  objRender_->angle(vec3(angle_.x, angle_.y, angle_.z));
  objRender_->scale(vec3(scale_.x / supersample_, scale_.y / supersample_, scale_.z));
  objRender_->vertexColor(ColorMath::ARGBToColor(color_));
  objRender_->blendMode(typeBlend_);
  objRender_->transCenter(center_ * supersample_);
  objRender_->autoCenter(bAutoCenter_);

  objRender_->enqueue(layer_, subLayer_, drawKey_);
}

// MS Gothic ships embedded bitmap strikes for small sizes, and FreeType then uses them instead of the outline: no bold, no
// border, the wrong width. Small text is therefore laid out and rasterised at MIN_OUTLINE_SIZE and drawn scaled down.
namespace {
constexpr float MIN_OUTLINE_SIZE = 24.f;
constexpr float BORDER_FEEL = 0.75f;
}

void TextObject::_BuildInfo(const bool buildRenderer) {
  const float size = static_cast<float>(text_.fontSize());
  // (a whole factor: scaling down by exactly 1/2 averages whole pixels, any other ratio blurs the outline thicker)
  supersample_ = size > 0.f && size < MIN_OUTLINE_SIZE ? std::ceil(MIN_OUTLINE_SIZE / size) : 1.f;
  const float f = supersample_;

  if (f == 1.f) {
    textInfo_ = text_.createTextInfo();
    return;
  }

  // Everything measured in pixels is scaled by f while the info is built, then put back
  const auto borderWidth = text_.font().borderWidth;
  const auto maxWidth = text_.maxWidth();
  const auto maxHeight = text_.maxHeight();
  const auto linePitch = text_.linePitch();
  const auto sidePitch = text_.sidePitch();
  const auto margin = text_.margin();

  text_.fontSize(size * f);
  // (the original's border fades out over its width, so it reads thinner than SDL_ttf's solid stroke of the same width)
  text_.fontBorderWidth(static_cast<int>(std::round(static_cast<float>(borderWidth) * f * BORDER_FEEL)));
  text_.maxWidth(static_cast<int>(static_cast<float>(maxWidth) * f));
  text_.maxHeight(static_cast<int>(static_cast<float>(maxHeight) * f));
  text_.linePitch(linePitch * f);
  text_.sidePitch(sidePitch * f);
  text_.margin(irect{margin.position * static_cast<int>(f), margin.size * static_cast<int>(f)});
  text_.markupScale(f); // (markup sizes and offsets too)

  textInfo_ = text_.createTextInfo();
  if (buildRenderer) scaledRenderer_ = text_.createRenderObject(textInfo_);

  text_.markupScale(1.f);
  text_.fontSize(size);
  text_.fontBorderWidth(borderWidth);
  text_.maxWidth(maxWidth);
  text_.maxHeight(maxHeight);
  text_.linePitch(linePitch);
  text_.sidePitch(sidePitch);
  text_.margin(margin);
}

void TextObject::_UpdateRenderer() {
  if (change_ == 0) return;

  scaledRenderer_.reset();
  _BuildInfo(true); // (a renderer built from stale-scale info would be the wrong size, so both are always rebuilt)
  objRender_ = scaledRenderer_ ? MOVE(scaledRenderer_) : text_.createRenderObject(textInfo_);
  change_ = 0;
}

void TextObject::SetText(const String &text) {
  size_t newHash = std::hash<String>{}(text);
  if (newHash == text_.textHash()) return;

  text_.textHash(newHash);
  text_.text(text);

  change_ = CHANGE_ALL;
}

Vec<size_t> TextObject::GetTextCountCU() {
  _UpdateRenderer();

  size_t lineCount = textInfo_.GetLineCount();
  Vec<size_t> listCount;

  for (size_t iLine = 0; iLine < lineCount; ++iLine) {
    const TextLine &textLine = textInfo_.GetTextLine(iLine);
    listCount.push_back(textLine.glyphs.size());
  }

  return listCount;
}

void TextObject::SetAlpha(int alpha) {
  color_ = (color_ & 0x00ffffff) | (static_cast<ArgbColor>(ColorMath::ClampColorByte(static_cast<float>(alpha))) << 24);
  SetVertexColor(color_);
}

void TextObject::SetColor(int r, int g, int b) {
  color_ = (color_ & 0xff000000) | (static_cast<ArgbColor>(ColorMath::ClampColorByte(static_cast<float>(r))) << 16) |
           (static_cast<ArgbColor>(ColorMath::ClampColorByte(static_cast<float>(g))) << 8) | static_cast<ArgbColor>(ColorMath::ClampColorByte(static_cast<float>(b)));
  SetVertexColor(color_);
}

int32_t TextObject::GetTotalWidth() {
  if (change_ & CHANGE_INFO) {
    _BuildInfo(false);
    change_ &= (~CHANGE_INFO);
  }
  return static_cast<int32_t>(textInfo_.GetTotalWidth() / supersample_);
}

int32_t TextObject::GetTotalHeight() {
  if (change_ & CHANGE_INFO) {
    _BuildInfo(false);
    change_ &= (~CHANGE_INFO);
  }
  return static_cast<int32_t>(textInfo_.GetTotalHeight() / supersample_);
}

void TextObject::SetShader(Rc<Program> shader) {
  text_.shader(shader);
  change_ = CHANGE_ALL;
}
