#include "danmakufu/text/Text.hpp"

#include "danmakufu/core/Exception.hpp"
#include "danmakufu/Engine.hpp"
#include "danmakufu/graphics/FrameRenderer.hpp"
#include "danmakufu/graphics/Graphics.hpp"
#include "danmakufu/text/TextRenderer.hpp"

using namespace danmakufu;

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
