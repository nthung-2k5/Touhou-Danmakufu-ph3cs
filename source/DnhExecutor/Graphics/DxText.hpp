#pragma once

#include "RenderObject.hpp"
#include "Texture.hpp"

namespace danmakufu {
class DxCharGlyph;
class DxCharCache;
class DxCharCacheKey;
class DxTextRenderer;
class DxText;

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
// DxFont
//*******************************************************************
struct DxFont {
  friend DxCharCache;
  friend DxCharCacheKey;

  Pair<u8color4> color{{255, 128, 128, 255}, {255, 32, 32, 255}};

  TextBorderType borderType{TextBorderType::None};
  int borderWidth{2};
  u8color4 borderColor{128, 255, 255, 255};

protected:
  LOGFONT info_;
};

//*******************************************************************
// DxCharGlyph
// 文字1文字のテクスチャ
//*******************************************************************
class DxCharGlyph {
  Rc<Texture> mTexture;
  u32 mGlyphCode;

  GLYPHMETRICS glpMet_;
  uvec2 mSize;
  uvec2 mMaxSize;

public:
  explicit DxCharGlyph(u32 code);

  bool Create(gstd::CriticalSection &cs, const gstd::Font &winFont, const DxFont *dxFont);

  Rc<Texture> GetTexture() { return mTexture; }

  GETTER(glyphCode, mGlyphCode)
  GETTER(size, mSize)
  GETTER(maxSize, mMaxSize)

  const GLYPHMETRICS *GetGM() const { return &glpMet_; }
};

//*******************************************************************
// DxCharCache
// 文字キャッシュ
//*******************************************************************
class DxCharCacheKey {
  friend DxCharCache;
  friend DxTextRenderer;

  u32 mGlyphCode;
  DxFont font_;

public:
  bool operator==(const DxCharCacheKey &key) const {
    bool res = true;
    res &= (code_ == key.code_);
    res &= (font_.colorTop_ == key.font_.colorTop_);
    res &= (font_.colorBottom_ == key.font_.colorBottom_);
    res &= (font_.typeBorder_ == key.font_.typeBorder_);
    res &= (font_.widthBorder_ == key.font_.widthBorder_);
    res &= (font_.colorBorder_ == key.font_.colorBorder_);
    if (!res) return res;
    res &= (memcmp(&key.font_.info_, &font_.info_, sizeof(LOGFONT)) == 0);
    return res;
  }

  bool operator<(const DxCharCacheKey &key) const {
    if (code_ != key.code_) return code_ < key.code_;
    if (font_.colorTop_ != key.font_.colorTop_) return font_.colorTop_ < key.font_.colorTop_;
    if (font_.colorBottom_ != key.font_.colorBottom_) return font_.colorBottom_ < key.font_.colorBottom_;
    if (font_.typeBorder_ != key.font_.typeBorder_) return (font_.typeBorder_ < key.font_.typeBorder_);
    if (font_.widthBorder_ != key.font_.widthBorder_) return font_.widthBorder_ < key.font_.widthBorder_;
    if (font_.colorBorder_ != key.font_.colorBorder_) return font_.colorBorder_ < key.font_.colorBorder_;
    return (memcmp(&key.font_.info_, &font_.info_, sizeof(LOGFONT)) < 0);
  }
};

class DxCharCache {
  friend DxTextRenderer;

public:
  enum : size_t {
    MAX = 1U << 14,
  };

private:
  int countPri_;
  BTreeMap<DxCharCacheKey, DxCharGlyph> mCache;
  BTreeMap<int, DxCharCacheKey> mapPriKey_;
  BTreeMap<DxCharCacheKey, int> mapKeyPri_;

  void arrange();

public:
  DxCharCache();
  ~DxCharCache();

  void clear();

  size_t count() const { return mCache.size(); }

  DxCharGlyph *glyph(const DxCharCacheKey &key);
  DxCharGlyph *addGlyph(const DxCharCacheKey &key, DxCharGlyph &&value);
};

// Holds the formatting properties for a standard text span
struct TextStyle {
  Option<int> size;
  Option<int> weight;
  Option<bool> italic;
  vec2 offset;

  Option<u8color3> bottomColor;
  Option<u8color3> topColor;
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

  // --- Generators (Push spans to the vector) ---

  // Appends a standard text span
  TextSpanBuilder &text(const Str t) {
    if (!t.empty()) {
      spans.push_back(TextSpan{.text = String(t), .style = currentStyle});
    }
    return *this;
  }

  // Tag: [r] - Appends a newline and resets formatting
  TextSpanBuilder &newline() {
    spans.push_back(TextSpan{.style = currentStyle, .isNewline = true});
    clear(); // Vanilla behavior: [r] also resets formatting from other tags
    return *this;
  }

  // Tag: [ruby] - Appends a furigana span using C++20 designated initializers
  TextSpanBuilder &ruby(const Str rb, RubyConfig config) {
    spans.push_back(TextSpan{.text = String(rb), // rb is the main text at the bottom
                             .style = currentStyle,  // Base text still respects current font style
                             .ruby = MOVE(config)});
    return *this;
  }

  // Retrieve the generated spans
  [[nodiscard]] const Vec<TextSpan> &build() const { return spans; }

  // Take ownership of the spans (useful to avoid copying)
  [[nodiscard]] Vec<TextSpan> extract() { return std::move(spans); }
};

//*******************************************************************
// DxTextRenderer
// テキスト描画エンジン
//*******************************************************************
class DxTextLine;
class DxTextInfo;

class DxTextLine {
  friend DxTextRenderer;

protected:
  LONG width_;
  LONG height_;
  LONG sidePitch_;

  Vec<UINT> code_;

  Vec<Box<DxTextTag>> tag_;

public:
  DxTextLine();
  DxTextLine(const DxTextLine &other);

  DxTextLine &operator=(DxTextLine other) noexcept;
  void swap(DxTextLine &other) noexcept;

  LONG GetWidth() const { return width_; }

  LONG GetHeight() const { return height_; }

  LONG GetSidePitch() const { return sidePitch_; }

  void SetSidePitch(const LONG pitch) { sidePitch_ = pitch; }

  const Vec<UINT> &GetTextCodes() const { return code_; }

  size_t GetTextCodeCount() const { return code_.size(); }

  size_t GetTagCount() const { return tag_.size(); }

  const DxTextTag *GetTag(size_t index) const { return tag_[index].get(); }
};

class DxTextInfo {
  friend DxTextRenderer;

protected:
  LONG totalWidth_;
  LONG totalHeight_;

  int lineValidStart_;
  int lineValidEnd_;
  bool bAutoIndent_;

  Vec<DxTextLine> textLine_;

public:
  DxTextInfo();

  LONG GetTotalWidth() const { return totalWidth_; }

  LONG GetTotalHeight() const { return totalHeight_; }

  int GetValidStartLine() const { return lineValidStart_; }

  int GetValidEndLine() const { return lineValidEnd_; }

  void SetValidStartLine(const int line) { lineValidStart_ = line; }

  void SetValidEndLine(const int line) { lineValidEnd_ = line; }

  bool IsAutoIndent() const { return bAutoIndent_; }

  void SetAutoIndent(const bool bEnable) { bAutoIndent_ = bEnable; }

  size_t GetLineCount() const { return textLine_.size(); }

  void AddTextLine(DxTextLine &&text) { textLine_.push_back(text), lineValidEnd_++; }

  const DxTextLine &GetTextLine(const size_t pos) const { return textLine_[pos]; }
};

class DxTextRenderObject {
  struct ObjectData {
    POINT bias;
    shared_ptr<Sprite2D> sprite;
  };

protected:
  POINT position_;    // 移動先座標
  D3DXVECTOR3 scale_; // 拡大率
  D3DXVECTOR3 angle_;
  D3DCOLOR color_;
  std::list<ObjectData> listData_;
  D3DXVECTOR2 center_; // 座標変換の中心
  bool bAutoCenter_;
  bool bPermitCamera_;
  shared_ptr<Shader> shader_;

public:
  DxTextRenderObject();
  virtual ~DxTextRenderObject();

  void Render();
  void Render(const D3DXVECTOR2 &angleX, const D3DXVECTOR2 &angleY, const D3DXVECTOR2 &angleZ);
  void AddRenderObject(shared_ptr<Sprite2D> obj);
  void AddRenderObject(shared_ptr<DxTextRenderObject> obj, const POINT &bias);

  POINT &GetPosition() { return position_; }

  void SetPosition(const POINT &pos) {
    position_.x = pos.x;
    position_.y = pos.y;
  }

  void SetPosition(const LONG x, const LONG y) {
    position_.x = x;
    position_.y = y;
  }

  void SetVertexColor(D3DCOLOR color) { color_ = color; }

  void SetAngle(const D3DXVECTOR3 &angle) { angle_ = angle; }

  void SetScale(const D3DXVECTOR3 &scale) { scale_ = scale; }

  void SetTransCenter(const D3DXVECTOR2 &center) { center_ = center; }

  void SetAutoCenter(const bool bAuto) { bAutoCenter_ = bAuto; }

  void SetPermitCamera(const bool bPermit) { bPermitCamera_ = bPermit; }

  shared_ptr<Shader> GetShader() { return shader_; }

  void SetShader(shared_ptr<Shader> shader) { shader_ = shader; }
};

class DxTextRenderer {
  static DxTextRenderer *thisBase_;

protected:
  DxCharCache cache_;
  gstd::Font winFont_;
  D3DCOLOR colorVertex_;
  gstd::CriticalSection lock_;

  SIZE _GetTextSize(HDC hDC, wchar_t *pText);

  bool _GetTextInfoSub(DxTextLine &destLine, const String &text, DxText *dxText, DxTextInfo *textInfo, HDC &hDC,
                       LONG &totalWidth, LONG &totalHeight);

  void _CreateRenderObject(shared_ptr<DxTextRenderObject> objRender, DxText *pDxText, const POINT &pos, DxFont dxFont,
                           const DxTextLine &textLine);

  String _ReplaceRenderText(String text);

public:
  DxTextRenderer();
  virtual ~DxTextRenderer();

  static DxTextRenderer *GetBase() { return thisBase_; }

  gstd::CriticalSection &GetLock() { return lock_; }

  bool Initialize();

  void ClearCache() { cache_.Clear(); }

  void SetFont(LOGFONT &logFont);

  void SetVertexColor(D3DCOLOR color) { colorVertex_ = color; }

  DxTextInfo CreateTextInfo(DxText *dxText);

  shared_ptr<DxTextRenderObject> CreateRenderObject(DxText *dxText, const DxTextInfo &textInfo);

  void Render(DxText *dxText);
  void Render(DxText *dxText, const DxTextInfo &textInfo);

  size_t GetCacheCount() { return cache_.count(); }

  bool AddFontFromFile(const String &path);
};

//*******************************************************************
// DxText
// テキスト描画
//*******************************************************************
class DxText {
  friend DxTextRenderer;

protected:
  DxFont dxFont_;

  POINT pos_;
  LONG widthMax_;
  LONG heightMax_;
  float sidePitch_;
  float linePitch_;
  float fixedWidth_;
  DxRect<LONG> margin_;
  TextAlignment alignmentHorizontal_;
  TextAlignment alignmentVertical_;
  D3DCOLOR colorVertex_;
  bool bPermitCamera_;
  bool bSyntacticAnalysis_;

  shared_ptr<Shader> shader_;
  String text_;
  size_t textHash_;

public:
  DxText();
  virtual ~DxText();

  void Copy(const DxText &src);
  virtual void Render();
  void Render(const DxTextInfo &textInfo);

  DxTextInfo CreateTextInfo();
  shared_ptr<DxTextRenderObject> CreateRenderObject();
  shared_ptr<DxTextRenderObject> CreateRenderObject(const DxTextInfo &textInfo);

  DxFont &GetFont() { return dxFont_; }

  void SetFont(DxFont &font) { dxFont_ = font; }

  void SetFont(LOGFONT &logFont) { dxFont_.SetLogFont(logFont); }

  void SetFontType(const wchar_t *type);

  LONG GetFontSize() { return dxFont_.GetLogFont().lfHeight; }

  void SetFontSize(LONG size) { dxFont_.GetLogFont().lfHeight = size; }

  LONG GetFontWeight() { return dxFont_.GetLogFont().lfWeight; }

  void SetFontWeight(LONG weight) { dxFont_.GetLogFont().lfWeight = weight; }

  bool GetFontItalic() { return dxFont_.GetLogFont().lfItalic; }

  void SetFontItalic(bool bItalic) { dxFont_.GetLogFont().lfItalic = bItalic; }

  bool GetFontUnderLine() { return dxFont_.GetLogFont().lfUnderline; }

  void SetFontUnderLine(bool bLine) { dxFont_.GetLogFont().lfUnderline = bLine; }

  void SetFontCharset(BYTE set) { dxFont_.GetLogFont().lfCharSet = set; }

  void SetFontColorTop(D3DCOLOR color) { dxFont_.SetTopColor(color); }

  void SetFontColorBottom(D3DCOLOR color) { dxFont_.SetBottomColor(color); }

  void SetFontBorderWidth(LONG width) { dxFont_.SetBorderWidth(width); }

  void SetFontBorderType(TextBorderType type) { dxFont_.SetBorderType(type); }

  void SetFontBorderColor(D3DCOLOR color) { dxFont_.SetBorderColor(color); }

  POINT &GetPosition() { return pos_; }

  void SetPosition(const LONG x, const LONG y) {
    pos_.x = x;
    pos_.y = y;
  }

  void SetPosition(const POINT &pos) { pos_ = pos; }

  LONG GetMaxWidth() { return widthMax_; }

  void SetMaxWidth(const LONG width) { widthMax_ = width; }

  LONG GetMaxHeight() { return heightMax_; }

  void SetMaxHeight(const LONG height) { heightMax_ = height; }

  float GetSidePitch() { return sidePitch_; }

  void SetSidePitch(const float pitch) { sidePitch_ = pitch; }

  float GetLinePitch() { return linePitch_; }

  void SetLinePitch(const float pitch) { linePitch_ = pitch; }

  float GetFixedWidth() { return fixedWidth_; }

  void SetFixedWidth(const float width) { fixedWidth_ = width; }

  DxRect<LONG> &GetMargin() { return margin_; }

  void SetMargin(DxRect<LONG> &margin) { margin_ = margin; }

  TextAlignment GetHorizontalAlignment() { return alignmentHorizontal_; }

  void SetHorizontalAlignment(const TextAlignment value) { alignmentHorizontal_ = value; }

  TextAlignment GetVerticalAlignment() { return alignmentVertical_; }

  void SetVerticalAlignment(const TextAlignment value) { alignmentVertical_ = value; }

  D3DCOLOR GetVertexColor() { return colorVertex_; }

  void SetVertexColor(D3DCOLOR color) { colorVertex_ = color; }

  bool IsPermitCamera() { return bPermitCamera_; }

  void SetPermitCamera(const bool bPermit) { bPermitCamera_ = bPermit; }

  bool IsSyntacticAnalysis() { return bSyntacticAnalysis_; }

  void SetSyntacticAnalysis(const bool bEnable) { bSyntacticAnalysis_ = bEnable; }

  String &GetText() { return text_; }

  void SetText(const String &text) { text_ = text; }

  void SetTextHash(const size_t hash) { textHash_ = hash; }

  size_t GetTextHash() { return textHash_; }

  shared_ptr<Shader> GetShader() { return shader_; }

  void SetShader(shared_ptr<Shader> shader) { shader_ = shader; }
};
} // namespace danmakufu