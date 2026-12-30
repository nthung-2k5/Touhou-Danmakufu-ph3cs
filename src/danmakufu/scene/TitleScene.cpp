#include "danmakufu/scene/TitleScene.hpp"

#include "danmakufu/core/Log.hpp"
#include "danmakufu/graphics/FrameRenderer.hpp"
#include "danmakufu/graphics/Graphics.hpp"
#include "danmakufu/scene/ScriptSelectScene.hpp"
#include "danmakufu/Engine.hpp"

using namespace danmakufu;

SceneMemory &danmakufu::sceneMemory() {
  static SceneMemory memory;
  return memory;
}

//****************************************************************************
// Backdrop
//****************************************************************************
Backdrop::Backdrop(const String &path) {
  mTexture = TextureManager::instance().createFromFile(path, false);
  if (!mTexture || mTexture->state() == AssetState::Error) {
    DNH_LOG_WARNING("Backdrop: could not load [{}]", path);
    return;
  }

  mSprite = std::make_unique<Sprite2D>();
  mSprite->material.texture = mTexture;
  mSprite->layer = RenderLayer::Background;
  mSprite->subLayer = SceneLayer::BACKGROUND;
}

void Backdrop::enqueue() {
  if (!mSprite || mTexture->state() != AssetState::Ready) return;

  const Graphics &graphics = engine().graphics();
  mSprite->sourceRect(rect(irect{0, 0, static_cast<int>(mTexture->width()), static_cast<int>(mTexture->height())}));
  mSprite->destinationRect(
    rect{0.f, 0.f, static_cast<float>(graphics.renderWidth()), static_cast<float>(graphics.renderHeight())}
  );
  engine().frameRenderer().layers().enqueue(*mSprite);
}

//****************************************************************************
// TitleScene
//****************************************************************************
namespace {
constexpr Array<const char *, 7> ITEM_NAMES{"All", "Single", "Plural", "Stage", "Package", "Directory", "Quit"};

// Triangle wave, period 60 frames: 255 -> 0 -> 255 (the selected item's pulsing highlight).
u8 pulse(const int frame) {
  const int f = frame % 60;
  return static_cast<u8>(f < 30 ? 255 * (30 - f) / 30 : 255 * (f - 30) / 30);
}
} // namespace

TitleScene::TitleScene() {
  const LabelStyle style{
    .size = 24.f,
    .top = {255, 255, 255, 255},
    .bottom = {64, 64, 64, 255},
    .borderWidth = 2.f,
    .borderColor = {32, 32, 128, 255},
  };

  for (int i = 0; i < static_cast<int>(ITEM_NAMES.size()); ++i) {
    // Zig-zag stagger from the original: x = 48 + 6i +/- 12, y = 154 + 30i.
    const float x = static_cast<float>(48 + i * 6 + (i % 2 == 0 ? -12 : 12));
    const float y = static_cast<float>(154 + 30 * i);
    mItems.emplace_back(ITEM_NAMES[i], vec2{x, y}, style);
  }

  mMenu.itemCount(static_cast<int>(mItems.size()));
  mMenu.select(sceneMemory().titleIndex);
}

void TitleScene::update() {
  switch (mMenu.update()) {
  case MenuCursor::Result::Ok: {
    const int index = mMenu.selected();
    sceneMemory().titleIndex = index;

    if (index == 6) { // Quit
      SDL_Event quit{};
      quit.type = SDL_EVENT_QUIT;
      SDL_PushEvent(&quit);
      break;
    }

    const auto filter = static_cast<ScriptFilter>(index);
    sceneMemory().filter = filter;
    // Directory mode reopens the last folder, every other mode starts at the root.
    if (filter != ScriptFilter::Directory) sceneMemory().directory = ScriptCatalog::ROOT;
    engine().scenes().change<ScriptSelectScene>(filter, sceneMemory().directory);
    break;
  }
  case MenuCursor::Result::Cancel:
    mMenu.select(6); // Cancel only jumps to Quit, it never leaves
    break;
  default:
    break;
  }

  mBackground.enqueue();

  for (int i = 0; i < static_cast<int>(mItems.size()); ++i) {
    mItems[i].enqueue(RenderLayer::Stage, SceneLayer::CONTENT);
    if (i == mMenu.selected()) {
      mItems[i].enqueueGlow(pulse(mMenu.frameSelected()), RenderLayer::Stage, SceneLayer::CONTENT_GLOW);
    }
  }
}
