#include "danmakufu/scene/ScriptSelectScene.hpp"

#include "danmakufu/core/Log.hpp"
#include "danmakufu/core/Path.hpp"
#include "danmakufu/graphics/FrameRenderer.hpp"
#include "danmakufu/scene/PlayerSelectScene.hpp"
#include "danmakufu/scene/StageScene.hpp"
#include "danmakufu/Engine.hpp"
#include "danmakufu/file/FileManager.hpp"

using namespace danmakufu;

namespace {
constexpr int ROW_COUNT = 10;

u8 pulse(const int frame) {
  const int f = frame % 60;
  return static_cast<u8>(f < 30 ? 255 * (30 - f) / 30 : 255 * (f - 30) / 30);
}

LabelStyle infoStyle(const u8color4 bottom, const float size = 16.f) {
  return LabelStyle{
    .size = size,
    .top = {255, 255, 255, 255},
    .bottom = bottom,
    .border = TextBorderType::None,
    .borderWidth = 0.f,
    .markup = true,
  };
}
} // namespace

ScriptSelectScene::ScriptSelectScene(
  const ScriptFilter filter, String directory, String wantedKey, const bool openPlayType, const bool playIfOnlyScript
)
    : mFilter{filter},
      mDirectory{directory},
      mWantedKey{wantedKey.empty() ? sceneMemory().selectedKey : MOVE(wantedKey)},
      mCatalog{filter, directory},
      mPlayType{openPlayType},
      mPlayIfOnlyScript{playIfOnlyScript} {
  sceneMemory().filter = filter;
  sceneMemory().directory = mDirectory;

  mLoading = std::make_unique<Label>(
    "Now Loading...", vec2{24.f, 452.f},
    LabelStyle{
      .size = 18.f,
      .top = {128, 128, 128, 255},
      .bottom = {64, 64, 64, 255},
      .borderColor = {255, 255, 255, 255},
    }
  );

  if (filter == ScriptFilter::Directory) {
    String shown = mDirectory;
    mDirectoryLine = std::make_unique<Label>(
      shown, vec2{40.f, 32.f},
      LabelStyle{
        .size = 14.f,
        .top = {255, 255, 255, 255},
        .bottom = {255, 128, 128, 255},
        .border = TextBorderType::None,
        .borderWidth = 0.f,
      }
    );
  }

  mPlayLabel = std::make_unique<Label>(
    "Play", vec2{24.f, 256.f},
    LabelStyle{
      .size = 14.f,
      .top = {255, 255, 255, 255},
      .bottom = {64, 64, 64, 255},
      .borderWidth = 1.f,
      .borderColor = {32, 32, 128, 255},
    }
  );
  mPlayMenu.itemCount(1);
  mPlayMenu.waitKeyFree();

  mPreviewSprite = std::make_unique<Sprite2D>();
  mPreviewSprite->layer = RenderLayer::Stage;
  mPreviewSprite->subLayer = SceneLayer::INFO;
}

void ScriptSelectScene::rebuildPage() {
  mRows.clear();

  const auto &entries = mCatalog.entries();
  const int first = mMenu.page() * ROW_COUNT;

  for (int i = 0; i < mMenu.itemsOnPage(); ++i) {
    const ScriptEntry &entry = entries[static_cast<size_t>(first + i)];
    const bool folder = entry.kind == ScriptKind::Directory;

    const LabelStyle style{
      .size = 16.f,
      .top = {255, 255, 255, 255},
      .bottom = folder ? u8color4{255, 64, 64, 255} : u8color4{64, 64, 255, 255},
      .borderWidth = 2.f,
      .borderColor = folder ? u8color4{128, 32, 32, 255} : u8color4{32, 32, 128, 255},
    };
    mRows.emplace_back(folder ? "[DIR.]" + entry.title : entry.title, vec2{32.f, static_cast<float>(48 + 18 * i)}, style);
  }

  mHeader = std::make_unique<Label>(
    std::format("Script select ({}, Page:{}/{})", scriptFilterName(mFilter), mMenu.page() + 1, mMenu.pageCount()),
    vec2{32.f, 8.f},
    LabelStyle{
      .size = 20.f,
      .top = {128, 128, 255, 255},
      .bottom = {64, 64, 255, 255},
      .borderColor = {255, 255, 255, 255},
    }
  );

  mBuiltPage = mMenu.page();
}

void ScriptSelectScene::updatePreview(const ScriptEntry *entry) {
  const String path = entry && entry->kind != ScriptKind::Directory ? entry->image : String{};
  if (path == mPreviewPath) return;
  mPreviewPath = path;

  mPreview.reset();
  if (path.empty()) return;

  if (!engine().files().fileExists(path)) return;

  mPreview = TextureManager::instance().createFromFile(path, false);
  if (mPreview && mPreview->state() == AssetState::Error) mPreview.reset();
  mPreviewSprite->material.texture = mPreview;
}

void ScriptSelectScene::rebuildInfo() {
  mInfoPath.reset();
  mInfoType.reset();
  mInfoText.reset();

  const int selected = mMenu.selected();
  mBuiltSelection = selected;

  const ScriptEntry *entry = selected >= 0 ? &mCatalog.entries()[static_cast<size_t>(selected)] : nullptr;
  updatePreview(entry);
  if (!entry || entry->kind == ScriptKind::Directory) return;

  mInfoPath = std::make_unique<Label>(entry->displayPath(), vec2{16.f, 240.f}, infoStyle({255, 64, 64, 255}));
  mInfoType = std::make_unique<Label>(
    std::format("({})", scriptKindName(entry->kind)), vec2{32.f, 256.f}, infoStyle({255, 64, 255, 255})
  );

  LabelStyle text = infoStyle({64, 64, 255, 255}, 18.f);
  text.linePitch = 9.f;
  text.maxWidth = mPreview ? 320 : 620;
  mInfoText = std::make_unique<Label>(entry->text, vec2{24.f, 288.f}, text);
}

void ScriptSelectScene::update() {
  mBackground.enqueue();

  if (!mCatalog.ready()) {
    mLoading->enqueue(RenderLayer::Stage, SceneLayer::INFO);
    return;
  }

  const auto &entries = mCatalog.entries();

  if (!mBuilt) {
    mBuilt = true;
    mMenu.itemCount(static_cast<int>(entries.size()));

    // Put the cursor back on the entry the user came from (a script after a stage, a folder after going up).
    if (!mWantedKey.empty()) {
      if (const auto it = ranges::find(entries, mWantedKey, &ScriptEntry::key); it != entries.end()) {
        mMenu.select(static_cast<int>(it - entries.begin()));
      }
    }
    // Started on a project's folder (`dotnet run`): with a single script there, its Play menu is open already
    if (mPlayIfOnlyScript) {
      const auto isScript = [](const ScriptEntry &entry) { return entry.kind != ScriptKind::Directory; };
      if (ranges::count_if(entries, isScript) == 1) {
        mMenu.select(static_cast<int>(ranges::find_if(entries, isScript) - entries.begin()));
        mPlayType = true;
      }
    }
    // The Play menu needs a script under the cursor
    const int selected = mMenu.selected();
    if (mPlayType &&
        (selected < 0 || static_cast<size_t>(selected) >= entries.size() ||
         entries[static_cast<size_t>(selected)].kind == ScriptKind::Directory)) {
      mPlayType = false;
    }
    mMenu.waitKeyFree();
    mPlayMenu.waitKeyFree();
  }

  if (mPlayType) {
    // "Play": a package runs on its own, anything else asks for the player first
    const ScriptEntry &entry = entries[static_cast<size_t>(mMenu.selected())];
    switch (mPlayMenu.update()) {
    case MenuCursor::Result::Ok:
      if (entry.kind == ScriptKind::Package) {
        engine().scenes().change<StageScene>(entry);
      } else {
        engine().scenes().change<PlayerSelectScene>(entry);
      }
      break;
    case MenuCursor::Result::Cancel:
      mPlayType = false;
      mMenu.waitKeyFree();
      break;
    default:
      break;
    }
  } else
  switch (mMenu.update()) {
  case MenuCursor::Result::Ok: {
    const ScriptEntry &entry = entries[static_cast<size_t>(mMenu.selected())];
    sceneMemory().selectedKey = entry.key();

    if (entry.kind == ScriptKind::Directory) {
      engine().scenes().change<ScriptSelectScene>(ScriptFilter::Directory, entry.folder, String{});
    } else {
      mPlayType = true;
      mPlayMenu.waitKeyFree();
    }
    break;
  }
  case MenuCursor::Result::Cancel: {
    if (mFilter == ScriptFilter::Directory && mDirectory != ScriptCatalog::ROOT) {
      // Up one level, with the folder we just left selected. An extra root (--script-dir) is a folder of the top level.
      const String left = mDirectory;
      String parent;
      if (!ScriptCatalog::isExtraRoot(mDirectory)) {
        const size_t cut = mDirectory.find_last_of('/', mDirectory.size() - 2);
        parent = mDirectory.substr(0, cut == String::npos ? 0 : cut + 1);
      }
      engine().scenes().change<ScriptSelectScene>(
        ScriptFilter::Directory, parent.empty() ? String{ScriptCatalog::ROOT} : parent, left
      );
    } else {
      engine().scenes().change<TitleScene>();
    }
    break;
  }
  default:
    break;
  }

  if (mBuiltPage != mMenu.page()) rebuildPage();
  if (mBuiltSelection != mMenu.selected()) rebuildInfo();

  if (mHeader) mHeader->enqueue(RenderLayer::Stage, SceneLayer::CONTENT);
  if (mDirectoryLine) mDirectoryLine->enqueue(RenderLayer::Stage, SceneLayer::CONTENT);

  // Under the "Play" menu the list is dimmed and the info block is hidden
  for (int i = 0; i < static_cast<int>(mRows.size()); ++i) {
    mRows[i].vertexColor(mPlayType ? u8color4{128, 128, 128, 255} : u8color4{255, 255, 255, 255});
    mRows[i].enqueue(RenderLayer::Stage, SceneLayer::CONTENT);
    if (i == mMenu.cursor() && !mPlayType) {
      mRows[i].enqueueGlow(pulse(mMenu.frameSelected()), RenderLayer::Stage, SceneLayer::CONTENT_GLOW);
    }
  }

  if (mPlayType) {
    mPlayLabel->enqueue(RenderLayer::Stage, SceneLayer::CONTENT);
    mPlayLabel->enqueueGlow(pulse(mPlayMenu.frameSelected()), RenderLayer::Stage, SceneLayer::CONTENT_GLOW);
    return;
  }

  if (mInfoPath) mInfoPath->enqueue(RenderLayer::Stage, SceneLayer::INFO);
  if (mInfoType) mInfoType->enqueue(RenderLayer::Stage, SceneLayer::INFO);
  if (mInfoText) mInfoText->enqueue(RenderLayer::Stage, SceneLayer::INFO);

  if (mPreview && mPreview->state() == AssetState::Ready && mInfoPath) {
    mPreviewSprite->sourceRect(rect(irect{0, 0, static_cast<int>(mPreview->width()), static_cast<int>(mPreview->height())}));
    mPreviewSprite->destinationRect(rect{340.f, 250.f, 280.f, 210.f});
    engine().frameRenderer().layers().enqueue(*mPreviewSprite);
  }
}
