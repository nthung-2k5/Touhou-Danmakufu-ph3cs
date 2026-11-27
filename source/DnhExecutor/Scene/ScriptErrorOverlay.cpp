#include "ScriptErrorOverlay.hpp"

#include "Graphics/FrameRenderer.hpp"
#include "Graphics/Graphics.hpp"

namespace danmakufu {
namespace {
// Far above any sub-layer a script or the engine draws on (the stage layer is drawn last of all)
constexpr u16 BACKDROP_SUBLAYER = 1000;
constexpr u16 TEXT_SUBLAYER = 1001;

constexpr float MARGIN = 8.f;
constexpr float TEXT_SIZE = 13.f;
constexpr float LINE_GAP = 2.f;

// Cuts a long text, never in the middle of a UTF-8 character
String shortened(const String &text, const size_t maxBytes) {
  if (text.size() <= maxBytes) return text;
  size_t end = maxBytes;
  while (end > 0 && (static_cast<unsigned char>(text[end]) & 0xC0) == 0x80) --end;
  return text.substr(0, end) + "...";
}
} // namespace

ScriptErrorOverlay &ScriptErrorOverlay::instance() {
  static ScriptErrorOverlay overlay;
  return overlay;
}

void ScriptErrorOverlay::report(const String &text) {
  const String entry = shortened(text, MAX_ENTRY_BYTES);
  const std::scoped_lock lock{mMutex};

  for (Entry &known : mEntries) {
    if (known.text != entry) continue;
    ++known.count;
    known.framesLeft = FRAMES_SHOWN;
    mCountChanged = true;
    return;
  }

  mEntries.push_back(Entry{.text = entry});
  if (mEntries.size() > MAX_ENTRIES) mEntries.pop_front();
  mListChanged = true;
}

void ScriptErrorOverlay::update() {
  String shown;
  bool rebuild = false;
  {
    const std::scoped_lock lock{mMutex};

    const size_t before = mEntries.size();
    for (Entry &entry : mEntries) --entry.framesLeft;
    std::erase_if(mEntries, [](const Entry &entry) { return entry.framesLeft <= 0; });
    if (mEntries.size() != before) mListChanged = true;

    if (mEntries.empty()) {
      mListChanged = mCountChanged = false;
      mLines.clear();
      return;
    }

    rebuild = mListChanged || mLines.empty() || (mCountChanged && ++mFramesSinceRebuild >= REBUILD_INTERVAL);
    if (rebuild) {
      shown = "SCRIPT ERROR";
      for (const Entry &entry : mEntries) {
        shown += '\n';
        shown += entry.text;
        if (entry.count > 1) shown += std::format("  (x{})", entry.count);
      }
      mListChanged = mCountChanged = false;
      mFramesSinceRebuild = 0;
    }
  }

  const auto width = static_cast<float>(Graphics::instance().renderWidth());
  if (rebuild) {
    const LabelStyle style{
      .size = TEXT_SIZE,
      .top = {255, 255, 255, 255},
      .bottom = {255, 220, 220, 255},
      .borderWidth = 2.f,
      .borderColor = {0, 0, 0, 255},
      .bold = false,
      .maxWidth = static_cast<int>(width - 2 * MARGIN), // a long line wraps
    };

    mLines.clear();
    float y = MARGIN;
    for (size_t start = 0; start <= shown.size();) {
      const size_t end = std::min(shown.find('\n', start), shown.size());
      mLines.push_back(std::make_unique<Label>(shown.substr(start, end - start), vec2{MARGIN, y}, style));
      y += mLines.back()->height() + LINE_GAP;
      start = end + 1;
    }

    if (!mBackdrop) {
      mBackdrop = std::make_unique<Sprite2D>();
      mBackdrop->layer = RenderLayer::Stage;
      mBackdrop->subLayer = BACKDROP_SUBLAYER;
      mBackdrop->color = u8color4(60, 0, 0, 215);
    }
    mBackdrop->destinationRect(rect{0.f, 0.f, width, y - LINE_GAP + MARGIN});
  }

  FrameRenderer::instance().layers().enqueue(*mBackdrop);
  for (const Box<Label> &line : mLines) line->enqueue(RenderLayer::Stage, TEXT_SUBLAYER);
}

void ScriptErrorOverlay::shutdown() {
  const std::scoped_lock lock{mMutex};
  mEntries.clear();
  mLines.clear();
  mBackdrop.reset();
}
} // namespace danmakufu
