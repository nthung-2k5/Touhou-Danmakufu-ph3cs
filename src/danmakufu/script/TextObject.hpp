#pragma once

#include "danmakufu/core/Math.hpp"
#include "danmakufu/graphics/ArgbColor.hpp"
#include "danmakufu/graphics/Shader.hpp"
#include "danmakufu/graphics/Texture.hpp"
#include "danmakufu/script/ColorMath.hpp"
#include "danmakufu/script/ScriptObject.hpp"
#include "danmakufu/text/TextRenderer.hpp"
#include "danmakufu/text/Text.hpp"
#include "danmakufu/utility/Encoding.hpp"

namespace danmakufu::script {
//****************************************************************************
// TextObject
//****************************************************************************
// Owns a danmakufu::Text (the layout+glyph engine, text/Text.hpp) rather than a
// mRenderObject (DrawableObject's base-class field stays null here) - Text's own
// TextRenderObject holds one Sprite2D per glyph, so Render() enqueues those directly instead of
// going through the base class's generic single-mRenderObject enqueue path.
class TextObject : public DrawableObject {

private:
  enum : byte {
    CHANGE_INFO = 0x01,
    CHANGE_RENDERER = 0x02,
    CHANGE_ALL = CHANGE_INFO | CHANGE_RENDERER,
  };

protected:
  byte change_;

  Text text_;
  TextInfo textInfo_;
  Rc<TextRenderObject> objRender_;

  vec2 center_{}; // Transformation center
  bool bAutoCenter_;

  float supersample_{1.f}; // small text is built this many times larger and drawn scaled down
  Rc<TextRenderObject> scaledRenderer_; // built together with the info while the settings are scaled

  void _BuildInfo(bool buildRenderer);
  void _UpdateRenderer();

public:
  TextObject();

  virtual void Clone(ObjectBase *src);

  virtual void Render();

  virtual void SetRenderState() {}

  void SetText(const String &text);

  String GetText() { return String(text_.text()); }

  Vec<size_t> GetTextCountCU();

  // ObjText_SetTransCenter / SetAutoTransCenter: the point the text turns and scales about (a fixed one, or the middle of the text).
  void SetTransCenter(const vec2 &center) { center_ = center; }
  void SetAutoTransCenter(const bool enable) { bAutoCenter_ = enable; }
  int32_t GetTotalWidth();
  int32_t GetTotalHeight();

  // ObjText_SetFontType: the font family by name ("Arial", "MS Gothic", "Yu Mincho"...), looked up among the installed fonts (the regular
  // face of the family; bold and italic are the style flags). False, with the font left as it was, if no installed font has that name.
  bool SetFontType(const String &type) {
    if (!text_.fontFace(type)) return false;
    change_ = CHANGE_ALL;
    return true;
  }

  void SetFontSize(int32_t size) {
    if (size == text_.fontSize()) return;
    text_.fontSize(size);
    change_ = CHANGE_ALL;
  }

  void SetFontWeight(int32_t weight) {
    // SDL_ttf fonts don't expose a settable numeric weight (GetWeight() only reflects the
    // loaded font file) - approximate the old "heavier = bold" behavior via the style flag.
    text_.isFontBold(weight >= 700);
    change_ = CHANGE_ALL;
  }

  void SetFontItalic(bool bItalic) {
    if (bItalic == text_.isFontItalic()) return;
    text_.isFontItalic(bItalic);
    change_ = CHANGE_ALL;
  }

  void SetFontUnderLine(bool bLine) {
    if (bLine == text_.isFontUnderline()) return;
    text_.isFontUnderLine(bLine);
    change_ = CHANGE_ALL;
  }

  void SetFontColorTop(byte r, byte g, byte b) {
    text_.fontTopColor(u8color4(r, g, b, text_.font().color.first.a()));
    change_ = CHANGE_ALL;
  }

  void SetFontColorBottom(byte r, byte g, byte b) {
    text_.fontBottomColor(u8color4(r, g, b, text_.font().color.second.a()));
    change_ = CHANGE_ALL;
  }

  void SetFontBorderWidth(int32_t width) {
    text_.fontBorderWidth(width);
    change_ = CHANGE_ALL;
  }

  void SetFontBorderType(TextBorderType type) {
    text_.fontBorderType(type);
    change_ = CHANGE_ALL;
  }

  void SetFontBorderColor(byte r, byte g, byte b) {
    text_.fontBorderColor(u8color4(r, g, b, text_.font().borderColor.a()));
    change_ = CHANGE_ALL;
  }

  // No GDI charset selector in the new UTF-8/SDL_ttf pipeline. Documented no-op, kept for
  // API compatibility.
  void SetCharset(u8 set) {}

  void SetMaxWidth(int32_t width) {
    text_.maxWidth(width);
    change_ = CHANGE_ALL;
  }

  void SetMaxHeight(int32_t height) {
    text_.maxHeight(height);
    change_ = CHANGE_ALL;
  }

  void SetLinePitch(float pitch) {
    text_.linePitch(pitch);
    change_ = CHANGE_ALL;
  }

  void SetSidePitch(float pitch) {
    text_.sidePitch(pitch);
    change_ = CHANGE_ALL;
  }

  void SetFixedWidth(float width) {
    text_.fixedWidth(width);
    change_ = CHANGE_ALL;
  }

  void SetHorizontalAlignment(TextAlignment value) {
    text_.horizontalAlignment(value);
    change_ = CHANGE_ALL;
  }

  void SetVerticalAlignment(TextAlignment value) {
    text_.verticalAlignment(value);
    change_ = CHANGE_ALL;
  }

  void SetPermitCamera(bool bPermit) { text_.isPermitCamera(bPermit); }

  void SetSyntacticAnalysis(bool bEnable) { text_.isSyntacticAnalysis(bEnable); }

  virtual void SetAlpha(int alpha);
  virtual void SetColor(int r, int g, int b);

  void SetVertexColor(ArgbColor color) { text_.vertexColor(ColorMath::ARGBToColor(color)); }

  virtual void SetShader(Rc<Program> shader);
};
} // namespace danmakufu::script
