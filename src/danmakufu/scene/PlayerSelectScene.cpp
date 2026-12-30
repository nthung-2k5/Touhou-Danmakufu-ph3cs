#include "danmakufu/scene/PlayerSelectScene.hpp"

#include "danmakufu/scripting/ScriptHost.hpp"

#include "danmakufu/core/Path.hpp"
#include "danmakufu/graphics/FrameRenderer.hpp"
#include "danmakufu/scene/ScriptSelectScene.hpp"
#include "danmakufu/scene/StageScene.hpp"
#include "danmakufu/Engine.hpp"
#include "danmakufu/file/FileManager.hpp"

using namespace danmakufu;

namespace {
u8 pulse(const int frame) {
  const int f = frame % 60;
  return static_cast<u8>(f < 30 ? 255 * (30 - f) / 30 : 255 * (f - 30) / 30);
}
} // namespace

PlayerSelectScene::PlayerSelectScene(ScriptEntry script) : mScript{MOVE(script)} {
  mLoading = std::make_unique<Label>(
    "Now Loading...", vec2{24.f, 452.f},
    LabelStyle{.size = 18.f, .top = {128, 128, 128, 255}, .bottom = {64, 64, 64, 255}, .borderColor = {255, 255, 255, 255}}
  );

  mImageSprite = std::make_unique<Sprite2D>();
  mImageSprite->layer = RenderLayer::Stage;
  mImageSprite->subLayer = 5;
}

void PlayerSelectScene::rebuildPage() {
  mRows.clear();

  const int first = mMenu.page() * mMenu.perPage();
  for (int i = 0; i < mMenu.itemsOnPage(); ++i) {
    mRows.emplace_back(
      mPlayers[static_cast<size_t>(first + i)].title, vec2{320.f, static_cast<float>(48 + 18 * i)},
      LabelStyle{
        .size = 16.f,
        .top = {255, 255, 255, 255},
        .bottom = {64, 64, 255, 255},
        .borderWidth = 2.f,
        .borderColor = {32, 32, 128, 255},
      }
    );
  }

  mHeader = std::make_unique<Label>(
    std::format("Player select (Page:{}/{})", mMenu.page() + 1, mMenu.pageCount()), vec2{32.f, 8.f},
    LabelStyle{.size = 20.f, .top = {128, 128, 255, 255}, .bottom = {64, 64, 255, 255}, .borderColor = {255, 255, 255, 255}}
  );
  mBuiltPage = mMenu.page();
}

void PlayerSelectScene::rebuildInfo() {
  mInfoPath.reset();
  mInfoText.reset();
  mBuiltSelection = mMenu.selected();

  const ScriptEntry *entry = mBuiltSelection >= 0 ? &mPlayers[static_cast<size_t>(mBuiltSelection)] : nullptr;

  // The picture
  const String imagePath = entry ? entry->image : String{};
  if (imagePath != mImagePath) {
    mImagePath = imagePath;
    mImage.reset();

    if (!imagePath.empty() && engine().files().fileExists(imagePath)) {
      mImage = TextureManager::instance().createFromFile(imagePath, false);
      if (mImage && mImage->state() == AssetState::Error) mImage.reset();
      mImageSprite->material.texture = mImage;
    }
  }
  if (!entry) return;

  mInfoPath = std::make_unique<Label>(
    entry->displayPath(), vec2{40.f, 32.f},
    LabelStyle{
      .size = 14.f, .top = {255, 255, 255, 255}, .bottom = {255, 128, 128, 255}, .border = TextBorderType::None,
      .borderWidth = 0.f
    }
  );
  mInfoText = std::make_unique<Label>(
    entry->text, vec2{320.f, 240.f},
    LabelStyle{
      .size = 16.f,
      .top = {160, 160, 160, 255},
      .bottom = {255, 64, 64, 255},
      .border = TextBorderType::Shadow,
      .borderWidth = 2.f,
      .borderColor = {255, 255, 255, 255},
      .markup = true,
    }
  );
}

void PlayerSelectScene::update() {
  mBackground.enqueue();

  if (!mCatalog.ready()) {
    mLoading->enqueue(RenderLayer::Stage, SceneLayer::INFO);
    return;
  }

  if (!mBuilt) {
    mBuilt = true;

    // A script can name the players it supports (by id or class); none named = every player that is not hidden
    for (const ScriptEntry &player : mCatalog.entries()) {
      const bool named = ranges::any_of(mScript.players, [&](const String &name) {
        return name == player.id || name == player.entry;
      });
      const bool offered = mScript.players.empty() ? !player.hidden : named;
      // (and only those that run on the stage's own scripting runtime)
      if (offered && engine().scriptHost().sameRuntime(mScript.path, player.path)) mPlayers.push_back(player);
    }

    mMenu.itemCount(static_cast<int>(mPlayers.size()));
    if (const auto it = ranges::find(mPlayers, sceneMemory().lastPlayerKey, &ScriptEntry::key); it != mPlayers.end()) {
      mMenu.select(static_cast<int>(it - mPlayers.begin()));
    }
    mMenu.waitKeyFree();
  }

  switch (mMenu.update()) {
  case MenuCursor::Result::Ok:
    if (mMenu.selected() >= 0) {
      const ScriptEntry &player = mPlayers[static_cast<size_t>(mMenu.selected())];
      sceneMemory().lastPlayerKey = player.key();
      engine().scenes().change<StageScene>(mScript, player);
    }
    break;
  case MenuCursor::Result::Cancel:
    engine().scenes().change<ScriptSelectScene>(
      sceneMemory().filter, sceneMemory().directory, mScript.key(), true
    );
    break;
  default:
    break;
  }

  if (mBuiltPage != mMenu.page()) rebuildPage();
  if (mBuiltSelection != mMenu.selected()) rebuildInfo();

  if (mHeader) mHeader->enqueue(RenderLayer::Stage, SceneLayer::CONTENT);
  for (int i = 0; i < static_cast<int>(mRows.size()); ++i) {
    mRows[i].enqueue(RenderLayer::Stage, SceneLayer::CONTENT);
    if (i == mMenu.cursor()) {
      mRows[i].enqueueGlow(pulse(mMenu.frameSelected()), RenderLayer::Stage, SceneLayer::CONTENT_GLOW);
    }
  }
  if (mInfoPath) mInfoPath->enqueue(RenderLayer::Stage, SceneLayer::INFO);
  if (mInfoText) mInfoText->enqueue(RenderLayer::Stage, SceneLayer::INFO);

  if (mImage && mImage->state() == AssetState::Ready) {
    const auto w = static_cast<int>(mImage->width()), h = static_cast<int>(mImage->height());
    mImageSprite->sourceRect(rect(irect{0, 0, w, h}));
    mImageSprite->destinationRect(rect{0.f, 0.f, static_cast<float>(w), static_cast<float>(h)});
    engine().frameRenderer().layers().enqueue(*mImageSprite);
  }
}
