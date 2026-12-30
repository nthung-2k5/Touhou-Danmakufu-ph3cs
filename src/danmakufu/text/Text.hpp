#pragma once

#include "danmakufu/core/Macros.hpp"
#include "danmakufu/core/Math.hpp"
#include "danmakufu/graphics/Shader.hpp"
#include "danmakufu/text/TextRenderer.hpp"

namespace danmakufu {
class Text;

//*******************************************************************
// Text
// テキスト描画
//*******************************************************************
class Text {
  friend TextRenderer;

protected:
  TextFont mFont;
  String mFontPath;   // resolved font source (filesystem path or custom font key)
  String mFontFamily; // requested family/alias (used to resolve real bold/italic OS faces)
  float mFontSize{20.0f};
  float mMarkupScale{1.0f};
  SDL::FontStyleFlags mBaseStyle{SDL::STYLE_NORMAL};

  void setStyleFlag(const SDL::FontStyleFlags flag, const bool on) {
    if (on) {
      mBaseStyle |= flag;
    } else {
      mBaseStyle &= ~flag;
    }
  }

  ivec2 mPosition{};
  ivec2 mMaxSize{};
  float mSidePitch{};
  float mLinePitch{4};
  float mFixedWidth{0};
  irect mMargin;
  TextAlignment mHorizontalAlignment{TextAlignment::Left};
  TextAlignment mVerticalAlignment{TextAlignment::Top};
  u8color4 mVertexColor{255, 255, 255, 255};
  bool mPermitCamera{true};
  bool mSyntacticAnalysis{true};

  Rc<Program> mShader;
  String mText;
  size_t mTextHash{};

public:
  Text();
  virtual ~Text();

  void Copy(const Text &src);

  TextInfo createTextInfo();
  Rc<TextRenderObject> createRenderObject();
  Rc<TextRenderObject> createRenderObject(const TextInfo &textInfo);

  TextFont &font() { return mFont; }
  void font(const TextFont &font) { mFont = font; }

  GETTER(fontSize, mFontSize)
  void fontSize(const auto value) { fontSize(static_cast<float>(value)); }
  void fontSize(float size);

  [[nodiscard]] const String &fontPath() const { return mFontPath; }
  [[nodiscard]] const String &fontFamily() const { return mFontFamily; }

  GETTER(fontWeight, (mBaseStyle & SDL::STYLE_BOLD) != 0 ? 700 : (mFont.mSDLFont ? mFont.mSDLFont->GetWeight() : 400))
  GETTER(baseFontStyle, mBaseStyle)

  GETTER(isFontBold, (mBaseStyle & SDL::STYLE_BOLD) != 0)
  void isFontBold(const bool bold) { setStyleFlag(SDL::STYLE_BOLD, bold); }

  GETTER(isFontItalic, (mBaseStyle & SDL::STYLE_ITALIC) != 0)
  void isFontItalic(const bool italic) { setStyleFlag(SDL::STYLE_ITALIC, italic); }

  GETTER(isFontUnderline, (mBaseStyle & SDL::STYLE_UNDERLINE) != 0)
  void isFontUnderLine(const bool underline) { setStyleFlag(SDL::STYLE_UNDERLINE, underline); }

  // Switches to a loaded custom font (by alias, path, or family name) or system-installed font.
  // Returns false (keeping the current font) if not found/openable.
  bool fontFace(const String &faceName);

  SETTER(fontTopColor, mFont.color.first)
  SETTER(fontBottomColor, mFont.color.second)
  SETTER(fontBorderWidth, mFont.borderWidth)
  SETTER(fontBorderType, mFont.borderType)
  SETTER(fontBorderColor, mFont.borderColor)

  PROPERTY(position, mPosition)
  PROPERTY(maxWidth, mMaxSize.x)
  PROPERTY(maxHeight, mMaxSize.y)
  PROPERTY(sidePitch, mSidePitch)
  PROPERTY(linePitch, mLinePitch)
  PROPERTY(fixedWidth, mFixedWidth)
  PROPERTY(margin, mMargin)
  PROPERTY(horizontalAlignment, mHorizontalAlignment)
  PROPERTY(verticalAlignment, mVerticalAlignment)
  PROPERTY(vertexColor, mVertexColor)
  PROPERTY(isPermitCamera, mPermitCamera)
  PROPERTY(isSyntacticAnalysis, mSyntacticAnalysis)
  PROPERTY(markupScale, mMarkupScale)

  Str text() const { return mText; }
  void text(const Str text) { mText = text; }

  PROPERTY(textHash, mTextHash)
  PROPERTY(shader, mShader)
};
} // namespace danmakufu
