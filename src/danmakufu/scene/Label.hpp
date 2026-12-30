#pragma once

#include "danmakufu/text/TextRenderer.hpp"
#include "danmakufu/text/Text.hpp"

namespace danmakufu {
// How the original executor styled its menu text: bold MS Gothic, vertical colour gradient, outline.
struct LabelStyle {
  float size{16.f};
  u8color4 top{255, 255, 255, 255};
  u8color4 bottom{255, 255, 255, 255};
  TextBorderType border{TextBorderType::Full};
  float borderWidth{2.f};
  u8color4 borderColor{255, 255, 255, 255};
  bool bold{true};
  bool markup{false}; // parse [r] / [font ..] / [ruby ..] tags (legacy "syntactic analysis")
  int maxWidth{0};    // 0 = no wrapping
  float linePitch{4.f};
  TextAlignment horizontalAlignment{TextAlignment::Left};
};

//****************************************************************************
// Label
//	A piece of static UI text. The glyph objects are built once (set text/style = rebuild), then every
//	frame enqueue() just re-submits them. enqueueGlow() draws the same text again with additive blending
//	for the pulsing selected-item effect - a second TextRenderObject, because a RenderObject is
//	enqueued by pointer and can't carry two different blend modes in one frame.
//****************************************************************************
class Label {
  Box<Text> mText;
  Rc<TextRenderObject> mBase;
  Rc<TextRenderObject> mGlow;
  vec2 mPosition{};
  u8color4 mVertexColor{255, 255, 255, 255};

  void rebuild(const LabelStyle &style, const String &text);

public:
  Label(const String &text, vec2 position, const LabelStyle &style);

  void position(const vec2 pos) { mPosition = pos; }

  [[nodiscard]] vec2 position() const { return mPosition; }

  // Multiplies the text colour (the original dimmed the whole list to 128 while an overlay was active).
  void vertexColor(const u8color4 color) { mVertexColor = color; }

  void enqueue(RenderLayer layer, u16 subLayer);

  // Additive pass: `level` 0..255 brightness, drawn on top of enqueue()'s output.
  void enqueueGlow(u8 level, RenderLayer layer, u16 subLayer);

  [[nodiscard]] float width() const { return mWidth; }

  [[nodiscard]] float height() const { return mHeight; }

private:
  LabelStyle mStyle;
  float mWidth{0.f};
  float mHeight{0.f};
  float mSupersample{1.f};
};
} // namespace danmakufu
