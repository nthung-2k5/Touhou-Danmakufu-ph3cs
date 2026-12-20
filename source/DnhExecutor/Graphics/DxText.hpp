#pragma once

#include "Core/Sync.hpp"
#include "Core/Macros.hpp"

#include <tuple>

#include "RenderObject.hpp"
#include "Texture.hpp"
#include "Utility/Utility.hpp"

namespace danmakufu {
class CharGlyph;
class CharCache;
class CharCacheKey;
class TextRenderer;
class Text;

enum class TextBorderType : uint8_t {
  None,
  Full,
  Shadow,
};

enum class TextTagType : uint8_t { Unknown, Ruby, Font };

enum class TextAlignment : uint8_t {
  Left,
  Right,
  Center,
  Top,
  Bottom,
};

//*******************************************************************
// TextFont
//*******************************************************************
struct TextFont {
  friend CharCache;
  friend CharCacheKey;
  friend Text;
  friend TextRenderer;

  Pair<u8color4> color{{255, 128, 128, 255}, {255, 32, 32, 255}};

  TextBorderType borderType{TextBorderType::None};
  int borderWidth{2};
  u8color4 borderColor{128, 255, 255, 255};

protected:
  Rc<SDL::Font> mSDLFont;
};

//*******************************************************************
// CharGlyph
// 文字1文字のテクスチャ
//*******************************************************************
class CharGlyph {
  Rc<Texture> mTexture;
  u32 mGlyphCode;

  uvec2 mSize;    // advance box used to lay out the next glyph (advance + 2*border, lineHeight + 2*border)
  uvec2 mMaxSize; // actual composited bitmap/texture size (border-inclusive)
  ivec2 mBearing; // offset from the pen position to the bitmap's top-left corner

public:
  explicit CharGlyph(u32 code);

  bool create(Mutex &mutex, SDL::FontRef font, const TextFont *textFont);

  GETTER(texture, mTexture)
  GETTER(glyphCode, mGlyphCode)
  GETTER(size, mSize)
  GETTER(maxSize, mMaxSize)
  GETTER(bearing, mBearing)
};

//*******************************************************************
// CharCache
// 文字キャッシュ
//*******************************************************************
class CharCacheKey {
  friend CharCache;
  friend TextRenderer;

  u32 mGlyphCode;
  TextFont font_;

  // Size/weight/italic aren't part of TextFont (they live on the mutable shared SDL::Font
  // instead, applied via TextRenderer's applyStyle() before each glyph is created) - captured
  // here explicitly from the resolved TextStyle so glyphs at different sizes sharing the same
  // underlying SDL::Font don't collide in the cache.
  int size_{0};
  int weight_{0};
  bool italic_{false};
  // (the font is shared by every Text of its face and size, so its underline style is not the text's own either)
  bool underline_{false};

  // Identity for cache lookup/ordering - every field that actually affects the rendered glyph
  // bitmap (glyph code, gradient colors, border style/width/color, size/weight/italic, and which
  // SDL::Font is in use). u8color4 has no ordering operator of its own, so this decomposes into
  // scalar channels.
  auto tie() const {
    return std::make_tuple(
      mGlyphCode,
      font_.color.first.r(),
      font_.color.first.g(),
      font_.color.first.b(),
      font_.color.first.a(),
      font_.color.second.r(),
      font_.color.second.g(),
      font_.color.second.b(),
      font_.color.second.a(),
      font_.borderType,
      font_.borderWidth,
      font_.borderColor.r(),
      font_.borderColor.g(),
      font_.borderColor.b(),
      font_.borderColor.a(),
      size_,
      weight_,
      italic_,
      underline_,
      font_.mSDLFont.get()
    );
  }

public:
  bool operator==(const CharCacheKey &key) const { return tie() == key.tie(); }

  bool operator<(const CharCacheKey &key) const { return tie() < key.tie(); }
};

class CharCache {
  friend TextRenderer;

public:
  enum : size_t {
    MAX = 1U << 14,
  };

private:
  int countPri_;
  BTreeMap<CharCacheKey, CharGlyph> mCache;
  BTreeMap<int, CharCacheKey> mPriorityKeyMap;
  BTreeMap<CharCacheKey, int> mKeyPriorityMap;

  void arrange();

public:
  CharCache();
  ~CharCache();

  void clear();

  size_t count() const { return mCache.size(); }

  CharGlyph *glyph(const CharCacheKey &key);
  CharGlyph *addGlyph(const CharCacheKey &key, CharGlyph &&value);
};

// Holds the formatting properties for a standard text span
struct TextStyle {
  Option<int> size;
  Option<int> weight;
  Option<bool> italic;
  vec2 offset;

  Option<u8color3> topColor;
  Option<u8color3> bottomColor;
  Option<u8color3> borderColor;

  bool operator==(const TextStyle &) const = default;
};

// Holds specific configuration for furigana (ruby) text
struct RubyConfig {
  String text; // Furigana (top) text
  Option<int> size;
  Option<int> weight;
  vec2 margin;
  Option<float> sidePitch;

  bool operator==(const RubyConfig &) const = default;
};

// The core object that your rendering engine will loop through and draw
struct TextSpan {
  String text;             // The actual text (or the 'rb' base text if ruby)
  TextStyle style;         // The formatting applied to this specific span
  Option<RubyConfig> ruby; // If present, this span is a ruby block
  bool isNewline = false;  // If true, the renderer should drop to the next line
};

// The Builder/State Machine
class TextSpanBuilder {
  Vec<TextSpan> spans;
  TextStyle currentStyle;
  TextStyle defaultStyle; // Used to reset the style

  // Helper to ensure a color exists before modifying a single channel
  u8color3 &ensureBottomColor() {
    if (!currentStyle.bottomColor) currentStyle.bottomColor = u8color3{};
    return *currentStyle.bottomColor;
  }

  u8color3 &ensureTopColor() {
    if (!currentStyle.topColor) currentStyle.topColor = u8color3{};
    return *currentStyle.topColor;
  }

  u8color3 &ensureBorderColor() {
    if (!currentStyle.borderColor) currentStyle.borderColor = u8color3{};
    return *currentStyle.borderColor;
  }

public:
  TextSpanBuilder() = default;

  explicit TextSpanBuilder(const TextStyle &baseStyle) : currentStyle(baseStyle), defaultStyle(baseStyle) {}

  // --- Font Property Mutators (State Modifiers) ---

  TextSpanBuilder &clear() {
    currentStyle = defaultStyle;
    return *this;
  }

  TextSpanBuilder &size(int sz) {
    currentStyle.size = sz;
    return *this;
  }

  TextSpanBuilder &offset(const vec2 val) {
    currentStyle.offset = val;
    return *this;
  }

  TextSpanBuilder &offsetX(const float val) {
    currentStyle.offset.x = val;
    return *this;
  }

  TextSpanBuilder &offsetY(const float val) {
    currentStyle.offset.y = val;
    return *this;
  }

  TextSpanBuilder &italic(bool val) {
    currentStyle.italic = val;
    return *this;
  }

  TextSpanBuilder &weight(int val) {
    currentStyle.weight = val;
    return *this;
  }

  // Bottom Color
  TextSpanBuilder &bottomColor(const u8color3 color) {
    currentStyle.bottomColor = color;
    return *this;
  }

  TextSpanBuilder &bottomR(const uint8_t v) {
    ensureBottomColor().r() = v;
    return *this;
  }

  TextSpanBuilder &bottomG(const uint8_t v) {
    ensureBottomColor().g() = v;
    return *this;
  }

  TextSpanBuilder &bottomB(const uint8_t v) {
    ensureBottomColor().b() = v;
    return *this;
  }

  // Top Color
  TextSpanBuilder &topColor(const u8color3 color) {
    currentStyle.topColor = color;
    return *this;
  }

  TextSpanBuilder &topR(const uint8_t v) {
    ensureTopColor().r() = v;
    return *this;
  }

  TextSpanBuilder &topG(const uint8_t v) {
    ensureTopColor().g() = v;
    return *this;
  }

  TextSpanBuilder &topB(const uint8_t v) {
    ensureTopColor().b() = v;
    return *this;
  }

  // Border Color
  TextSpanBuilder &borderColor(const u8color3 color) {
    currentStyle.borderColor = color;
    return *this;
  }

  TextSpanBuilder &borderR(const uint8_t v) {
    ensureBorderColor().r() = v;
    return *this;
  } // 'or' is a C++ keyword

  TextSpanBuilder &borderG(const uint8_t v) {
    ensureBorderColor().g() = v;
    return *this;
  }

  TextSpanBuilder &borderB(const uint8_t v) {
    ensureBorderColor().b() = v;
    return *this;
  }

  // Appends a standard text span
  TextSpanBuilder &text(const Str t) {
    if (!t.empty()) {
      spans.push_back(TextSpan{.text = String(t), .style = currentStyle});
    }
    return *this;
  }

  // Tag: [r] - Appends a newline and resets formatting
  TextSpanBuilder &newline() {
    spans.emplace_back(TextSpan{.style = currentStyle, .isNewline = true});
    clear(); // Vanilla behavior: [r] also resets formatting from other tags
    return *this;
  }

  // Tag: [ruby] - Appends a furigana span
  TextSpanBuilder &ruby(const Str rb, RubyConfig config) {
    spans.emplace_back(
      TextSpan{
        .text = String(rb),    // rb is the main text at the bottom
        .style = currentStyle, // Base text still respects current font style
        .ruby = MOVE(config),
      }
    );
    return *this;
  }

  // Retrieve the generated spans
  [[nodiscard]] const Vec<TextSpan> &build() const { return spans; }

  // Take ownership of the spans (useful to avoid copying)
  [[nodiscard]] Vec<TextSpan> extract() { return std::move(spans); }
};

//*******************************************************************
// TextRenderer
// テキスト描画エンジン
//*******************************************************************
// Text Node
struct TextTag {
  String text;
};

// [r] Tag
struct NewlineTag {};

// [font] Tag
struct FontTag {
  bool reset{false};
  Option<float> size;
  Option<float> ox;
  Option<float> oy;
  Option<bool> italic;
  Option<float> weight;

  Option<u8color3> backgroundColor;
  Option<u8color3> textColor;
  Option<u8color3> outlineColor;
};

// [ruby] Tag
struct RubyTag {
  String rubyBase;          // rb
  String rubyText;          // rt
  Option<float> size;       // sz
  Option<float> weight;     // wg
  Option<float> leftMargin; // ox
  Option<float> topMargin;  // op
};

struct UnknownTag {
  String name;
};

using NodeTag = std::variant<TextTag, NewlineTag, FontTag, RubyTag, UnknownTag>;

// One laid-out glyph within a TextLine - position is relative to the line's top-left, in the
// text block's own local space (before Text::position()/scale()/angle() are applied).
struct PlacedGlyph {
  u32 code;
  vec2 offset;
  TextStyle style;
};

// A [ruby] annotation sitting above a run of base-text glyphs.
struct RubyPlacement {
  vec2 offset; // top-left of the ruby text, in the line's local space
  String text;
  TextStyle style; // already has .size overridden to the ruby's (smaller) size
  float basePitch; // side pitch to use between ruby glyphs, pre-computed to spread across baseWidth
};

struct TextLine {
  friend TextRenderer;

  float width{0};
  float height{0};

  Vec<PlacedGlyph> glyphs;
  Vec<RubyPlacement> rubies;
};

class TextInfo {
  friend TextRenderer;

protected:
  float totalWidth{0};
  float totalHeight{0};

  int lineValidStart_{1};
  int lineValidEnd_{0};
  bool bAutoIndent_{false};

  Vec<TextLine> textLine_;

public:
  float GetTotalWidth() const { return totalWidth; }

  float GetTotalHeight() const { return totalHeight; }

  int GetValidStartLine() const { return lineValidStart_; }

  int GetValidEndLine() const { return lineValidEnd_; }

  void SetValidStartLine(const int line) { lineValidStart_ = line; }

  void SetValidEndLine(const int line) { lineValidEnd_ = line; }

  bool IsAutoIndent() const { return bAutoIndent_; }

  void SetAutoIndent(const bool bEnable) { bAutoIndent_ = bEnable; }

  size_t GetLineCount() const { return textLine_.size(); }

  void AddTextLine(TextLine &&line) {
    textLine_.push_back(MOVE(line));
    lineValidEnd_++;
  }

  const TextLine &GetTextLine(const size_t pos) const { return textLine_[pos]; }
};

// Owns one Sprite2D per placed glyph (base text + any ruby annotations). All sprites share a
// single group transform (position/scale/angle/pivot) via Transform::relativeMatrix - the same
// pattern DxScriptRenderObject uses for ObjRender_SetRelativeObject (Graphics/RenderObject.cpp).
// No per-object 2D-camera toggle exists in the new renderer (RenderContext::camera2D applies
// uniformly per layer, as for DxScriptPrimitiveObject2D::SetPermitCamera) -
// isPermitCamera is kept as a property for API compatibility but is otherwise a documented no-op;
// which layer a Text ends up enqueued into is what actually determines camera sensitivity now.
class TextRenderObject {
protected:
  vec2 mPosition{0.f};
  vec3 mScale{1.f, 1.f, 1.f};
  vec3 mAngle{0.f, 0.f, 0.f};
  u8color4 mColor{255, 255, 255, 255};
  vec2 mCenter{0.f};
  bool mAutoCenter{true};
  bool mPermitCamera{true};
  Rc<Program> mShader;
  BlendMode mBlendMode{BlendMode::ALPHA};

  Vec<Rc<Sprite2D>> mSprites;
  Rc<mat4> mGroupMatrix;

public:
  TextRenderObject() = default;
  virtual ~TextRenderObject() = default;

  void addGlyph(Rc<Sprite2D> sprite) { mSprites.push_back(MOVE(sprite)); }

  // (insert, not append_range: GCC 14's library, which the Linux build uses, does not have it yet)
  void addRenderObject(const Rc<TextRenderObject> &obj) {
    mSprites.insert(mSprites.end(), obj->mSprites.begin(), obj->mSprites.end());
  }

  // Refreshes the shared group transform from position/scale/angle/pivot, then enqueues every
  // glyph sprite into FrameRenderer's collect pass for the given layer.
  void enqueue(RenderLayer layer, u16 subLayer, const DrawKey &drawKey = {});

  PROPERTY(position, mPosition)
  PROPERTY(vertexColor, mColor)
  PROPERTY(angle, mAngle)
  PROPERTY(scale, mScale)
  PROPERTY(transCenter, mCenter)
  PROPERTY(autoCenter, mAutoCenter)
  PROPERTY(isPermitCamera, mPermitCamera)
  PROPERTY(shader, mShader)
  PROPERTY(blendMode, mBlendMode)
};

class TextRenderer final {
  friend class Graphics; // the one owner: Graphics::textRenderer()

  // Starts SDL_ttf, which must be up before any SDL::Font is opened.
  TextRenderer();

protected:
  CharCache cache_;
  u8color4 mVertexColor{255, 255, 255, 255};
  Mutex mLock;

  // The open fonts, shared by every Text: one SDL::Font per font file and size, opened the first time a text asks for it and kept
  // (a game uses a handful). A text never changes its font's state outside mLock: measuring and drawing apply the text's own
  // size and style first (applyStyle in DxText.cpp). Keyed by size too, because SDL_ttf drops its glyph cache whenever a font's
  // size changes. Lock order: mFontsLock, then imageLibraryMutex().
  Mutex mFontsLock;
  HashMap<String, Rc<SDL::Font>> mFonts;
  Option<String> mDefaultFontPath; // resolved once; empty when no usable font was found
  bool mDefaultFontResolved{false};

  // The font at `path` and `size`, opened once; null when it cannot be opened. mFontsLock must be held.
  Rc<SDL::Font> _OpenFont(const String &path, float size);

  // Measures one span's text against the given font (font size/style are the caller's
  // responsibility to have already applied via SDL::Font::SetSize/SetStyle) and appends glyphs
  // to destLine, wrapping into a new line (pushed onto textInfo) whenever maxWidth is exceeded.
  // Returns false if maxHeight was exceeded and layout should stop entirely.
  bool _LayoutSpanText(
    TextLine &destLine, TextInfo &textInfo, Str text, const TextStyle &style, SDL::FontRef font, Text *dxText,
    float &totalWidth, float &totalHeight
  );

  Rc<Sprite2D> _GetGlyphSprite(
    u32 code, const TextFont &dxFont, const TextStyle &style, SDL::FontRef font, Text *dxText, vec2 offset
  );

  // Strips characters createTextInfo doesn't want reaching the markup parser/layout (raw
  // newlines/tabs, which [r] and word-wrap already handle) and expands the handful of HTML-style
  // entities the script-facing text format supports.
  static String _ReplaceRenderText(String text);

public:
  Mutex &lock() { return mLock; }

  void clearCache() { cache_.clear(); }

  PROPERTY(vertexColor, mVertexColor)

  TextInfo createTextInfo(Text *text);

  Rc<TextRenderObject> createRenderObject(Text *text, const TextInfo &textInfo);

  size_t cacheCount() const { return cache_.count(); }

  // How many fonts are open (one per font file and size in use).
  size_t openFontCount();

  // The shared font of the file at `path` at `size`, opened the first time it is asked for; null when it cannot be opened.
  Rc<SDL::Font> font(const String &path, float size);

  // The file of the engine's default gothic face, or of the first usable fallback face, found once. Throws when there is none.
  String defaultFontPath();

  bool addFontFromFile(Str path);
};

//*******************************************************************
// Text
// テキスト描画
//*******************************************************************
class Text {
  friend TextRenderer;

protected:
  TextFont mFont; // its SDL::Font is shared with every Text of the same face and size (see TextRenderer::font)
  String mFontPath; // the file of the face
  float mFontSize{20.0f};
  // What the pixel values of markup (sizes, offsets, ruby margins) are multiplied by while the layout is built: a script text laid
  // out at a multiple of its size (DxScriptTextObject::_BuildInfo) scales them with it, so they come out as written.
  float mMarkupScale{1.0f};
  SDL::FontStyleFlags mBaseStyle{SDL::STYLE_NORMAL};

  // Style lives here, not on the shared font: layout applies it before each use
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

  // Takes the shared font of this face at that size (opened the first time any text uses it); keeps the current one if it cannot
  // be opened.
  void fontSize(const auto value) { fontSize(static_cast<float>(value)); }
  void fontSize(float size);

  // The file of the face in use.
  [[nodiscard]] const String &fontPath() const { return mFontPath; }

  // Size and bold/italic/underline are tracked here, NOT read back from the SDL font: it is shared by every
  // text of the face and size, and layout applies each span's resolved style onto it (see applyStyle in
  // DxText.cpp).
  GETTER(fontWeight, (mBaseStyle & SDL::STYLE_BOLD) != 0 ? 700 : mFont.mSDLFont->GetWeight())

  GETTER(baseFontStyle, mBaseStyle)

  GETTER(isFontBold, (mBaseStyle & SDL::STYLE_BOLD) != 0)

  void isFontBold(const bool bold) { setStyleFlag(SDL::STYLE_BOLD, bold); }

  GETTER(isFontItalic, (mBaseStyle & SDL::STYLE_ITALIC) != 0)

  void isFontItalic(const bool italic) { setStyleFlag(SDL::STYLE_ITALIC, italic); }

  GETTER(isFontUnderline, (mBaseStyle & SDL::STYLE_UNDERLINE) != 0)

  void isFontUnderLine(const bool underline) { setStyleFlag(SDL::STYLE_UNDERLINE, underline); }

  // Switches to a system-installed font by face name (e.g. "MS Gothic"), keeping size and style.
  // Returns false (and keeps the current font) if the face can't be found/opened.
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