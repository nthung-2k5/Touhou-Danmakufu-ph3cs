#pragma once

#include "Core/Macros.hpp"
#include "Core/Sync.hpp"

#include "Graphics/RenderObject.hpp"
#include "Graphics/Texture.hpp"
#include "Utility/System.hpp"
#include "Utility/Encoding.hpp"

namespace danmakufu {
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
// AtlasGlyph & GlyphAtlas
//	Dynamic shelf-packed glyph texture atlas. Stores monochrome white+alpha
//	glyph masks (fill and outline separately) so vertex colors can apply
//	gradients, border colors, and shadows without duplicating atlas entries.
//*******************************************************************
struct GlyphKey {
  const SDL::Font *font{nullptr};
  u32 code{0};
  // Only for a glyph combined with its border (GlyphAtlas::getOrCreateBordered): what the border is drawn with, and the colours
  const SDL::Font *borderFont{nullptr};
  int borderOffset{0};
  u32 topColor{0};
  u32 bottomColor{0};
  u32 borderColor{0};

  bool operator==(const GlyphKey &) const = default;
};

struct GlyphKeyHash {
  size_t operator()(const GlyphKey &k) const noexcept {
    const size_t h1 = std::hash<const void *>{}(k.font);
    size_t h = h1;
    const auto mix = [&](const size_t v) { h ^= v + 0x9e3779b97f4a7c15ULL + (h << 6) + (h >> 2); };
    mix(k.code);
    if (k.borderFont) {
      mix(std::hash<const void *>{}(k.borderFont));
      mix(static_cast<size_t>(k.borderOffset));
      mix(k.topColor);
      mix(k.bottomColor);
      mix(k.borderColor);
    }
    return h;
  }
};

struct AtlasGlyph {
  Rc<Texture> texture;
  rect uv{};       // normalized [0, 1] UVs within texture
  uvec2 size{};    // rasterized bitmap size in pixels
  ivec2 bearing{}; // offset from pen top-left (e.g. {-outline, -outline} for outline glyphs)
  // The fonts of its key, kept open so that no other font can come to have the same address
  Rc<SDL::Font> font;
  Rc<SDL::Font> borderFont;
};

// A glyph with a border as a text shows it: enough to draw both in one picture later.
struct BorderedGlyph {
  Rc<SDL::Font> font;
  Rc<SDL::Font> borderFont; // the outline font, or `font` itself for a shadow
  int borderOffset{0};      // of the border's picture from the glyph's, in both directions
  u32 code{0};
  vec2 position{0.f};
  u8color4 topColor;
  u8color4 bottomColor;
  u8color4 borderColor;
};

class GlyphAtlas {
public:
  static constexpr u32 PAGE_SIZE = 1024;
  static constexpr u32 PADDING = 1;
  static constexpr size_t MAX_PAGES = 8;

  void clear();
  [[nodiscard]] size_t count() const { return mGlyphs.size(); }
  [[nodiscard]] size_t pageCount() const { return mPages.size(); }

  // By value: making one glyph can empty the atlas, and with it every glyph handed out before.
  Option<AtlasGlyph> getOrCreate(const Rc<SDL::Font> &font, u32 code, int outlineWidth);

  // The glyph drawn over its border, in their colours, as one picture: what a text needs that is see-through or blended.
  Option<AtlasGlyph> getOrCreateBordered(const BorderedGlyph &glyph);

private:
  struct Page {
    Rc<Texture> texture;
    u32 cursorX{PADDING};
    u32 cursorY{PADDING};
    u32 shelfHeight{0};
  };

  bool allocateInPage(Page &page, u32 w, u32 h, u32 &outX, u32 &outY);
  Page &addPage();

  // Puts the picture in a page (or a texture of its own if it is too big) and remembers it under `key`.
  Option<AtlasGlyph> store(const GlyphKey &key, AtlasGlyph glyph, Vec<u8> pixels);

  Vec<Page> mPages;
  std::unordered_map<GlyphKey, AtlasGlyph, GlyphKeyHash> mGlyphs;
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

  TextSpanBuilder &borderColor(const u8color3 color) {
    currentStyle.borderColor = color;
    return *this;
  }

  TextSpanBuilder &borderR(const uint8_t v) {
    ensureBorderColor().r() = v;
    return *this;
  }

  TextSpanBuilder &borderG(const uint8_t v) {
    ensureBorderColor().g() = v;
    return *this;
  }

  TextSpanBuilder &borderB(const uint8_t v) {
    ensureBorderColor().b() = v;
    return *this;
  }

  TextSpanBuilder &text(const Str t) {
    if (!t.empty()) {
      spans.push_back(TextSpan{.text = String(t), .style = currentStyle});
    }
    return *this;
  }

  TextSpanBuilder &newline() {
    spans.emplace_back(TextSpan{.style = currentStyle, .isNewline = true});
    clear(); // Vanilla behavior: [r] also resets formatting from other tags
    return *this;
  }

  TextSpanBuilder &ruby(const Str rb, RubyConfig config) {
    spans.emplace_back(
      TextSpan{
        .text = String(rb),
        .style = currentStyle,
        .ruby = MOVE(config),
      }
    );
    return *this;
  }

  [[nodiscard]] const Vec<TextSpan> &build() const { return spans; }
  [[nodiscard]] Vec<TextSpan> extract() { return std::move(spans); }
};

//*******************************************************************
// TextRenderer
// テキスト描画エンジン
//*******************************************************************
struct TextTag {
  String text;
};

struct NewlineTag {};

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

struct RubyTag {
  String rubyBase;
  String rubyText;
  Option<float> size;
  Option<float> weight;
  Option<float> leftMargin;
  Option<float> topMargin;
};

struct UnknownTag {
  String name;
};

using NodeTag = std::variant<TextTag, NewlineTag, FontTag, RubyTag, UnknownTag>;

struct PlacedGlyph {
  u32 code;
  vec2 offset;
  TextStyle style;
};

struct RubyPlacement {
  vec2 offset;
  String text;
  TextStyle style;
  float basePitch;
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

// Owns one QuadBatch2D per atlas page used by the text (typically a single draw call for the
// entire text block). All batches share one group transform (position/scale/angle/pivot) via
// Transform::relativeMatrix.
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

  Vec<Rc<QuadBatch2D>> mBatches;
  // A text with borders draws all of them behind all glyphs. That only looks right while it is opaque: faded or blended, the border
  // would show through the glyph on top of it. Such a text is drawn with mCombined, made when first needed: one picture per glyph.
  Vec<BorderedGlyph> mBordered;
  Vec<Rc<QuadBatch2D>> mCombined;
  Rc<mat4> mGroupMatrix;

  static void addQuad(Vec<Rc<QuadBatch2D>> &batches, const Rc<Texture> &texture, const Array<Vertex2D, 4> &corners);

public:
  TextRenderObject() = default;
  virtual ~TextRenderObject() = default;

  void addQuad(const Rc<Texture> &texture, const Array<Vertex2D, 4> &corners) { addQuad(mBatches, texture, corners); }
  void addBorderedGlyph(BorderedGlyph glyph) { mBordered.push_back(MOVE(glyph)); }

  void addRenderObject(const Rc<TextRenderObject> &obj) {
    mBatches.insert(mBatches.end(), obj->mBatches.begin(), obj->mBatches.end());
    mBordered.insert(mBordered.end(), obj->mBordered.begin(), obj->mBordered.end());
    mCombined.clear();
  }

  void enqueue(RenderLayer layer, u16 subLayer, const DrawKey &drawKey = {});

  [[nodiscard]] size_t batchCount() const { return mBatches.size(); }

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

  TextRenderer();

protected:
  struct FontInstanceKey {
    String source;
    int sizeQuarterPx{0};
    SDL::FontStyleFlags style{SDL::STYLE_NORMAL};
    int outline{0};

    bool operator==(const FontInstanceKey &) const = default;
  };

  struct FontInstanceKeyHash {
    size_t operator()(const FontInstanceKey &k) const noexcept {
      size_t h = std::hash<String>{}(k.source);
      auto mix = [&](const size_t v) { h ^= v + 0x9e3779b97f4a7c15ULL + (h << 6) + (h >> 2); };
      mix(std::hash<int>{}(k.sizeQuarterPx));
      mix(std::hash<u32>{}(static_cast<u32>(k.style)));
      mix(std::hash<int>{}(k.outline));
      return h;
    }
  };

  // An open font with what it reads from, for as long as anything uses the font (members go in reverse order: the font first)
  struct FontHolder {
    Rc<Vec<u8>> memoryBacking; // the SDL_IOFromConstMem buffer of bundled/archived fonts
    Rc<SDL::Font> fallback;
    SDL::Font font{nullptr};
  };

  // One font of a loaded font file. `source` is its own for every file loaded, so a name given to another file later never finds
  // the fonts opened from the one before.
  struct CustomFace : System::FontStyle {
    String source;
    Rc<Vec<u8>> bytes;
    int index{0};  // in the file (a .ttc holds several)
    String family; // the first family name, lowercase
  };

  GlyphAtlas mAtlas;
  Mutex mLock;

  // Immutable open fonts keyed by (source, size, style, outline) so SDL_ttf's internal glyph
  // cache is never flushed by mutating size/style/outline on a shared handle.
  Mutex mFontsLock;
  std::unordered_map<FontInstanceKey, Rc<SDL::Font>, FontInstanceKeyHash> mFonts;
  HashMap<String, CustomFace> mCustomSources;    // by source
  HashMap<String, Vec<CustomFace>> mCustomNames; // lowercase path / alias / family -> its faces, by style
  u64 mNextCustomFont{0};
  Option<String> mDefaultFontPath;
  bool mDefaultFontResolved{false};

  Rc<SDL::Font> _OpenFont(const String &source, float size, SDL::FontStyleFlags style, int outline);
  Rc<SDL::Font> _ResolveSpanFont(const Text *dxText, const TextStyle &style, int outline);

  bool _LayoutSpanText(
    TextLine &destLine, TextInfo &textInfo, Str text, const TextStyle &style, const SDL::Font *font, Text *dxText,
    float &totalWidth, float &totalHeight
  );

  static String _ReplaceRenderText(String text);

public:
  ~TextRenderer();

  Mutex &lock() { return mLock; }

  void clearCache();

  // Forgets the fonts loaded with addFontFromFile: they belong to the game that loaded them.
  void forgetCustomFonts();

  // The batches of a faded or blended text with borders (TextRenderObject::enqueue).
  Option<AtlasGlyph> borderedGlyph(const BorderedGlyph &glyph);

  TextInfo createTextInfo(Text *text);
  Rc<TextRenderObject> createRenderObject(Text *text, const TextInfo &textInfo);

  [[nodiscard]] size_t cacheCount() const { return mAtlas.count(); }
  [[nodiscard]] size_t atlasPageCount() const { return mAtlas.pageCount(); }
  [[nodiscard]] size_t openFontCount();

  // Returns an immutable shared SDL::Font for `source` (filesystem path or registered memory key)
  // at the given size, style flags, and outline width.
  Rc<SDL::Font> font(
    const String &source, float size, SDL::FontStyleFlags style = SDL::STYLE_NORMAL, int outline = 0
  );

  // Resolves a font family name or alias against loaded custom fonts first, then OS fonts.
  // Returns the font source key (path or memory key) and whether the returned file already
  // embodies bold/italic so callers avoid double-applying synthetic styles.
  struct ResolvedFace {
    String source;
    bool hasRealBold{false};
    bool hasRealItalic{false};
  };
  Option<ResolvedFace> resolveFace(const String &faceName, bool bold = false, bool italic = false);

  String defaultFontPath();

  // Loads a .ttf/.otf/.ttc font through FileManager (supports archives) and registers it under
  // its sanitized path, all OpenType family names inside the file, and optional `alias`. The regular, bold and italic files of
  // one family add up, under an alias too; an alias given to a font of another family means only that one from then on.
  bool addFontFromFile(Str path, Str alias = {});
};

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
